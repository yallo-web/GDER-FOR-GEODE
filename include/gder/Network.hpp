#pragma once

#include "gder/Types.hpp"
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace gder::network {

inline constexpr uint32_t kNetMagic = 0x314E4447; // "GDN1"
inline constexpr uint16_t kNetProtocolVersion = 1;

enum class PacketType : uint16_t {
    HandshakeReq = 1,
    HandshakeAck = 2,
    Ping = 3,
    Pong = 4,
    RoomDiscoveryQuery = 10,
    RoomDiscoveryBeacon = 11,

    // Editor Collab
    CollabJoin = 100,
    CollabLeave = 101,
    CollabSnapshotSync = 102,
    CollabObjectOp = 103,
    CollabCursorUpdate = 104,
    CollabObjectLock = 105,
    CollabHistoryEvent = 106,

    // LAN Multiplayer
    MpJoin = 200,
    MpLeave = 201,
    MpRoomState = 202,
    MpSelectLevel = 203,
    MpLaunchLevel = 204,
    MpRestart = 205,
    MpClassicPlayerState = 206,
    MpPlatformerPlayerState = 207,
    MpSpectateTarget = 208
};

struct NetPacket {
    uint16_t protocolVersion = kNetProtocolVersion;
    PacketType type = PacketType::Ping;
    uint32_t senderPeerId = 0;
    uint32_t sequence = 0;
    std::vector<uint8_t> payload;
};

struct LanRoomInfo {
    std::string roomCode;
    std::string roomName;
    std::string hostIp;
    uint16_t tcpPort = 22081;
    bool isCollab = false;
    bool isPlatformer = false;
    int64_t levelId = 0;
    std::string levelName;
    uint16_t currentPlayers = 1;
    uint16_t maxPlayers = 8;
    int64_t lastSeenEpoch = 0;
};

class PacketCodec {
public:
    static std::vector<uint8_t> encode(const NetPacket& pkt);
    static bool tryDecode(std::vector<uint8_t>& rxBuffer, NetPacket& outPacket, bool& outFatalError);
    static std::vector<uint8_t> encodeRoomBeacon(const LanRoomInfo& room);
    static bool decodeRoomBeacon(const std::vector<uint8_t>& data, LanRoomInfo& outRoom);
};

class LanUtilities {
public:
    static std::string detectLocalIpv4();
    static std::string generateRoomCode(uint16_t port, std::string_view ip);
    static bool parseQrOrJoinUri(std::string_view uri, std::string& outIp, uint16_t& outPort, std::string& outCode);
};

class LanTransport {
public:
    using PacketHandler = std::function<void(uint32_t peerId, const NetPacket& pkt)>;

    LanTransport();
    ~LanTransport();

    bool startHost(uint16_t tcpPort, uint16_t discoveryUdpPort, const LanRoomInfo& roomInfo, std::string& outError);
    bool connectClient(std::string_view hostIp, uint16_t tcpPort, std::string& outError);
    void stop();

    void broadcastDiscoveryBeacon(uint16_t discoveryUdpPort, const LanRoomInfo& roomInfo);
    std::vector<LanRoomInfo> pollDiscoveredRooms(uint16_t discoveryUdpPort, int timeoutMs = 40);

    void enqueueSend(uint32_t targetPeerId, NetPacket pkt); // 0 = broadcast to all peers
    void setPacketHandler(PacketHandler handler);
    void pumpIncomingOnMainThread(); // Drains thread-safe decoded queue without blocking

    bool isRunning() const noexcept { return m_running.load(); }
    bool isHost() const noexcept { return m_isHost.load(); }
    uint64_t bytesSent() const noexcept { return m_bytesSent.load(); }
    uint64_t bytesRecv() const noexcept { return m_bytesRecv.load(); }
    uint32_t peerCount() const;

private:
    void ioLoop();

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_isHost{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<uint64_t> m_bytesSent{0};
    std::atomic<uint64_t> m_bytesRecv{0};

    int m_listenFd = -1;
    int m_udpFd = -1;
    uint16_t m_discoveryPort = 22080;
    LanRoomInfo m_hostedRoom;

    struct PeerConn {
        uint32_t peerId = 0;
        int fd = -1;
        std::vector<uint8_t> rxBuf;
        std::deque<std::vector<uint8_t>> txQueue;
        int64_t lastActivityEpoch = 0;
    };

    mutable std::mutex m_netMutex;
    std::vector<PeerConn> m_peers;
    uint32_t m_nextPeerId = 1;

    struct InboundItem {
        uint32_t peerId = 0;
        NetPacket packet;
    };
    std::mutex m_inboundMutex;
    std::deque<InboundItem> m_inboundQueue;
    PacketHandler m_handler;

    std::thread m_ioThread;
};

} // namespace gder::network
