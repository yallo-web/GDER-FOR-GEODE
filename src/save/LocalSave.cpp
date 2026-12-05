#include "gder/Save.hpp"
#include "gder/Utils.hpp"

#include <cstring>
#include <type_traits>

namespace gder::save {

namespace {

constexpr uint32_t kSectionMeta = 0x4154454D; // "META"
constexpr uint32_t kSectionProf = 0x464F5250; // "PROF"
constexpr size_t kMaxStringBytes = 1024 * 1024;
constexpr size_t kMaxVecItems = 100000;

class BinWriter {
public:
    void writeU8(uint8_t v) { buf.push_back(v); }
    void writeBool(bool v) { buf.push_back(v ? 1 : 0); }

    template <typename T>
    void writePod(T v) {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto* p = reinterpret_cast<const uint8_t*>(&v);
        buf.insert(buf.end(), p, p + sizeof(T));
    }

    void writeStr(std::string_view s) {
        const uint32_t len = static_cast<uint32_t>(s.size());
        writePod(len);
        buf.insert(buf.end(), s.begin(), s.end());
    }

    void writeBytes(const std::vector<uint8_t>& bytes) {
        buf.insert(buf.end(), bytes.begin(), bytes.end());
    }

    std::vector<uint8_t> buf;
};

class BinReader {
public:
    BinReader(const uint8_t* ptr, size_t size) : m_ptr(ptr), m_size(size) {}

    bool readU8(uint8_t& out) {
        if (m_pos + 1 > m_size) return false;
        out = m_ptr[m_pos++];
        return true;
    }

    bool readBool(bool& out) {
        uint8_t v = 0;
        if (!readU8(v)) return false;
        out = (v != 0);
        return true;
    }

    template <typename T>
    bool readPod(T& out) {
        static_assert(std::is_trivially_copyable_v<T>);
        if (m_pos + sizeof(T) > m_size) return false;
        std::memcpy(&out, m_ptr + m_pos, sizeof(T));
        m_pos += sizeof(T);
        return true;
    }

    bool readStr(std::string& out) {
        uint32_t len = 0;
        if (!readPod(len) || len > kMaxStringBytes || m_pos + len > m_size) return false;
        out.assign(reinterpret_cast<const char*>(m_ptr + m_pos), len);
        m_pos += len;
        return true;
    }

    size_t remaining() const noexcept { return m_size - m_pos; }
    size_t pos() const noexcept { return m_pos; }

private:
    const uint8_t* m_ptr;
    size_t m_size;
    size_t m_pos = 0;
};

void writePlayerSnapshot(BinWriter& w, const PlayerPhysicsSnapshot& p) {
    w.writePod(p.posX);
    w.writePod(p.posY);
    w.writePod(p.velX);
    w.writePod(p.velY);
    w.writePod(p.platformerXVelocity);
    w.writePod(p.rotation);
    w.writePod(p.scale);
    w.writePod(p.speedMultiplier);
    w.writeU8(static_cast<uint8_t>(p.form));
    w.writeBool(p.isPlatformer);
    w.writeBool(p.gravityFlipped);
    w.writeBool(p.isMini);
    w.writeBool(p.isDual);
    w.writeBool(p.isDashing);
    w.writeBool(p.isUpsideDown);
    w.writeBool(p.isDead);
    w.writeBool(p.onGround);
}

bool readPlayerSnapshot(BinReader& r, PlayerPhysicsSnapshot& p) {
    uint8_t formByte = 0;
    if (!r.readPod(p.posX) || !r.readPod(p.posY) || !r.readPod(p.velX) || !r.readPod(p.velY) ||
        !r.readPod(p.platformerXVelocity) || !r.readPod(p.rotation) || !r.readPod(p.scale) ||
        !r.readPod(p.speedMultiplier) || !r.readU8(formByte) || !r.readBool(p.isPlatformer) ||
        !r.readBool(p.gravityFlipped) || !r.readBool(p.isMini) || !r.readBool(p.isDual) ||
        !r.readBool(p.isDashing) || !r.readBool(p.isUpsideDown) || !r.readBool(p.isDead) ||
        !r.readBool(p.onGround)) {
        return false;
    }
    p.form = (formByte <= static_cast<uint8_t>(PlayerForm::Swing))
        ? static_cast<PlayerForm>(formByte)
        : PlayerForm::Cube;
    return true;
}

void writeCamera(BinWriter& w, const CameraSnapshot& c) {
    w.writePod(c.x);
    w.writePod(c.y);
    w.writePod(c.zoom);
    w.writePod(c.offsetX);
    w.writePod(c.offsetY);
    w.writePod(c.rotation);
    w.writeBool(c.locked);
}

bool readCamera(BinReader& r, CameraSnapshot& c) {
    return r.readPod(c.x) && r.readPod(c.y) && r.readPod(c.zoom) &&
           r.readPod(c.offsetX) && r.readPod(c.offsetY) &&
           r.readPod(c.rotation) && r.readBool(c.locked);
}

void writeCheckpoint(BinWriter& w, const PlatformerCheckpointData& cp) {
    w.writePod(cp.checkpointId);
    w.writeStr(cp.name);
    w.writePod(cp.createdAtEpoch);
    w.writePod(cp.elapsedSeconds);
    w.writePod(cp.progressPercent);
    w.writePod(cp.attemptsAtCreation);
    writePlayerSnapshot(w, cp.player1);
    w.writeBool(cp.hasPlayer2);
    if (cp.hasPlayer2) writePlayerSnapshot(w, cp.player2);
    writeCamera(w, cp.camera);

    w.writePod(static_cast<uint32_t>(cp.itemCounters.size()));
    for (const auto& item : cp.itemCounters) {
        w.writePod(item.itemId);
        w.writePod(item.value);
    }
    w.writePod(static_cast<uint32_t>(cp.activeGroupStates.size()));
    for (int32_t grp : cp.activeGroupStates) {
        w.writePod(grp);
    }
}

bool readCheckpoint(BinReader& r, PlatformerCheckpointData& cp) {
    if (!r.readPod(cp.checkpointId) || !r.readStr(cp.name) || !r.readPod(cp.createdAtEpoch) ||
        !r.readPod(cp.elapsedSeconds) || !r.readPod(cp.progressPercent) || !r.readPod(cp.attemptsAtCreation) ||
        !readPlayerSnapshot(r, cp.player1) || !r.readBool(cp.hasPlayer2)) {
        return false;
    }
    if (cp.hasPlayer2 && !readPlayerSnapshot(r, cp.player2)) return false;
    if (!readCamera(r, cp.camera)) return false;

    uint32_t counterCount = 0;
    if (!r.readPod(counterCount) || counterCount > kMaxVecItems) return false;
    cp.itemCounters.resize(counterCount);
    for (uint32_t i = 0; i < counterCount; ++i) {
        if (!r.readPod(cp.itemCounters[i].itemId) || !r.readPod(cp.itemCounters[i].value)) return false;
    }

    uint32_t grpCount = 0;
    if (!r.readPod(grpCount) || grpCount > kMaxVecItems) return false;
    cp.activeGroupStates.resize(grpCount);
    for (uint32_t i = 0; i < grpCount; ++i) {
        if (!r.readPod(cp.activeGroupStates[i])) return false;
    }
    return true;
}

void writeSlot(BinWriter& w, const PlatformerSaveSlot& s) {
    w.writePod(s.slotId);
    w.writePod(s.slotIndex);
    w.writeStr(s.slotName);
    w.writePod(s.levelId);
    w.writeStr(s.levelName);
    w.writeStr(s.levelCreator);
    w.writeStr(s.levelDataHash);
    w.writeStr(s.gameVersion);
    w.writePod(s.saveFormatVersion);

    w.writePod(static_cast<uint32_t>(s.activeModsSignature.size()));
    for (const auto& m : s.activeModsSignature) w.writeStr(m);

    w.writePod(s.savedAtEpoch);
    w.writePod(s.elapsedSeconds);
    w.writePod(s.progressPercent);
    w.writePod(s.attempts);
    w.writeBool(s.isAutosave);
    w.writeBool(s.isBackup);

    writePlayerSnapshot(w, s.player1);
    w.writeBool(s.hasPlayer2);
    if (s.hasPlayer2) writePlayerSnapshot(w, s.player2);
    writeCamera(w, s.camera);

    w.writePod(static_cast<uint32_t>(s.itemCounters.size()));
    for (const auto& item : s.itemCounters) {
        w.writePod(item.itemId);
        w.writePod(item.value);
    }
    w.writePod(static_cast<uint32_t>(s.activeGroupStates.size()));
    for (int32_t grp : s.activeGroupStates) w.writePod(grp);

    w.writePod(static_cast<uint32_t>(s.checkpoints.size()));
    for (const auto& cp : s.checkpoints) writeCheckpoint(w, cp);

    w.writeBool(s.dynamicSpawnTriggersPartiallyRestored);
    w.writeBool(s.arbitraryShaderUniformsRestored);
}

bool readSlot(BinReader& r, PlatformerSaveSlot& s, uint16_t formatVersion) {
    if (!r.readPod(s.slotId) || !r.readPod(s.slotIndex) || !r.readStr(s.slotName) ||
        !r.readPod(s.levelId) || !r.readStr(s.levelName) || !r.readStr(s.levelCreator) ||
        !r.readStr(s.levelDataHash) || !r.readStr(s.gameVersion) || !r.readPod(s.saveFormatVersion)) {
        return false;
    }

    uint32_t modSigCount = 0;
    if (!r.readPod(modSigCount) || modSigCount > kMaxVecItems) return false;
    s.activeModsSignature.resize(modSigCount);
    for (uint32_t i = 0; i < modSigCount; ++i) {
        if (!r.readStr(s.activeModsSignature[i])) return false;
    }

    if (!r.readPod(s.savedAtEpoch) || !r.readPod(s.elapsedSeconds) || !r.readPod(s.progressPercent) ||
        !r.readPod(s.attempts) || !r.readBool(s.isAutosave) || !r.readBool(s.isBackup)) {
        return false;
    }
    if (!readPlayerSnapshot(r, s.player1) || !r.readBool(s.hasPlayer2)) return false;
    if (s.hasPlayer2 && !readPlayerSnapshot(r, s.player2)) return false;
    if (!readCamera(r, s.camera)) return false;

    uint32_t counterCount = 0;
    if (!r.readPod(counterCount) || counterCount > kMaxVecItems) return false;
    s.itemCounters.resize(counterCount);
    for (uint32_t i = 0; i < counterCount; ++i) {
        if (!r.readPod(s.itemCounters[i].itemId) || !r.readPod(s.itemCounters[i].value)) return false;
    }

    uint32_t grpCount = 0;
    if (!r.readPod(grpCount) || grpCount > kMaxVecItems) return false;
    s.activeGroupStates.resize(grpCount);
    for (uint32_t i = 0; i < grpCount; ++i) {
        if (!r.readPod(s.activeGroupStates[i])) return false;
    }

    uint32_t cpCount = 0;
    if (!r.readPod(cpCount) || cpCount > kMaxVecItems) return false;
    s.checkpoints.resize(cpCount);
    for (uint32_t i = 0; i < cpCount; ++i) {
        if (!readCheckpoint(r, s.checkpoints[i])) return false;
    }

    if (formatVersion >= 2) {
        if (!r.readBool(s.dynamicSpawnTriggersPartiallyRestored) ||
            !r.readBool(s.arbitraryShaderUniformsRestored)) {
            return false;
        }
    }
    return true;
}

void writeGameplayConfig(BinWriter& w, const GameplayConfig& g) {
    w.writeBool(g.enhancedPractice);
    w.writeBool(g.checkpointHistoryEnabled);
    w.writeBool(g.savePracticeState);
    w.writeBool(g.showAttemptCounter);
    w.writeBool(g.showRunStats);
    w.writeBool(g.autoSavePracticeCheckpoints);

    w.writePod(g.gameSpeed);
    w.writeBool(g.speedhackEnabled);
    w.writePod(g.cameraZoomOverride);
    w.writeBool(g.cameraCustomEnabled);
    w.writePod(g.cameraOffsetX);
    w.writePod(g.cameraOffsetY);
    w.writeBool(g.disableParticles);
    w.writeBool(g.disableShakeEffects);
    w.writeBool(g.hideAttemptText);
    w.writeBool(g.showFpsCounter);
    w.writeBool(g.showTpsCounter);

    w.writeBool(g.hideBackground);
    w.writeBool(g.hideGround);
    w.writeBool(g.customTrailColorEnabled);
    w.writePod(g.customPrimaryColorRgba);
    w.writePod(g.customSecondaryColorRgba);
    w.writePod(g.playerOpacity);
    w.writePod(g.portalOpacity);
    w.writeBool(g.lowDetailBoost);
    w.writeBool(g.performanceMode);

    w.writeU8(static_cast<uint8_t>(g.platformerAutosave));
    w.writeBool(g.platformerVerifyLevelHash);
    w.writePod(g.uiScale);
    w.writeBool(g.showDebugLog);
    w.writeBool(g.showNetworkStats);
    w.writeBool(g.showRamStats);
}

bool readGameplayConfig(BinReader& r, GameplayConfig& g) {
    uint8_t autosaveByte = 0;
    if (!r.readBool(g.enhancedPractice) || !r.readBool(g.checkpointHistoryEnabled) ||
        !r.readBool(g.savePracticeState) || !r.readBool(g.showAttemptCounter) ||
        !r.readBool(g.showRunStats) || !r.readBool(g.autoSavePracticeCheckpoints) ||
        !r.readPod(g.gameSpeed) || !r.readBool(g.speedhackEnabled) ||
        !r.readPod(g.cameraZoomOverride) || !r.readBool(g.cameraCustomEnabled) ||
        !r.readPod(g.cameraOffsetX) || !r.readPod(g.cameraOffsetY) ||
        !r.readBool(g.disableParticles) || !r.readBool(g.disableShakeEffects) ||
        !r.readBool(g.hideAttemptText) || !r.readBool(g.showFpsCounter) ||
        !r.readBool(g.showTpsCounter) || !r.readBool(g.hideBackground) ||
        !r.readBool(g.hideGround) || !r.readBool(g.customTrailColorEnabled) ||
        !r.readPod(g.customPrimaryColorRgba) || !r.readPod(g.customSecondaryColorRgba) ||
        !r.readPod(g.playerOpacity) || !r.readPod(g.portalOpacity) ||
        !r.readBool(g.lowDetailBoost) || !r.readBool(g.performanceMode) ||
        !r.readU8(autosaveByte) || !r.readBool(g.platformerVerifyLevelHash) ||
        !r.readPod(g.uiScale) || !r.readBool(g.showDebugLog) ||
        !r.readBool(g.showNetworkStats) || !r.readBool(g.showRamStats)) {
        return false;
    }
    g.platformerAutosave = (autosaveByte <= static_cast<uint8_t>(AutosaveInterval::ManualOnly))
        ? static_cast<AutosaveInterval>(autosaveByte)
        : AutosaveInterval::Sec30;
    return true;
}

void writeProfile(BinWriter& w, const GderProfile& p) {
    w.writeStr(p.profileId);
    w.writeStr(p.displayName);
    w.writePod(p.createdAtEpoch);
    w.writePod(p.lastUsedEpoch);
    writeGameplayConfig(w, p.gameplay);

    w.writePod(static_cast<uint32_t>(p.favoriteFeatures.size()));
    for (const auto& f : p.favoriteFeatures) w.writeStr(f);

    // Platformer levels
    w.writePod(static_cast<uint32_t>(p.platformerLevels.size()));
    for (const auto& lvl : p.platformerLevels) {
        w.writePod(lvl.levelId);
        w.writeStr(lvl.levelName);
        w.writeStr(lvl.levelCreator);
        w.writeStr(lvl.latestLevelHash);
        w.writePod(lvl.bestPercent);
        w.writePod(lvl.bestTimeSeconds);
        w.writeBool(lvl.completed);
        w.writePod(lvl.totalAttempts);
        w.writePod(lvl.totalResumes);
        w.writePod(lvl.lastPlayedEpoch);
        w.writePod(lvl.lastSlotId);

        w.writePod(static_cast<uint32_t>(lvl.slots.size()));
        for (const auto& s : lvl.slots) writeSlot(w, s);

        w.writePod(static_cast<uint32_t>(lvl.standaloneCheckpoints.size()));
        for (const auto& cp : lvl.standaloneCheckpoints) writeCheckpoint(w, cp);
    }

    // Platformer stats
    w.writePod(p.platformerStats.completedLevels);
    w.writePod(p.platformerStats.currentLevelId);
    w.writeStr(p.platformerStats.currentLevelName);
    w.writePod(p.platformerStats.bestRunPercent);
    w.writePod(p.platformerStats.totalPlaytimeSeconds);
    w.writePod(p.platformerStats.totalAttempts);
    w.writePod(p.platformerStats.totalCheckpoints);
    w.writePod(p.platformerStats.totalResumes);
    w.writePod(static_cast<uint32_t>(p.platformerStats.runHistory.size()));
    for (const auto& h : p.platformerStats.runHistory) w.writeStr(h);
    w.writeStr(p.platformerStats.lastSavedLocationLabel);
    w.writePod(static_cast<uint32_t>(p.platformerStats.resumeHistory.size()));
    for (const auto& h : p.platformerStats.resumeHistory) w.writeStr(h);

    // Classic levels
    w.writePod(static_cast<uint32_t>(p.classicLevels.size()));
    for (const auto& c : p.classicLevels) {
        w.writePod(c.levelId);
        w.writeStr(c.levelName);
        w.writePod(c.bestNormalPercent);
        w.writePod(c.bestPracticePercent);
        w.writePod(c.totalAttempts);
        w.writePod(c.totalPracticeSeconds);
        w.writePod(c.updatedAtEpoch);
        w.writePod(static_cast<uint32_t>(c.attemptHistoryPercents.size()));
        for (uint32_t pct : c.attemptHistoryPercents) w.writePod(pct);
        w.writePod(static_cast<uint32_t>(c.checkpoints.size()));
        for (const auto& cp : c.checkpoints) {
            w.writePod(cp.id);
            w.writeStr(cp.label);
            w.writePod(cp.percent);
            w.writePod(cp.posX);
            w.writePod(cp.posY);
            w.writePod(cp.velY);
            w.writeU8(static_cast<uint8_t>(cp.form));
            w.writeBool(cp.gravityFlipped);
            w.writeBool(cp.isMini);
            w.writeBool(cp.isDual);
            w.writePod(cp.speedMultiplier);
            w.writePod(cp.createdAtEpoch);
        }
    }

    // Editor projects
    w.writePod(static_cast<uint32_t>(p.editorProjects.size()));
    for (const auto& ed : p.editorProjects) {
        w.writePod(ed.projectId);
        w.writeStr(ed.projectName);
        w.writeBool(ed.isPlatformer);
        w.writePod(ed.lastEditedEpoch);
        w.writePod(ed.objectCount);
        w.writePod(ed.gridSize);
        w.writePod(ed.activeLayer);
        w.writePod(static_cast<uint32_t>(ed.favoriteObjectIds.size()));
        for (int32_t oid : ed.favoriteObjectIds) w.writePod(oid);
    }

    // LAN saved config (strictly non-secret: no passwords/tokens)
    w.writeStr(p.lanConfig.nickname);
    w.writeStr(p.lanConfig.lastIp);
    w.writePod(p.lanConfig.lastCollabPort);
    w.writePod(p.lanConfig.lastMultiplayerPort);
    w.writeStr(p.lanConfig.lastRoomCode);
    w.writeBool(p.lanConfig.autoReconnect);
    w.writePod(p.lanConfig.tickRateHz);
    w.writePod(static_cast<uint32_t>(p.lanConfig.recentRooms.size()));
    for (const auto& room : p.lanConfig.recentRooms) w.writeStr(room);
}

bool readProfile(BinReader& r, GderProfile& p, uint16_t formatVersion) {
    if (!r.readStr(p.profileId) || !r.readStr(p.displayName) ||
        !r.readPod(p.createdAtEpoch) || !r.readPod(p.lastUsedEpoch) ||
        !readGameplayConfig(r, p.gameplay)) {
        return false;
    }

    uint32_t favCount = 0;
    if (!r.readPod(favCount) || favCount > kMaxVecItems) return false;
    p.favoriteFeatures.resize(favCount);
    for (uint32_t i = 0; i < favCount; ++i) {
        if (!r.readStr(p.favoriteFeatures[i])) return false;
    }

    uint32_t platCount = 0;
    if (!r.readPod(platCount) || platCount > kMaxVecItems) return false;
    p.platformerLevels.resize(platCount);
    for (uint32_t i = 0; i < platCount; ++i) {
        auto& lvl = p.platformerLevels[i];
        if (!r.readPod(lvl.levelId) || !r.readStr(lvl.levelName) || !r.readStr(lvl.levelCreator) ||
            !r.readStr(lvl.latestLevelHash) || !r.readPod(lvl.bestPercent) ||
            !r.readPod(lvl.bestTimeSeconds) || !r.readBool(lvl.completed) ||
            !r.readPod(lvl.totalAttempts) || !r.readPod(lvl.totalResumes) ||
            !r.readPod(lvl.lastPlayedEpoch) || !r.readPod(lvl.lastSlotId)) {
            return false;
        }
        uint32_t slotCount = 0;
        if (!r.readPod(slotCount) || slotCount > kMaxVecItems) return false;
        lvl.slots.resize(slotCount);
        for (uint32_t s = 0; s < slotCount; ++s) {
            if (!readSlot(r, lvl.slots[s], formatVersion)) return false;
        }
        uint32_t cpCount = 0;
        if (!r.readPod(cpCount) || cpCount > kMaxVecItems) return false;
        lvl.standaloneCheckpoints.resize(cpCount);
        for (uint32_t c = 0; c < cpCount; ++c) {
            if (!readCheckpoint(r, lvl.standaloneCheckpoints[c])) return false;
        }
    }

    if (!r.readPod(p.platformerStats.completedLevels) || !r.readPod(p.platformerStats.currentLevelId) ||
        !r.readStr(p.platformerStats.currentLevelName) || !r.readPod(p.platformerStats.bestRunPercent) ||
        !r.readPod(p.platformerStats.totalPlaytimeSeconds) || !r.readPod(p.platformerStats.totalAttempts) ||
        !r.readPod(p.platformerStats.totalCheckpoints) || !r.readPod(p.platformerStats.totalResumes)) {
        return false;
    }
    uint32_t runHistCount = 0;
    if (!r.readPod(runHistCount) || runHistCount > kMaxVecItems) return false;
    p.platformerStats.runHistory.resize(runHistCount);
    for (uint32_t i = 0; i < runHistCount; ++i) {
        if (!r.readStr(p.platformerStats.runHistory[i])) return false;
    }
    if (!r.readStr(p.platformerStats.lastSavedLocationLabel)) return false;
    uint32_t resHistCount = 0;
    if (!r.readPod(resHistCount) || resHistCount > kMaxVecItems) return false;
    p.platformerStats.resumeHistory.resize(resHistCount);
    for (uint32_t i = 0; i < resHistCount; ++i) {
        if (!r.readStr(p.platformerStats.resumeHistory[i])) return false;
    }

    uint32_t classicCount = 0;
    if (!r.readPod(classicCount) || classicCount > kMaxVecItems) return false;
    p.classicLevels.resize(classicCount);
    for (uint32_t i = 0; i < classicCount; ++i) {
        auto& c = p.classicLevels[i];
        if (!r.readPod(c.levelId) || !r.readStr(c.levelName) ||
            !r.readPod(c.bestNormalPercent) || !r.readPod(c.bestPracticePercent) ||
            !r.readPod(c.totalAttempts) || !r.readPod(c.totalPracticeSeconds) ||
            !r.readPod(c.updatedAtEpoch)) {
            return false;
        }
        uint32_t histCount = 0;
        if (!r.readPod(histCount) || histCount > kMaxVecItems) return false;
        c.attemptHistoryPercents.resize(histCount);
        for (uint32_t h = 0; h < histCount; ++h) {
            if (!r.readPod(c.attemptHistoryPercents[h])) return false;
        }
        uint32_t cpCount = 0;
        if (!r.readPod(cpCount) || cpCount > kMaxVecItems) return false;
        c.checkpoints.resize(cpCount);
        for (uint32_t cpIdx = 0; cpIdx < cpCount; ++cpIdx) {
            auto& cp = c.checkpoints[cpIdx];
            uint8_t formByte = 0;
            if (!r.readPod(cp.id) || !r.readStr(cp.label) || !r.readPod(cp.percent) ||
                !r.readPod(cp.posX) || !r.readPod(cp.posY) || !r.readPod(cp.velY) ||
                !r.readU8(formByte) || !r.readBool(cp.gravityFlipped) || !r.readBool(cp.isMini) ||
                !r.readBool(cp.isDual) || !r.readPod(cp.speedMultiplier) || !r.readPod(cp.createdAtEpoch)) {
                return false;
            }
            cp.form = (formByte <= static_cast<uint8_t>(PlayerForm::Swing))
                ? static_cast<PlayerForm>(formByte)
                : PlayerForm::Cube;
        }
    }

    uint32_t edCount = 0;
    if (!r.readPod(edCount) || edCount > kMaxVecItems) return false;
    p.editorProjects.resize(edCount);
    for (uint32_t i = 0; i < edCount; ++i) {
        auto& ed = p.editorProjects[i];
        if (!r.readPod(ed.projectId) || !r.readStr(ed.projectName) || !r.readBool(ed.isPlatformer) ||
            !r.readPod(ed.lastEditedEpoch) || !r.readPod(ed.objectCount) ||
            !r.readPod(ed.gridSize) || !r.readPod(ed.activeLayer)) {
            return false;
        }
        uint32_t favObjCount = 0;
        if (!r.readPod(favObjCount) || favObjCount > kMaxVecItems) return false;
        ed.favoriteObjectIds.resize(favObjCount);
        for (uint32_t f = 0; f < favObjCount; ++f) {
            if (!r.readPod(ed.favoriteObjectIds[f])) return false;
        }
    }

    if (!r.readStr(p.lanConfig.nickname) || !r.readStr(p.lanConfig.lastIp) ||
        !r.readPod(p.lanConfig.lastCollabPort) || !r.readPod(p.lanConfig.lastMultiplayerPort) ||
        !r.readStr(p.lanConfig.lastRoomCode) || !r.readBool(p.lanConfig.autoReconnect) ||
        !r.readPod(p.lanConfig.tickRateHz)) {
        return false;
    }
    uint32_t roomCount = 0;
    if (!r.readPod(roomCount) || roomCount > kMaxVecItems) return false;
    p.lanConfig.recentRooms.resize(roomCount);
    for (uint32_t i = 0; i < roomCount; ++i) {
        if (!r.readStr(p.lanConfig.recentRooms[i])) return false;
    }
    return true;
}

struct SectionRecord {
    uint32_t id = 0;
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t crc32 = 0;
};

} // namespace

SerializationResult LocalSaveCodec::serialize(const LocalSaveFile& file) {
    SerializationResult res;

    BinWriter metaWriter;
    metaWriter.writeStr(file.activeProfileId);
    metaWriter.writeStr(file.gdVersion);
    metaWriter.writeStr(file.modVersion);

    BinWriter profWriter;
    profWriter.writePod(static_cast<uint32_t>(file.profiles.size()));
    for (const auto& p : file.profiles) {
        writeProfile(profWriter, p);
    }

    constexpr uint32_t kHeaderSize = 24;
    constexpr uint32_t kSectionCount = 2;
    constexpr uint32_t kDirSize = kSectionCount * 16;
    const uint32_t metaOffset = kHeaderSize + kDirSize;
    const uint32_t profOffset = metaOffset + static_cast<uint32_t>(metaWriter.buf.size());

    SectionRecord sections[2]{
        {kSectionMeta, metaOffset, static_cast<uint32_t>(metaWriter.buf.size()),
         utils::crc32(metaWriter.buf.data(), metaWriter.buf.size())},
        {kSectionProf, profOffset, static_cast<uint32_t>(profWriter.buf.size()),
         utils::crc32(profWriter.buf.data(), profWriter.buf.size())}
    };

    BinWriter payload;
    for (const auto& s : sections) {
        payload.writePod(s.id);
        payload.writePod(s.offset);
        payload.writePod(s.size);
        payload.writePod(s.crc32);
    }
    payload.writeBytes(metaWriter.buf);
    payload.writeBytes(profWriter.buf);

    const uint32_t payloadCrc = utils::crc32(payload.buf.data(), payload.buf.size());

    BinWriter out;
    out.writePod(kSaveMagic);
    out.writePod(kCurrentSaveFormatVersion);
    out.writePod(uint16_t{0}); // flags
    out.writePod(file.savedAtEpoch > 0 ? file.savedAtEpoch : utils::currentEpochSeconds());
    out.writePod(kSectionCount);
    out.writePod(payloadCrc);
    out.writeBytes(payload.buf);

    res.ok = true;
    res.bytes = std::move(out.buf);
    return res;
}

ValidationReport LocalSaveCodec::validateBytes(const std::vector<uint8_t>& bytes) {
    ValidationReport report;
    report.fileSizeBytes = bytes.size();
    if (bytes.size() < 24) {
        report.errors.push_back("File smaller than 24-byte GDER header");
        return report;
    }

    BinReader hdr(bytes.data(), bytes.size());
    uint32_t magic = 0;
    uint16_t version = 0;
    uint16_t flags = 0;
    int64_t savedAt = 0;
    uint32_t sectionCount = 0;
    uint32_t expectedCrc = 0;
    (void)flags;
    (void)savedAt;

    if (!hdr.readPod(magic) || !hdr.readPod(version) || !hdr.readPod(flags) ||
        !hdr.readPod(savedAt) || !hdr.readPod(sectionCount) || !hdr.readPod(expectedCrc)) {
        report.errors.push_back("Corrupted header structure");
        return report;
    }

    if (magic != kSaveMagic) {
        report.errors.push_back("Invalid magic header (expected GDER)");
        return report;
    }

    report.detectedVersion = version;
    report.expectedCrc32 = expectedCrc;
    if (version == 0 || version > kCurrentSaveFormatVersion) {
        report.errors.push_back("Unsupported local.save format version");
        return report;
    }

    const uint32_t actualCrc = utils::crc32(bytes.data() + 24, bytes.size() - 24);
    report.actualCrc32 = actualCrc;
    if (actualCrc != expectedCrc) {
        report.errors.push_back("Whole-payload CRC32 mismatch: expected " +
            utils::toHex32(expectedCrc) + ", got " + utils::toHex32(actualCrc));
        return report;
    }

    if (sectionCount > 16 || bytes.size() < 24 + static_cast<size_t>(sectionCount) * 16) {
        report.errors.push_back("Invalid section directory count");
        return report;
    }

    for (uint32_t i = 0; i < sectionCount; ++i) {
        SectionRecord sec;
        if (!hdr.readPod(sec.id) || !hdr.readPod(sec.offset) ||
            !hdr.readPod(sec.size) || !hdr.readPod(sec.crc32)) {
            report.errors.push_back("Truncated section directory entry");
            return report;
        }
        if (static_cast<size_t>(sec.offset) + sec.size > bytes.size()) {
            report.errors.push_back("Section extends past end of file");
            return report;
        }
        const uint32_t secCrc = utils::crc32(bytes.data() + sec.offset, sec.size);
        if (secCrc != sec.crc32) {
            report.errors.push_back("Section CRC32 mismatch");
            return report;
        }
    }

    if (version < kCurrentSaveFormatVersion) {
        report.warnings.push_back("Legacy local.save format will be migrated safely on load");
    }

    report.valid = true;
    return report;
}

DeserializationResult LocalSaveCodec::deserialize(const std::vector<uint8_t>& bytes) {
    DeserializationResult res;
    auto val = validateBytes(bytes);
    if (!val.valid) {
        res.error = val.errors.empty() ? "Validation failed" : val.errors.front();
        return res;
    }

    BinReader hdr(bytes.data(), bytes.size());
    uint32_t magic = 0;
    uint16_t version = 0;
    uint16_t flags = 0;
    int64_t savedAt = 0;
    uint32_t sectionCount = 0;
    uint32_t expectedCrc = 0;
    (void)flags;

    hdr.readPod(magic);
    hdr.readPod(version);
    hdr.readPod(flags);
    hdr.readPod(savedAt);
    hdr.readPod(sectionCount);
    hdr.readPod(expectedCrc);

    res.sourceVersion = version;
    res.data.magic = magic;
    res.data.formatVersion = version;
    res.data.savedAtEpoch = savedAt;
    res.data.payloadCrc32 = expectedCrc;

    std::vector<SectionRecord> sections(sectionCount);
    for (uint32_t i = 0; i < sectionCount; ++i) {
        hdr.readPod(sections[i].id);
        hdr.readPod(sections[i].offset);
        hdr.readPod(sections[i].size);
        hdr.readPod(sections[i].crc32);
    }

    bool gotMeta = false;
    bool gotProf = false;

    for (const auto& sec : sections) {
        BinReader sr(bytes.data() + sec.offset, sec.size);
        if (sec.id == kSectionMeta) {
            if (!sr.readStr(res.data.activeProfileId) ||
                !sr.readStr(res.data.gdVersion) ||
                !sr.readStr(res.data.modVersion)) {
                res.error = "Corrupted META section";
                return res;
            }
            gotMeta = true;
        } else if (sec.id == kSectionProf) {
            uint32_t profCount = 0;
            if (!sr.readPod(profCount) || profCount > 256) {
                res.error = "Invalid profile count in PROF section";
                return res;
            }
            res.data.profiles.resize(profCount);
            for (uint32_t i = 0; i < profCount; ++i) {
                if (!readProfile(sr, res.data.profiles[i], version)) {
                    res.error = "Corrupted profile entry in PROF section";
                    return res;
                }
            }
            gotProf = true;
        }
    }

    if (!gotMeta || !gotProf) {
        res.error = "Missing required META or PROF section";
        return res;
    }

    if (version < kCurrentSaveFormatVersion) {
        std::string migErr;
        if (!SaveMigration::migrateToLatest(res.data, version, migErr)) {
            res.error = "Migration failed: " + migErr;
            return res;
        }
        res.migrated = true;
    }

    res.ok = true;
    return res;
}

} // namespace gder::save
