#pragma once

#include "gder/BetterEdit.hpp"
#include "gder/Network.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace gder::editor_collab {

struct CollabParticipant {
    uint32_t peerId = 0;
    std::string nickname;
    uint32_t colorRgba = 0x8B5CF6FF;
    float cursorX = 0.0f;
    float cursorY = 0.0f;
    uint64_t selectedObjectUid = 0;
    std::string editingStatus = "Idle";
};

enum class CollabOpKind : uint8_t {
    AddObject = 0,
    DeleteObject = 1,
    MoveObject = 2,
    RotateObject = 3,
    ScaleObject = 4,
    ColorObject = 5,
    TriggerUpdate = 6,
    GroupLayerUpdate = 7
};

struct CollabObjectDelta {
    CollabOpKind kind = CollabOpKind::MoveObject;
    uint32_t authorPeerId = 0;
    bool isPlatformerLevel = false;
    better_edit::EditorObjectState objectState;
    std::string historyLabel;
};

class CollabSession {
public:
    bool createRoom(
        std::string_view roomName,
        std::string_view hostNickname,
        bool isPlatformer,
        int64_t levelId,
        std::string_view levelName,
        uint16_t port,
        std::string& outError
    );

    bool joinRoom(
        std::string_view ip,
        uint16_t port,
        std::string_view roomCode,
        std::string_view nickname,
        std::string& outError
    );

    void leaveRoom();
    void tick();

    // Editor mutations synced across LAN peers
    void broadcastDelta(const CollabObjectDelta& delta);
    void broadcastCursor(float worldX, float worldY, uint64_t selectedUid, std::string_view status);
    bool requestObjectLock(uint64_t objectUid);
    void releaseObjectLock(uint64_t objectUid);
    bool isLockedByOther(uint64_t objectUid) const;

    const network::LanRoomInfo& roomInfo() const noexcept { return m_roomInfo; }
    std::string buildQrPayload() const;
    std::vector<CollabParticipant> participants() const;
    std::vector<CollabObjectDelta> drainRemoteDeltas();
    const better_edit::HistoryStack& sharedHistory() const noexcept { return m_sharedHistory; }

private:
    void handlePacket(uint32_t peerId, const network::NetPacket& pkt);

    network::LanTransport m_transport;
    network::LanRoomInfo m_roomInfo;
    uint32_t m_localPeerId = 1;
    std::string m_localNickname = "Host";
    std::unordered_map<uint32_t, CollabParticipant> m_participants;
    std::unordered_map<uint64_t, uint32_t> m_objectLocks; // uid -> ownerPeerId
    std::vector<CollabObjectDelta> m_pendingRemoteDeltas;
    better_edit::HistoryStack m_sharedHistory{200};
    uint32_t m_seq = 1;
};

} // namespace gder::editor_collab
