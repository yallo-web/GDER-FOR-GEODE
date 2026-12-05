#include "gder/Multiplayer.hpp"

#include <algorithm>
#include <cstring>

namespace gder::multiplayer {

namespace {
constexpr uint16_t kMpDiscoveryPort = 22080;

void appendStr(std::vector<uint8_t>& buf, std::string_view s) {
    uint16_t len = static_cast<uint16_t>(std::min<size_t>(s.size(), 65535));
    buf.push_back(static_cast<uint8_t>(len & 0xFF));
    buf.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
    buf.insert(buf.end(), s.begin(), s.begin() + len);
}

bool readStr(const std::vector<uint8_t>& buf, size_t& pos, std::string& out) {
    if (pos + 2 > buf.size()) return false;
    uint16_t len = static_cast<uint16_t>(buf[pos]) | (static_cast<uint16_t>(buf[pos + 1]) << 8);
    pos += 2;
    if (pos + len > buf.size()) return false;
    out.assign(reinterpret_cast<const char*>(buf.data() + pos), len);
    pos += len;
    return true;
}

template <typename T>
void appendPod(std::vector<uint8_t>& buf, T v) {
    const auto* p = reinterpret_cast<const uint8_t*>(&v);
    buf.insert(buf.end(), p, p + sizeof(T));
}

template <typename T>
bool readPod(const std::vector<uint8_t>& buf, size_t& pos, T& out) {
    if (pos + sizeof(T) > buf.size()) return false;
    std::memcpy(&out, buf.data() + pos, sizeof(T));
    pos += sizeof(T);
    return true;
}
} // namespace

bool MultiplayerSession::createRoom(
    const RoomConfig& cfg,
    std::string_view hostNickname,
    int64_t levelId,
    std::string_view levelName,
    bool isPlatformer,
    uint16_t port,
    std::string& outError
) {
    m_config = cfg;
    m_localPeerId = 1;
    m_localNickname = std::string(hostNickname);

    m_roomInfo = {};
    m_roomInfo.hostIp = network::LanUtilities::detectLocalIpv4();
    m_roomInfo.tcpPort = port;
    m_roomInfo.roomCode = network::LanUtilities::generateRoomCode(port, m_roomInfo.hostIp);
    m_roomInfo.roomName = cfg.roomName;
    m_roomInfo.isCollab = false;
    m_roomInfo.isPlatformer = isPlatformer;
    m_roomInfo.levelId = levelId;
    m_roomInfo.levelName = std::string(levelName);
    m_roomInfo.currentPlayers = 1;
    m_roomInfo.maxPlayers = cfg.maxPlayers;

    m_peers.clear();
    MultiplayerPeer hostPeer;
    hostPeer.peerId = 1;
    hostPeer.nickname = m_localNickname;
    hostPeer.isHost = true;
    m_peers[1] = std::move(hostPeer);

    m_transport.setPacketHandler([this](uint32_t peerId, const network::NetPacket& pkt) {
        handlePacket(peerId, pkt);
    });
    return m_transport.startHost(port, kMpDiscoveryPort, m_roomInfo, outError);
}

bool MultiplayerSession::joinRoom(
    std::string_view ip,
    uint16_t port,
    std::string_view roomCode,
    std::string_view nickname,
    std::string& outError
) {
    m_localNickname = std::string(nickname);
    m_roomInfo.hostIp = std::string(ip);
    m_roomInfo.tcpPort = port;
    m_roomInfo.roomCode = std::string(roomCode);
    m_roomInfo.isCollab = false;

    m_transport.setPacketHandler([this](uint32_t peerId, const network::NetPacket& pkt) {
        handlePacket(peerId, pkt);
    });
    if (!m_transport.connectClient(ip, port, outError)) return false;

    network::NetPacket joinPkt;
    joinPkt.type = network::PacketType::MpJoin;
    joinPkt.senderPeerId = m_localPeerId;
    joinPkt.sequence = m_seq++;
    appendStr(joinPkt.payload, m_localNickname);
    appendStr(joinPkt.payload, roomCode);
    m_transport.enqueueSend(0, std::move(joinPkt));
    return true;
}

void MultiplayerSession::leaveRoom() {
    m_transport.stop();
    m_peers.clear();
}

void MultiplayerSession::tick() {
    m_transport.pumpIncomingOnMainThread();
}

void MultiplayerSession::hostSelectLevel(int64_t levelId, std::string_view levelName, bool isPlatformer) {
    m_roomInfo.levelId = levelId;
    m_roomInfo.levelName = std::string(levelName);
    m_roomInfo.isPlatformer = isPlatformer;

    network::NetPacket pkt;
    pkt.type = network::PacketType::MpSelectLevel;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, levelId);
    pkt.payload.push_back(isPlatformer ? 1 : 0);
    appendStr(pkt.payload, levelName);
    m_transport.enqueueSend(0, std::move(pkt));
}

void MultiplayerSession::hostLaunchLevel() {
    m_launchPending = true;
    network::NetPacket pkt;
    pkt.type = network::PacketType::MpLaunchLevel;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, m_roomInfo.levelId);
    pkt.payload.push_back(m_roomInfo.isPlatformer ? 1 : 0);
    m_transport.enqueueSend(0, std::move(pkt));
}

void MultiplayerSession::triggerSharedRestart() {
    m_restartPending = true;
    network::NetPacket pkt;
    pkt.type = network::PacketType::MpRestart;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    m_transport.enqueueSend(0, std::move(pkt));
}

void MultiplayerSession::sendClassicState(const ClassicPlayerNetState& state) {
    if (m_roomInfo.isPlatformer) return; // Strict mode separation
    network::NetPacket pkt;
    pkt.type = network::PacketType::MpClassicPlayerState;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, state);
    m_transport.enqueueSend(0, std::move(pkt));
}

void MultiplayerSession::sendPlatformerState(const PlatformerPlayerNetState& state) {
    if (!m_roomInfo.isPlatformer) return; // Strict mode separation
    network::NetPacket pkt;
    pkt.type = network::PacketType::MpPlatformerPlayerState;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, state);
    m_transport.enqueueSend(0, std::move(pkt));
}

void MultiplayerSession::setSpectateTarget(uint32_t targetPeerId) {
    auto& me = m_peers[m_localPeerId];
    me.spectating = (targetPeerId != 0);
    me.spectateTargetPeerId = targetPeerId;
    network::NetPacket pkt;
    pkt.type = network::PacketType::MpSpectateTarget;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, targetPeerId);
    m_transport.enqueueSend(0, std::move(pkt));
}

std::string MultiplayerSession::buildQrPayload() const {
    return "gder://" + m_roomInfo.hostIp + ":" + std::to_string(m_roomInfo.tcpPort) + "/" + m_roomInfo.roomCode;
}

std::vector<MultiplayerPeer> MultiplayerSession::peers() const {
    std::vector<MultiplayerPeer> out;
    for (const auto& [id, peer] : m_peers) out.push_back(peer);
    return out;
}

bool MultiplayerSession::consumeLaunchRequested(int64_t& outLevelId, bool& outIsPlatformer) {
    if (!m_launchPending) return false;
    m_launchPending = false;
    outLevelId = m_roomInfo.levelId;
    outIsPlatformer = m_roomInfo.isPlatformer;
    return true;
}

bool MultiplayerSession::consumeRestartRequested() {
    if (!m_restartPending) return false;
    m_restartPending = false;
    return true;
}

std::vector<network::LanRoomInfo> MultiplayerSession::browseLanRooms(uint16_t discoveryPort) {
    network::LanTransport probe;
    return probe.pollDiscoveredRooms(discoveryPort, 60);
}

void MultiplayerSession::handlePacket(uint32_t peerId, const network::NetPacket& pkt) {
    size_t pos = 0;
    const auto& buf = pkt.payload;

    if (pkt.type == network::PacketType::MpJoin) {
        std::string nick, code;
        if (!readStr(buf, pos, nick) || !readStr(buf, pos, code)) return;
        MultiplayerPeer p;
        p.peerId = peerId;
        p.nickname = nick;
        m_peers[peerId] = std::move(p);
    } else if (pkt.type == network::PacketType::MpSelectLevel) {
        int64_t lid = 0;
        uint8_t isPlat = 0;
        std::string lname;
        if (!readPod(buf, pos, lid) || !readPod(buf, pos, isPlat) || !readStr(buf, pos, lname)) return;
        m_roomInfo.levelId = lid;
        m_roomInfo.isPlatformer = (isPlat != 0);
        m_roomInfo.levelName = lname;
    } else if (pkt.type == network::PacketType::MpLaunchLevel) {
        int64_t lid = 0;
        uint8_t isPlat = 0;
        if (!readPod(buf, pos, lid) || !readPod(buf, pos, isPlat)) return;
        m_roomInfo.levelId = lid;
        m_roomInfo.isPlatformer = (isPlat != 0);
        m_launchPending = true;
    } else if (pkt.type == network::PacketType::MpRestart) {
        m_restartPending = true;
    } else if (pkt.type == network::PacketType::MpClassicPlayerState) {
        ClassicPlayerNetState st{};
        if (!readPod(buf, pos, st)) return;
        st.peerId = peerId;
        m_peers[peerId].peerId = peerId;
        m_peers[peerId].classicState = st;
        if (m_transport.isHost()) m_transport.enqueueSend(0, pkt);
    } else if (pkt.type == network::PacketType::MpPlatformerPlayerState) {
        PlatformerPlayerNetState st{};
        if (!readPod(buf, pos, st)) return;
        st.peerId = peerId;
        m_peers[peerId].peerId = peerId;
        m_peers[peerId].platformerState = st;
        if (m_transport.isHost()) m_transport.enqueueSend(0, pkt);
    } else if (pkt.type == network::PacketType::MpSpectateTarget) {
        uint32_t target = 0;
        if (!readPod(buf, pos, target)) return;
        m_peers[peerId].spectating = (target != 0);
        m_peers[peerId].spectateTargetPeerId = target;
    }
}

} // namespace gder::multiplayer
