#include "gder/Platformer.hpp"
#include "gder/Utils.hpp"

#include <algorithm>

namespace gder::platformer {

namespace {
PlatformerLevelRecord& findOrCreateLevelRecord(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName,
    std::string_view levelCreator,
    std::string_view levelHash
) {
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) {
            if (!levelName.empty()) lvl.levelName = std::string(levelName);
            if (!levelCreator.empty()) lvl.levelCreator = std::string(levelCreator);
            if (!levelHash.empty()) lvl.latestLevelHash = std::string(levelHash);
            return lvl;
        }
    }
    PlatformerLevelRecord rec;
    rec.levelId = levelId;
    rec.levelName = std::string(levelName);
    rec.levelCreator = std::string(levelCreator);
    rec.latestLevelHash = std::string(levelHash);
    rec.lastPlayedEpoch = utils::currentEpochSeconds();
    profile.platformerLevels.push_back(std::move(rec));
    return profile.platformerLevels.back();
}

uint64_t nextSlotId(const PlatformerLevelRecord& lvl) {
    uint64_t maxId = 0;
    for (const auto& s : lvl.slots) {
        maxId = std::max(maxId, s.slotId);
    }
    return maxId + 1;
}
} // namespace

CompatibilityCheckResult PlatformerSaveService::checkCompatibility(
    const PlatformerSaveSlot& slot,
    int64_t currentLevelId,
    std::string_view currentLevelHash,
    std::string_view currentGameVersion,
    const std::vector<std::string>& currentModsSignature
) {
    CompatibilityCheckResult res;
    res.status = SaveCompatibilityStatus::Compatible;
    res.safeToLoad = true;

    if (slot.saveFormatVersion == 0 || slot.saveFormatVersion > kCurrentSaveFormatVersion) {
        res.status = SaveCompatibilityStatus::SaveFormatIncompatible;
        res.safeToLoad = false;
        res.summary = "Incompatible GDER save format version (" + std::to_string(slot.saveFormatVersion) + ")";
        return res;
    }

    if (slot.levelId != currentLevelId) {
        res.status = SaveCompatibilityStatus::LevelVersionMismatch;
        res.safeToLoad = false;
        res.summary = "Save belongs to level ID " + std::to_string(slot.levelId) +
            ", cannot load into level ID " + std::to_string(currentLevelId);
        return res;
    }

    if (!slot.levelDataHash.empty() && !currentLevelHash.empty() && slot.levelDataHash != currentLevelHash) {
        res.status = SaveCompatibilityStatus::LevelVersionMismatch;
        res.safeToLoad = false;
        res.summary = "Level geometry/triggers changed since save was created (hash mismatch).";
        res.warnings.push_back("Saved hash: " + slot.levelDataHash);
        res.warnings.push_back("Current hash: " + std::string(currentLevelHash));
        return res;
    }

    if (!slot.gameVersion.empty() && !currentGameVersion.empty() && slot.gameVersion != currentGameVersion) {
        res.status = SaveCompatibilityStatus::GameVersionMismatch;
        res.safeToLoad = false;
        res.summary = "Saved under Geometry Dash " + slot.gameVersion +
            ", running " + std::string(currentGameVersion);
        return res;
    }

    if (slot.activeModsSignature != currentModsSignature) {
        res.status = SaveCompatibilityStatus::MinorWarning;
        res.warnings.push_back("Loaded mods differ from when this save was created.");
    }

    if (slot.dynamicSpawnTriggersPartiallyRestored) {
        res.honestLimitations.push_back(
            "Mid-flight spawn trigger timers and dynamic move-target tweens not exposed by PlayLayer reset to last checkpoint/item boundary."
        );
    }
    if (!slot.arbitraryShaderUniformsRestored) {
        res.honestLimitations.push_back(
            "Custom post-process shader uniform state is re-evaluated by GD triggers from spawn/checkpoint rather than raw GPU state."
        );
    }

    res.summary = res.warnings.empty()
        ? "Save is fully compatible with this level."
        : "Save compatible with warnings.";
    return res;
}

PlatformerSaveSlot& PlatformerSaveService::saveToSlot(
    GderProfile& profile,
    const PlatformerSaveSlot& snapshot,
    uint32_t targetSlotIndex,
    bool allowOverwrite
) {
    auto& lvl = findOrCreateLevelRecord(
        profile,
        snapshot.levelId,
        snapshot.levelName,
        snapshot.levelCreator,
        snapshot.levelDataHash
    );

    lvl.lastPlayedEpoch = utils::currentEpochSeconds();
    lvl.bestPercent = std::max(lvl.bestPercent, snapshot.progressPercent);
    if (snapshot.progressPercent >= 100.0f) {
        lvl.completed = true;
        if (lvl.bestTimeSeconds <= 0.0 || snapshot.elapsedSeconds < lvl.bestTimeSeconds) {
            lvl.bestTimeSeconds = snapshot.elapsedSeconds;
        }
    }

    if (allowOverwrite) {
        for (auto& existing : lvl.slots) {
            if (existing.slotIndex == targetSlotIndex && !existing.isBackup) {
                const uint64_t preservedId = existing.slotId;
                const std::string preservedName = existing.slotName;
                existing = snapshot;
                existing.slotId = preservedId;
                existing.slotIndex = targetSlotIndex;
                if (existing.slotName.empty()) {
                    existing.slotName = preservedName.empty()
                        ? ("Save Slot " + std::to_string(targetSlotIndex))
                        : preservedName;
                }
                existing.savedAtEpoch = utils::currentEpochSeconds();
                lvl.lastSlotId = existing.slotId;
                return existing;
            }
        }
    }

    PlatformerSaveSlot created = snapshot;
    created.slotId = nextSlotId(lvl);
    created.slotIndex = targetSlotIndex > 0 ? targetSlotIndex : static_cast<uint32_t>(lvl.slots.size() + 1);
    if (created.slotName.empty()) {
        created.slotName = "Save Slot " + std::to_string(created.slotIndex);
    }
    created.savedAtEpoch = utils::currentEpochSeconds();
    lvl.slots.push_back(std::move(created));
    lvl.lastSlotId = lvl.slots.back().slotId;
    return lvl.slots.back();
}

std::optional<PlatformerSaveSlot> PlatformerSaveService::getSlot(
    const GderProfile& profile,
    int64_t levelId,
    uint64_t slotId
) {
    for (const auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        for (const auto& slot : lvl.slots) {
            if (slot.slotId == slotId) return slot;
        }
    }
    return std::nullopt;
}

bool PlatformerSaveService::renameSlot(GderProfile& profile, int64_t levelId, uint64_t slotId, std::string_view newName) {
    if (newName.empty()) return false;
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        for (auto& slot : lvl.slots) {
            if (slot.slotId == slotId) {
                slot.slotName = std::string(newName);
                return true;
            }
        }
    }
    return false;
}

bool PlatformerSaveService::deleteSlot(GderProfile& profile, int64_t levelId, uint64_t slotId) {
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        auto it = std::remove_if(lvl.slots.begin(), lvl.slots.end(), [slotId](const PlatformerSaveSlot& s) {
            return s.slotId == slotId;
        });
        if (it != lvl.slots.end()) {
            lvl.slots.erase(it, lvl.slots.end());
            return true;
        }
    }
    return false;
}

std::optional<PlatformerSaveSlot> PlatformerSaveService::createSlotBackup(
    GderProfile& profile,
    int64_t levelId,
    uint64_t slotId
) {
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        for (const auto& slot : lvl.slots) {
            if (slot.slotId == slotId) {
                PlatformerSaveSlot copy = slot;
                copy.slotId = nextSlotId(lvl);
                copy.isBackup = true;
                copy.slotName = slot.slotName + " [Backup]";
                copy.savedAtEpoch = utils::currentEpochSeconds();
                lvl.slots.push_back(copy);
                return copy;
            }
        }
    }
    return std::nullopt;
}

bool PlatformerSaveService::restoreSlotBackup(
    GderProfile& profile,
    int64_t levelId,
    uint64_t backupSlotId,
    uint32_t targetSlotIndex
) {
    auto found = getSlot(profile, levelId, backupSlotId);
    if (!found.has_value()) return false;
    PlatformerSaveSlot restored = *found;
    restored.isBackup = false;
    restored.slotName = found->slotName;
    const auto pos = restored.slotName.find(" [Backup]");
    if (pos != std::string::npos) {
        restored.slotName.erase(pos);
    }
    saveToSlot(profile, restored, targetSlotIndex, true);
    return true;
}

} // namespace gder::platformer
