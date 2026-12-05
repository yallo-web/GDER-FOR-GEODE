#include "gder/Network.hpp"
#include "gder/Utils.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace gder::network {

namespace {
bool setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}
} // namespace

LanTransport::LanTransport() = default;

LanTransport::~LanTransport() {
    stop();
}

bool LanTransport::startHost(
    uint16_t tcpPort,
    uint16_t discoveryUdpPort,
    const LanRoomInfo& roomInfo,
    std::string& outError
) {
    stop();

    int listenFd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        outError = "Failed to create TCP listen socket";
        return false;
    }

    int reuse = 1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    setNonBlocking(listenFd);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(tcpPort);

    if (::bind(listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        outError = "Failed to bind TCP port " + std::to_string(tcpPort) + ": " + std::strerror(errno);
        ::close(listenFd);
        return false;
    }
    if (::listen(listenFd, 16) != 0) {
        outError = "Failed to listen on TCP socket";
        ::close(listenFd);
        return false;
    }

    int udpFd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (udpFd >= 0) {
        int bcast = 1;
        setsockopt(udpFd, SOL_SOCKET, SO_BROADCAST, &bcast, sizeof(bcast));
        setNonBlocking(udpFd);
    }

    m_listenFd = listenFd;
    m_udpFd = udpFd;
    m_discoveryPort = discoveryUdpPort;
    m_hostedRoom = roomInfo;
    m_isHost.store(true);
    m_stopRequested.store(false);
    m_running.store(true);
    m_ioThread = std::thread(&LanTransport::ioLoop, this);
    return true;
}

bool LanTransport::connectClient(std::string_view hostIp, uint16_t tcpPort, std::string& outError) {
    stop();

    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        outError = "Failed to create TCP client socket";
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(tcpPort);
    if (::inet_pton(AF_INET, std::string(hostIp).c_str(), &addr.sin_addr) <= 0) {
        outError = "Invalid IPv4 address: " + std::string(hostIp);
        ::close(fd);
        return false;
    }

    setNonBlocking(fd);
    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc < 0 && errno != EINPROGRESS) {
        outError = "Connect failed immediately: " + std::string(std::strerror(errno));
        ::close(fd);
        return false;
    }

    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = POLLOUT;
    int pr = ::poll(&pfd, 1, 2500);
    if (pr <= 0) {
        outError = "Connection timed out to " + std::string(hostIp) + ":" + std::to_string(tcpPort);
        ::close(fd);
        return false;
    }

    int soErr = 0;
    socklen_t len = sizeof(soErr);
    getsockopt(fd, SOL_SOCKET, SO_ERROR, &soErr, &len);
    if (soErr != 0) {
        outError = "TCP connect error: " + std::string(std::strerror(soErr));
        ::close(fd);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_netMutex);
        PeerConn hostPeer;
        hostPeer.peerId = 1;
        hostPeer.fd = fd;
        hostPeer.lastActivityEpoch = utils::currentEpochSeconds();
        m_peers.push_back(std::move(hostPeer));
    }

    m_isHost.store(false);
    m_stopRequested.store(false);
    m_running.store(true);
    m_ioThread = std::thread(&LanTransport::ioLoop, this);
    return true;
}

void LanTransport::stop() {
    m_stopRequested.store(true);
    if (m_ioThread.joinable()) {
        m_ioThread.join();
    }
    m_running.store(false);

    if (m_listenFd >= 0) {
        ::close(m_listenFd);
        m_listenFd = -1;
    }
    if (m_udpFd >= 0) {
        ::close(m_udpFd);
        m_udpFd = -1;
    }
    std::lock_guard<std::mutex> lock(m_netMutex);
    for (auto& p : m_peers) {
        if (p.fd >= 0) ::close(p.fd);
    }
    m_peers.clear();
}

void LanTransport::broadcastDiscoveryBeacon(uint16_t discoveryUdpPort, const LanRoomInfo& roomInfo) {
    if (m_udpFd < 0) return;
    auto bytes = PacketCodec::encodeRoomBeacon(roomInfo);
    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(discoveryUdpPort);
    dst.sin_addr.s_addr = INADDR_BROADCAST;
    ssize_t sent = ::sendto(m_udpFd, bytes.data(), bytes.size(), 0,
        reinterpret_cast<const sockaddr*>(&dst), sizeof(dst));
    if (sent > 0) m_bytesSent.fetch_add(static_cast<uint64_t>(sent));
}

std::vector<LanRoomInfo> LanTransport::pollDiscoveredRooms(uint16_t discoveryUdpPort, int timeoutMs) {
    std::vector<LanRoomInfo> rooms;
    int udp = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (udp < 0) return rooms;

    int reuse = 1;
    setsockopt(udp, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    setNonBlocking(udp);

    sockaddr_in bindAddr{};
    bindAddr.sin_family = AF_INET;
    bindAddr.sin_addr.s_addr = INADDR_ANY;
    bindAddr.sin_port = htons(discoveryUdpPort);
    if (::bind(udp, reinterpret_cast<sockaddr*>(&bindAddr), sizeof(bindAddr)) == 0) {
        pollfd pfd{udp, POLLIN, 0};
        if (::poll(&pfd, 1, timeoutMs) > 0 && (pfd.revents & POLLIN)) {
            uint8_t buf[2048]{};
            sockaddr_in src{};
            socklen_t srcLen = sizeof(src);
            while (true) {
                ssize_t n = ::recvfrom(udp, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&src), &srcLen);
                if (n <= 0) break;
                std::vector<uint8_t> vec(buf, buf + n);
                LanRoomInfo room;
                if (PacketCodec::decodeRoomBeacon(vec, room)) {
                    rooms.push_back(std::move(room));
                }
            }
        }
    }
    ::close(udp);
    return rooms;
}

void LanTransport::enqueueSend(uint32_t targetPeerId, NetPacket pkt) {
    auto encoded = PacketCodec::encode(pkt);
    std::lock_guard<std::mutex> lock(m_netMutex);
    for (auto& p : m_peers) {
        if (targetPeerId == 0 || p.peerId == targetPeerId) {
            if (p.txQueue.size() < 256) {
                p.txQueue.push_back(encoded);
            }
        }
    }
}

void LanTransport::setPacketHandler(PacketHandler handler) {
    std::lock_guard<std::mutex> lock(m_inboundMutex);
    m_handler = std::move(handler);
}

void LanTransport::pumpIncomingOnMainThread() {
    std::deque<InboundItem> batch;
    PacketHandler handlerCopy;
    {
        std::lock_guard<std::mutex> lock(m_inboundMutex);
        batch.swap(m_inboundQueue);
        handlerCopy = m_handler;
    }
    if (!handlerCopy) return;
    for (const auto& item : batch) {
        handlerCopy(item.peerId, item.packet);
    }
}

uint32_t LanTransport::peerCount() const {
    std::lock_guard<std::mutex> lock(m_netMutex);
    return static_cast<uint32_t>(m_peers.size());
}

void LanTransport::ioLoop() {
    int64_t lastBeaconEpoch = 0;

    while (!m_stopRequested.load()) {
        // Periodic UDP room discovery beacon when hosting
        if (m_isHost.load() && m_udpFd >= 0) {
            const int64_t now = utils::currentEpochSeconds();
            if (now - lastBeaconEpoch >= 2) {
                m_hostedRoom.currentPlayers = static_cast<uint16_t>(peerCount() + 1);
                broadcastDiscoveryBeacon(m_discoveryPort, m_hostedRoom);
                lastBeaconEpoch = now;
            }
        }

        // Accept new TCP peers if hosting
        if (m_isHost.load() && m_listenFd >= 0) {
            while (true) {
                sockaddr_in cli{};
                socklen_t len = sizeof(cli);
                int cfd = ::accept(m_listenFd, reinterpret_cast<sockaddr*>(&cli), &len);
                if (cfd < 0) break;
                setNonBlocking(cfd);
                std::lock_guard<std::mutex> lock(m_netMutex);
                PeerConn pc;
                pc.peerId = ++m_nextPeerId;
                pc.fd = cfd;
                pc.lastActivityEpoch = utils::currentEpochSeconds();
                m_peers.push_back(std::move(pc));
            }
        }

        // Service peer read/write non-blocking
        {
            std::lock_guard<std::mutex> lock(m_netMutex);
            for (size_t i = 0; i < m_peers.size();) {
                auto& peer = m_peers[i];
                bool drop = false;

                // Flush TX queue
                while (!peer.txQueue.empty()) {
                    auto& front = peer.txQueue.front();
                    ssize_t w = ::send(peer.fd, front.data(), front.size(), MSG_NOSIGNAL);
                    if (w > 0) {
                        m_bytesSent.fetch_add(static_cast<uint64_t>(w));
                        if (static_cast<size_t>(w) == front.size()) {
                            peer.txQueue.pop_front();
                        } else {
                            front.erase(front.begin(), front.begin() + w);
                            break;
                        }
                    } else if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                        break;
                    } else {
                        drop = true;
                        break;
                    }
                }

                // Read RX
                if (!drop) {
                    uint8_t tmp[4096];
                    while (true) {
                        ssize_t r = ::recv(peer.fd, tmp, sizeof(tmp), 0);
                        if (r > 0) {
                            m_bytesRecv.fetch_add(static_cast<uint64_t>(r));
                            peer.lastActivityEpoch = utils::currentEpochSeconds();
                            peer.rxBuf.insert(peer.rxBuf.end(), tmp, tmp + r);
                        } else if (r == 0) {
                            drop = true;
                            break;
                        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        } else {
                            drop = true;
                            break;
                        }
                    }
                }

                if (!drop) {
                    NetPacket pkt;
                    bool fatal = false;
                    while (PacketCodec::tryDecode(peer.rxBuf, pkt, fatal)) {
                        std::lock_guard<std::mutex> inLock(m_inboundMutex);
                        m_inboundQueue.push_back({peer.peerId, std::move(pkt)});
                    }
                    if (fatal) drop = true;
                }

                if (drop) {
                    ::close(peer.fd);
                    m_peers.erase(m_peers.begin() + static_cast<ptrdiff_t>(i));
                } else {
                    ++i;
                }
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
}

} // namespace gder::network
