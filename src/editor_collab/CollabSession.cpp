#include "gder/EditorCollab.hpp"
#include "gder/Utils.hpp"

#include <algorithm>
#include <cstring>

namespace gder::editor_collab {

namespace {
constexpr uint16_t kCollabDiscoveryPort = 22080;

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

bool CollabSession::createRoom(
    std::string_view roomName,
    std::string_view hostNickname,
    bool isPlatformer,
    int64_t levelId,
    std::string_view levelName,
    uint16_t port,
    std::string& outError
) {
    m_localPeerId = 1;
    m_localNickname = std::string(hostNickname);

    m_roomInfo = {};
    m_roomInfo.hostIp = network::LanUtilities::detectLocalIpv4();
    m_roomInfo.tcpPort = port;
    m_roomInfo.roomCode = network::LanUtilities::generateRoomCode(port, m_roomInfo.hostIp);
    m_roomInfo.roomName = std::string(roomName);
    m_roomInfo.isCollab = true;
    m_roomInfo.isPlatformer = isPlatformer;
    m_roomInfo.levelId = levelId;
    m_roomInfo.levelName = std::string(levelName);
    m_roomInfo.currentPlayers = 1;
    m_roomInfo.maxPlayers = 8;

    m_participants.clear();
    m_participants[1] = CollabParticipant{1, m_localNickname, 0x8B5CF6FF, 0.0f, 0.0f, 0, "Host Editing"};

    m_transport.setPacketHandler([this](uint32_t peerId, const network::NetPacket& pkt) {
        handlePacket(peerId, pkt);
    });
    return m_transport.startHost(port, kCollabDiscoveryPort, m_roomInfo, outError);
}

bool CollabSession::joinRoom(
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
    m_roomInfo.isCollab = true;

    m_transport.setPacketHandler([this](uint32_t peerId, const network::NetPacket& pkt) {
        handlePacket(peerId, pkt);
    });
    if (!m_transport.connectClient(ip, port, outError)) {
        return false;
    }

    network::NetPacket joinPkt;
    joinPkt.type = network::PacketType::CollabJoin;
    joinPkt.senderPeerId = m_localPeerId;
    joinPkt.sequence = m_seq++;
    appendStr(joinPkt.payload, m_localNickname);
    appendStr(joinPkt.payload, roomCode);
    m_transport.enqueueSend(0, std::move(joinPkt));
    return true;
}

void CollabSession::leaveRoom() {
    m_transport.stop();
    m_participants.clear();
    m_objectLocks.clear();
}

void CollabSession::tick() {
    m_transport.pumpIncomingOnMainThread();
}

void CollabSession::broadcastDelta(const CollabObjectDelta& delta) {
    network::NetPacket pkt;
    pkt.type = network::PacketType::CollabObjectOp;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;

    auto& p = pkt.payload;
    p.push_back(static_cast<uint8_t>(delta.kind));
    p.push_back(delta.isPlatformerLevel ? 1 : 0);
    appendPod(p, delta.objectState.uid);
    appendPod(p, delta.objectState.objectId);
    appendPod(p, delta.objectState.x);
    appendPod(p, delta.objectState.y);
    appendPod(p, delta.objectState.rotation);
    appendPod(p, delta.objectState.scaleX);
    appendPod(p, delta.objectState.scaleY);
    appendPod(p, delta.objectState.editorLayer);
    appendPod(p, delta.objectState.colorChannel);
    p.push_back(delta.objectState.isTrigger ? 1 : 0);
    p.push_back(delta.objectState.isPlatformerSpecific ? 1 : 0);
    appendPod(p, static_cast<uint16_t>(delta.objectState.groups.size()));
    for (int32_t g : delta.objectState.groups) appendPod(p, g);
    appendStr(p, delta.historyLabel);

    better_edit::EditorCommand cmd;
    cmd.label = delta.historyLabel;
    cmd.after.push_back(delta.objectState);
    m_sharedHistory.push(std::move(cmd));

    m_transport.enqueueSend(0, std::move(pkt));
}

void CollabSession::broadcastCursor(float worldX, float worldY, uint64_t selectedUid, std::string_view status) {
    network::NetPacket pkt;
    pkt.type = network::PacketType::CollabCursorUpdate;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, worldX);
    appendPod(pkt.payload, worldY);
    appendPod(pkt.payload, selectedUid);
    appendStr(pkt.payload, status);
    m_transport.enqueueSend(0, std::move(pkt));
}

bool CollabSession::requestObjectLock(uint64_t objectUid) {
    auto it = m_objectLocks.find(objectUid);
    if (it != m_objectLocks.end() && it->second != m_localPeerId) {
        return false;
    }
    m_objectLocks[objectUid] = m_localPeerId;

    network::NetPacket pkt;
    pkt.type = network::PacketType::CollabObjectLock;
    pkt.senderPeerId = m_localPeerId;
    pkt.sequence = m_seq++;
    appendPod(pkt.payload, objectUid);
    pkt.payload.push_back(1);
    m_transport.enqueueSend(0, std::move(pkt));
    return true;
}

void CollabSession::releaseObjectLock(uint64_t objectUid) {
    auto it = m_objectLocks.find(objectUid);
    if (it != m_objectLocks.end() && it->second == m_localPeerId) {
        m_objectLocks.erase(it);
        network::NetPacket pkt;
        pkt.type = network::PacketType::CollabObjectLock;
        pkt.senderPeerId = m_localPeerId;
        pkt.sequence = m_seq++;
        appendPod(pkt.payload, objectUid);
        pkt.payload.push_back(0);
        m_transport.enqueueSend(0, std::move(pkt));
    }
}

bool CollabSession::isLockedByOther(uint64_t objectUid) const {
    auto it = m_objectLocks.find(objectUid);
    return it != m_objectLocks.end() && it->second != m_localPeerId;
}

std::string CollabSession::buildQrPayload() const {
    return "gder://" + m_roomInfo.hostIp + ":" + std::to_string(m_roomInfo.tcpPort) + "/" + m_roomInfo.roomCode;
}

std::vector<CollabParticipant> CollabSession::participants() const {
    std::vector<CollabParticipant> out;
    for (const auto& [id, p] : m_participants) out.push_back(p);
    return out;
}

std::vector<CollabObjectDelta> CollabSession::drainRemoteDeltas() {
    std::vector<CollabObjectDelta> out;
    out.swap(m_pendingRemoteDeltas);
    return out;
}

void CollabSession::handlePacket(uint32_t peerId, const network::NetPacket& pkt) {
    size_t pos = 0;
    const auto& buf = pkt.payload;

    if (pkt.type == network::PacketType::CollabJoin) {
        std::string nick;
        std::string code;
        if (!readStr(buf, pos, nick) || !readStr(buf, pos, code)) return;
        static constexpr uint32_t kColors[] = {0x3B82F6FF, 0x10B981FF, 0xF59E0BFF, 0xEC4899FF, 0x06B6D4FF};
        m_participants[peerId] = CollabParticipant{
            peerId, nick, kColors[peerId % 5], 0.0f, 0.0f, 0, "Connected"
        };
    } else if (pkt.type == network::PacketType::CollabCursorUpdate) {
        float x = 0, y = 0;
        uint64_t uid = 0;
        std::string status;
        if (!readPod(buf, pos, x) || !readPod(buf, pos, y) ||
            !readPod(buf, pos, uid) || !readStr(buf, pos, status)) return;
        auto& part = m_participants[peerId];
        part.peerId = peerId;
        part.cursorX = x;
        part.cursorY = y;
        part.selectedObjectUid = uid;
        part.editingStatus = status;
    } else if (pkt.type == network::PacketType::CollabObjectLock) {
        uint64_t uid = 0;
        if (!readPod(buf, pos, uid) || pos >= buf.size()) return;
        bool locked = buf[pos] != 0;
        if (locked) m_objectLocks[uid] = peerId;
        else if (m_objectLocks[uid] == peerId) m_objectLocks.erase(uid);
    } else if (pkt.type == network::PacketType::CollabObjectOp) {
        if (buf.size() < 2) return;
        CollabObjectDelta d;
        d.authorPeerId = peerId;
        d.kind = static_cast<CollabOpKind>(buf[0]);
        d.isPlatformerLevel = (buf[1] != 0);
        pos = 2;
        uint8_t trig = 0, platSpec = 0;
        uint16_t grpCount = 0;
        if (!readPod(buf, pos, d.objectState.uid) || !readPod(buf, pos, d.objectState.objectId) ||
            !readPod(buf, pos, d.objectState.x) || !readPod(buf, pos, d.objectState.y) ||
            !readPod(buf, pos, d.objectState.rotation) || !readPod(buf, pos, d.objectState.scaleX) ||
            !readPod(buf, pos, d.objectState.scaleY) || !readPod(buf, pos, d.objectState.editorLayer) ||
            !readPod(buf, pos, d.objectState.colorChannel) || !readPod(buf, pos, trig) ||
            !readPod(buf, pos, platSpec) || !readPod(buf, pos, grpCount)) return;
        d.objectState.isTrigger = (trig != 0);
        d.objectState.isPlatformerSpecific = (platSpec != 0);
        d.objectState.groups.resize(grpCount);
        for (uint16_t i = 0; i < grpCount; ++i) {
            if (!readPod(buf, pos, d.objectState.groups[i])) return;
        }
        readStr(buf, pos, d.historyLabel);

        better_edit::EditorCommand cmd;
        cmd.label = d.historyLabel;
        cmd.after.push_back(d.objectState);
        m_sharedHistory.push(std::move(cmd));

        m_pendingRemoteDeltas.push_back(std::move(d));
        if (m_transport.isHost()) {
            m_transport.enqueueSend(0, pkt);
        }
    }
}

} // namespace gder::editor_collab
