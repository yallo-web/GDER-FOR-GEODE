#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>

namespace gder {

inline constexpr std::string_view kModId = "gder.ultimate";
inline constexpr std::string_view kModVersion = "1.0.0";
inline constexpr std::string_view kTargetGdVersion = "2.2081";
inline constexpr uint32_t kSaveMagic = 0x52454447; // "GDER" little-endian
inline constexpr uint16_t kCurrentSaveFormatVersion = 2;

enum class GameModeType : uint8_t {
    Classic = 0,
    Platformer = 1
};

enum class PlayerForm : uint8_t {
    Cube = 0,
    Ship = 1,
    Ball = 2,
    Ufo = 3,
    Wave = 4,
    Robot = 5,
    Spider = 6,
    Swing = 7
};

enum class AutosaveInterval : uint8_t {
    Sec15 = 0,
    Sec30 = 1,
    Sec60 = 2,
    Sec120 = 3,
    CheckpointOnly = 4,
    ManualOnly = 5
};

enum class SaveCompatibilityStatus : uint8_t {
    Compatible = 0,
    MinorWarning = 1,
    LevelVersionMismatch = 2,
    GameVersionMismatch = 3,
    SaveFormatIncompatible = 4,
    Corrupted = 5
};

struct PlayerPhysicsSnapshot {
    double posX = 0.0;
    double posY = 0.0;
    double velX = 0.0;
    double velY = 0.0;
    double platformerXVelocity = 0.0;
    float rotation = 0.0f;
    float scale = 1.0f;
    float speedMultiplier = 1.0f;
    PlayerForm form = PlayerForm::Cube;
    bool isPlatformer = false;
    bool gravityFlipped = false;
    bool isMini = false;
    bool isDual = false;
    bool isDashing = false;
    bool isUpsideDown = false;
    bool isDead = false;
    bool onGround = false;
};

struct CameraSnapshot {
    float x = 0.0f;
    float y = 0.0f;
    float zoom = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float rotation = 0.0f;
    bool locked = false;
};

struct TriggerCounterEntry {
    int32_t itemId = 0;
    int32_t value = 0;
};

struct PlatformerCheckpointData {
    uint64_t checkpointId = 0;
    std::string name;
    int64_t createdAtEpoch = 0;
    double elapsedSeconds = 0.0;
    float progressPercent = 0.0f;
    uint32_t attemptsAtCreation = 0;
    PlayerPhysicsSnapshot player1;
    bool hasPlayer2 = false;
    PlayerPhysicsSnapshot player2;
    CameraSnapshot camera;
    std::vector<TriggerCounterEntry> itemCounters;
    std::vector<int32_t> activeGroupStates;
};

struct PlatformerSaveSlot {
    uint64_t slotId = 0;
    uint32_t slotIndex = 1; // 1-based user slot index
    std::string slotName;
    int64_t levelId = 0;
    std::string levelName;
    std::string levelCreator;
    std::string levelDataHash;
    std::string gameVersion = std::string(kTargetGdVersion);
    uint16_t saveFormatVersion = kCurrentSaveFormatVersion;
    std::vector<std::string> activeModsSignature;

    int64_t savedAtEpoch = 0;
    double elapsedSeconds = 0.0;
    float progressPercent = 0.0f;
    uint32_t attempts = 0;
    bool isAutosave = false;
    bool isBackup = false;

    PlayerPhysicsSnapshot player1;
    bool hasPlayer2 = false;
    PlayerPhysicsSnapshot player2;
    CameraSnapshot camera;
    std::vector<TriggerCounterEntry> itemCounters;
    std::vector<int32_t> activeGroupStates;
    std::vector<PlatformerCheckpointData> checkpoints;

    // Honest limitation flags recorded at save time
    bool dynamicSpawnTriggersPartiallyRestored = true;
    bool arbitraryShaderUniformsRestored = false;
};

struct PlatformerLevelRecord {
    int64_t levelId = 0;
    std::string levelName;
    std::string levelCreator;
    std::string latestLevelHash;
    float bestPercent = 0.0f;
    double bestTimeSeconds = 0.0;
    bool completed = false;
    uint32_t totalAttempts = 0;
    uint32_t totalResumes = 0;
    int64_t lastPlayedEpoch = 0;
    uint64_t lastSlotId = 0;
    std::vector<PlatformerSaveSlot> slots;
    std::vector<PlatformerCheckpointData> standaloneCheckpoints;
};

struct PlatformerProgressStats {
    uint32_t completedLevels = 0;
    int64_t currentLevelId = 0;
    std::string currentLevelName;
    float bestRunPercent = 0.0f;
    double totalPlaytimeSeconds = 0.0;
    uint32_t totalAttempts = 0;
    uint32_t totalCheckpoints = 0;
    uint32_t totalResumes = 0;
    std::vector<std::string> runHistory;
    std::string lastSavedLocationLabel;
    std::vector<std::string> resumeHistory;
};

struct ClassicCheckpointData {
    uint64_t id = 0;
    std::string label;
    float percent = 0.0f;
    double posX = 0.0;
    double posY = 0.0;
    double velY = 0.0;
    PlayerForm form = PlayerForm::Cube;
    bool gravityFlipped = false;
    bool isMini = false;
    bool isDual = false;
    float speedMultiplier = 1.0f;
    int64_t createdAtEpoch = 0;
};

struct ClassicLevelSave {
    int64_t levelId = 0;
    std::string levelName;
    float bestNormalPercent = 0.0f;
    float bestPracticePercent = 0.0f;
    uint32_t totalAttempts = 0;
    double totalPracticeSeconds = 0.0;
    int64_t updatedAtEpoch = 0;
    std::vector<uint32_t> attemptHistoryPercents;
    std::vector<ClassicCheckpointData> checkpoints;
};

struct EditorProjectSave {
    int64_t projectId = 0;
    std::string projectName;
    bool isPlatformer = false;
    int64_t lastEditedEpoch = 0;
    uint32_t objectCount = 0;
    float gridSize = 30.0f;
    int32_t activeLayer = -1;
    std::vector<int32_t> favoriteObjectIds;
};

struct LanSavedConfig {
    std::string nickname = "GDER_Player";
    std::string lastIp = "192.168.43.1";
    uint16_t lastCollabPort = 22081;
    uint16_t lastMultiplayerPort = 22082;
    std::string lastRoomCode;
    bool autoReconnect = true;
    uint32_t tickRateHz = 30;
    std::vector<std::string> recentRooms;
};

struct GameplayConfig {
    // Practice Tools
    bool enhancedPractice = true;
    bool checkpointHistoryEnabled = true;
    bool savePracticeState = true;
    bool showAttemptCounter = true;
    bool showRunStats = true;
    bool autoSavePracticeCheckpoints = true;

    // Game Customization
    float gameSpeed = 1.0f;
    bool speedhackEnabled = false;
    float cameraZoomOverride = 1.0f;
    bool cameraCustomEnabled = false;
    float cameraOffsetX = 0.0f;
    float cameraOffsetY = 0.0f;
    bool disableParticles = false;
    bool disableShakeEffects = false;
    bool hideAttemptText = false;
    bool showFpsCounter = true;
    bool showTpsCounter = false;

    // Visual Tools
    bool hideBackground = false;
    bool hideGround = false;
    bool customTrailColorEnabled = false;
    uint32_t customPrimaryColorRgba = 0x8B5CF6FF;
    uint32_t customSecondaryColorRgba = 0x3B82F6FF;
    float playerOpacity = 1.0f;
    float portalOpacity = 1.0f;
    bool lowDetailBoost = false;
    bool performanceMode = false;

    // Platformer Tools
    AutosaveInterval platformerAutosave = AutosaveInterval::Sec30;
    bool platformerVerifyLevelHash = true;

    // Android UI
    float uiScale = 1.0f;
    bool showDebugLog = false;
    bool showNetworkStats = false;
    bool showRamStats = false;
};

struct GderProfile {
    std::string profileId;
    std::string displayName;
    int64_t createdAtEpoch = 0;
    int64_t lastUsedEpoch = 0;
    GameplayConfig gameplay;
    std::vector<std::string> favoriteFeatures;
    std::vector<PlatformerLevelRecord> platformerLevels;
    PlatformerProgressStats platformerStats;
    std::vector<ClassicLevelSave> classicLevels;
    std::vector<EditorProjectSave> editorProjects;
    LanSavedConfig lanConfig;
};

struct LocalSaveFile {
    uint32_t magic = kSaveMagic;
    uint16_t formatVersion = kCurrentSaveFormatVersion;
    int64_t savedAtEpoch = 0;
    std::string activeProfileId = "default";
    std::string gdVersion = std::string(kTargetGdVersion);
    std::string modVersion = std::string(kModVersion);
    std::vector<GderProfile> profiles;
    uint32_t payloadCrc32 = 0;
};

} // namespace gder
