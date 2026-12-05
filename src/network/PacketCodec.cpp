#include "gder/Network.hpp"
#include "gder/Utils.hpp"

#include <arpa/inet.h>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>

#if defined(__ANDROID__) && __ANDROID_API__ >= 24
#include <ifaddrs.h>
#endif

namespace gder::network {

namespace {
constexpr size_t kFrameHeaderSize = 20; // magic(4) + ver(2) + type(2) + peer(4) + seq(4) + len(4)
constexpr size_t kMaxPacketPayload = 512 * 1024;
} // namespace

std::vector<uint8_t> PacketCodec::encode(const NetPacket& pkt) {
    const uint32_t payloadLen = static_cast<uint32_t>(pkt.payload.size());
    std::vector<uint8_t> out(kFrameHeaderSize + payloadLen + 4, 0);

    auto writeU32 = [&](size_t off, uint32_t v) { std::memcpy(out.data() + off, &v, 4); };
    auto writeU16 = [&](size_t off, uint16_t v) { std::memcpy(out.data() + off, &v, 2); };

    writeU32(0, kNetMagic);
    writeU16(4, pkt.protocolVersion);
    writeU16(6, static_cast<uint16_t>(pkt.type));
    writeU32(8, pkt.senderPeerId);
    writeU32(12, pkt.sequence);
    writeU32(16, payloadLen);

    if (payloadLen > 0) {
        std::memcpy(out.data() + kFrameHeaderSize, pkt.payload.data(), payloadLen);
    }

    const uint32_t crc = utils::crc32(out.data(), kFrameHeaderSize + payloadLen);
    writeU32(kFrameHeaderSize + payloadLen, crc);
    return out;
}

bool PacketCodec::tryDecode(std::vector<uint8_t>& rxBuffer, NetPacket& outPacket, bool& outFatalError) {
    outFatalError = false;
    if (rxBuffer.size() < kFrameHeaderSize + 4) return false;

    uint32_t magic = 0;
    uint16_t proto = 0;
    uint16_t typeRaw = 0;
    uint32_t sender = 0;
    uint32_t seq = 0;
    uint32_t payloadLen = 0;

    std::memcpy(&magic, rxBuffer.data() + 0, 4);
    std::memcpy(&proto, rxBuffer.data() + 4, 2);
    std::memcpy(&typeRaw, rxBuffer.data() + 6, 2);
    std::memcpy(&sender, rxBuffer.data() + 8, 4);
    std::memcpy(&seq, rxBuffer.data() + 12, 4);
    std::memcpy(&payloadLen, rxBuffer.data() + 16, 4);

    if (magic != kNetMagic || proto != kNetProtocolVersion || payloadLen > kMaxPacketPayload) {
        outFatalError = true;
        return false;
    }

    const size_t totalFrame = kFrameHeaderSize + payloadLen + 4;
    if (rxBuffer.size() < totalFrame) return false;

    uint32_t expectedCrc = 0;
    std::memcpy(&expectedCrc, rxBuffer.data() + kFrameHeaderSize + payloadLen, 4);
    const uint32_t actualCrc = utils::crc32(rxBuffer.data(), kFrameHeaderSize + payloadLen);
    if (expectedCrc != actualCrc) {
        outFatalError = true;
        return false;
    }

    outPacket.protocolVersion = proto;
    outPacket.type = static_cast<PacketType>(typeRaw);
    outPacket.senderPeerId = sender;
    outPacket.sequence = seq;
    outPacket.payload.assign(
        rxBuffer.begin() + static_cast<ptrdiff_t>(kFrameHeaderSize),
        rxBuffer.begin() + static_cast<ptrdiff_t>(kFrameHeaderSize + payloadLen)
    );

    rxBuffer.erase(rxBuffer.begin(), rxBuffer.begin() + static_cast<ptrdiff_t>(totalFrame));
    return true;
}

std::vector<uint8_t> PacketCodec::encodeRoomBeacon(const LanRoomInfo& room) {
    std::vector<uint8_t> buf;
    auto pushStr = [&](std::string_view s) {
        uint16_t len = static_cast<uint16_t>(std::min<size_t>(s.size(), 255));
        buf.push_back(static_cast<uint8_t>(len & 0xFF));
        buf.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
        buf.insert(buf.end(), s.begin(), s.begin() + len);
    };
    auto pushPod = [&](auto v) {
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        buf.insert(buf.end(), p, p + sizeof(v));
    };

    pushStr(room.roomCode);
    pushStr(room.roomName);
    pushStr(room.hostIp);
    pushPod(room.tcpPort);
    buf.push_back(room.isCollab ? 1 : 0);
    buf.push_back(room.isPlatformer ? 1 : 0);
    pushPod(room.levelId);
    pushStr(room.levelName);
    pushPod(room.currentPlayers);
    pushPod(room.maxPlayers);

    NetPacket pkt;
    pkt.type = PacketType::RoomDiscoveryBeacon;
    pkt.payload = std::move(buf);
    return encode(pkt);
}

bool PacketCodec::decodeRoomBeacon(const std::vector<uint8_t>& data, LanRoomInfo& outRoom) {
    std::vector<uint8_t> copy = data;
    NetPacket pkt;
    bool fatal = false;
    if (!tryDecode(copy, pkt, fatal) || pkt.type != PacketType::RoomDiscoveryBeacon) {
        return false;
    }

    size_t pos = 0;
    const auto& p = pkt.payload;
    auto readStr = [&](std::string& out) -> bool {
        if (pos + 2 > p.size()) return false;
        uint16_t len = static_cast<uint16_t>(p[pos]) | (static_cast<uint16_t>(p[pos + 1]) << 8);
        pos += 2;
        if (pos + len > p.size()) return false;
        out.assign(reinterpret_cast<const char*>(p.data() + pos), len);
        pos += len;
        return true;
    };
    auto readPod = [&](auto& out) -> bool {
        if (pos + sizeof(out) > p.size()) return false;
        std::memcpy(&out, p.data() + pos, sizeof(out));
        pos += sizeof(out);
        return true;
    };

    uint8_t bCollab = 0;
    uint8_t bPlat = 0;
    if (!readStr(outRoom.roomCode) || !readStr(outRoom.roomName) || !readStr(outRoom.hostIp) ||
        !readPod(outRoom.tcpPort) || !readPod(bCollab) || !readPod(bPlat) ||
        !readPod(outRoom.levelId) || !readStr(outRoom.levelName) ||
        !readPod(outRoom.currentPlayers) || !readPod(outRoom.maxPlayers)) {
        return false;
    }
    outRoom.isCollab = (bCollab != 0);
    outRoom.isPlatformer = (bPlat != 0);
    outRoom.lastSeenEpoch = utils::currentEpochSeconds();
    return true;
}

std::string LanUtilities::detectLocalIpv4() {
#if defined(__ANDROID__) && __ANDROID_API__ >= 24
    struct ifaddrs* ifa = nullptr;
    if (getifaddrs(&ifa) != 0 || !ifa) return "127.0.0.1";

    std::string best = "127.0.0.1";
    for (auto* cur = ifa; cur != nullptr; cur = cur->ifa_next) {
        if (!cur->ifa_addr || cur->ifa_addr->sa_family != AF_INET) continue;
        const auto* addr = reinterpret_cast<const struct sockaddr_in*>(cur->ifa_addr);
        char ip[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip))) continue;
        std::string s(ip);
        if (s == "127.0.0.1") continue;
        // Prefer standard Wi-Fi / mobile hotspot private subnets
        if (s.rfind("192.168.", 0) == 0 || s.rfind("10.", 0) == 0 || s.rfind("172.", 0) == 0) {
            best = s;
            break;
        }
        best = s;
    }
    freeifaddrs(ifa);
    return best;
#else
    return "127.0.0.1";
#endif
}

std::string LanUtilities::generateRoomCode(uint16_t port, std::string_view ip) {
    uint32_t h = utils::crc32(ip) ^ (static_cast<uint32_t>(port) * 2654435761u);
    char code[16]{};
    std::snprintf(code, "GD-%04X", static_cast<unsigned int>(h & 0xFFFFu));
    return std::string(code);
}

bool LanUtilities::parseQrOrJoinUri(
    std::string_view uri,
    std::string& outIp,
    uint16_t& outPort,
    std::string& outCode
) {
    // Expected format: gder://192.168.43.1:22081/GD-1A2B or 192.168.43.1:22081
    std::string_view s = uri;
    if (s.rfind("gder://", 0) == 0) {
        s.remove_prefix(7);
    }
    const auto slashPos = s.find('/');
    std::string_view hostPort = (slashPos == std::string_view::npos) ? s : s.substr(0, slashPos);
    if (slashPos != std::string_view::npos) {
        outCode = std::string(s.substr(slashPos + 1));
    }

    const auto colonPos = hostPort.find(':');
    if (colonPos == std::string_view::npos) {
        outIp = std::string(hostPort);
        return !outIp.empty();
    }
    outIp = std::string(hostPort.substr(0, colonPos));
    try {
        int p = std::stoi(std::string(hostPort.substr(colonPos + 1)));
        if (p <= 0 || p > 65535) return false;
        outPort = static_cast<uint16_t>(p);
    } catch (...) {
        return false;
    }
    return !outIp.empty();
}

} // namespace gder::network
