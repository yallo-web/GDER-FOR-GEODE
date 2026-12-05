#pragma once

#include "gder/Network.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace gder::multiplayer {

struct ClassicPlayerNetState {
    uint32_t peerId = 0;
    double posX = 0.0;
    double posY = 0.0;
    double velY = 0.0;
    float rotation = 0.0f;
    float percent = 0.0f;
    PlayerForm form = PlayerForm::Cube;
    bool isMini = false;
    bool gravityFlipped = false;
    bool isDead = false;
    bool completed = false;
    uint32_t attempts = 1;
};

struct PlatformerPlayerNetState {
    uint32_t peerId = 0;
    double posX = 0.0;
    double posY = 0.0;
    double platformerXVelocity = 0.0;
    double velY = 0.0;
    float rotation = 0.0f;
    float progressPercent = 0.0f;
    double elapsedSeconds = 0.0;
    PlayerForm form = PlayerForm::Cube;
    bool facingLeft = false;
    bool gravityFlipped = false;
    bool isMini = false;
    bool isDead = false;
    bool completed = false;
    uint32_t checkpointsReached = 0;
    uint32_t attempts = 1;
};

struct MultiplayerPeer {
    uint32_t peerId = 0;
    std::string nickname;
    bool isHost = false;
    bool spectating = false;
    uint32_t spectateTargetPeerId = 0;
    ClassicPlayerNetState classicState;
    PlatformerPlayerNetState platformerState;
};

struct RoomConfig {
    std::string roomName = "GDER LAN Room";
    uint16_t maxPlayers = 8;
    bool sharedRestartEnabled = true;
    bool allowSpectate = true;
    uint32_t tickRateHz = 30;
};

class MultiplayerSession {
public:
    bool createRoom(
        const RoomConfig& cfg,
        std::string_view hostNickname,
        int64_t levelId,
        std::string_view levelName,
        bool isPlatformer,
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

    // Host commands
    void hostSelectLevel(int64_t levelId, std::string_view levelName, bool isPlatformer);
    void hostLaunchLevel();
    void triggerSharedRestart();

    // Separate Classic vs Platformer state broadcast (never confuses physics modes)
    void sendClassicState(const ClassicPlayerNetState& state);
    void sendPlatformerState(const PlatformerPlayerNetState& state);
    void setSpectateTarget(uint32_t targetPeerId);

    const network::LanRoomInfo& roomInfo() const noexcept { return m_roomInfo; }
    std::string buildQrPayload() const;
    std::vector<MultiplayerPeer> peers() const;
    bool consumeLaunchRequested(int64_t& outLevelId, bool& outIsPlatformer);
    bool consumeRestartRequested();

    static std::vector<network::LanRoomInfo> browseLanRooms(uint16_t discoveryPort = 22080);

private:
    void handlePacket(uint32_t peerId, const network::NetPacket& pkt);

    network::LanTransport m_transport;
    network::LanRoomInfo m_roomInfo;
    RoomConfig m_config;
    uint32_t m_localPeerId = 1;
    std::string m_localNickname = "Player";
    std::unordered_map<uint32_t, MultiplayerPeer> m_peers;
    bool m_launchPending = false;
    bool m_restartPending = false;
    uint32_t m_seq = 1;
};

} // namespace gder::multiplayer
