#include "gder/Platformer.hpp"
#include "gder/Utils.hpp"

#include <algorithm>

namespace gder::platformer {

PlatformerCheckpointData& PlatformerCheckpointService::addCheckpoint(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName,
    const PlatformerCheckpointData& cp
) {
    PlatformerLevelRecord* target = nullptr;
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) {
            target = &lvl;
            break;
        }
    }
    if (!target) {
        PlatformerLevelRecord rec;
        rec.levelId = levelId;
        rec.levelName = std::string(levelName);
        rec.lastPlayedEpoch = utils::currentEpochSeconds();
        profile.platformerLevels.push_back(std::move(rec));
        target = &profile.platformerLevels.back();
    }

    uint64_t maxId = 0;
    for (const auto& existing : target->standaloneCheckpoints) {
        maxId = std::max(maxId, existing.checkpointId);
    }

    PlatformerCheckpointData copy = cp;
    copy.checkpointId = maxId + 1;
    if (copy.createdAtEpoch <= 0) {
        copy.createdAtEpoch = utils::currentEpochSeconds();
    }
    if (copy.name.empty()) {
        copy.name = "Checkpoint " + std::to_string(target->standaloneCheckpoints.size() + 1);
    }

    // Unlimited checkpoints: no artificial cap at 5
    target->standaloneCheckpoints.push_back(std::move(copy));
    profile.platformerStats.totalCheckpoints += 1;
    return target->standaloneCheckpoints.back();
}

bool PlatformerCheckpointService::renameCheckpoint(
    GderProfile& profile,
    int64_t levelId,
    uint64_t checkpointId,
    std::string_view newName
) {
    if (newName.empty()) return false;
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        for (auto& cp : lvl.standaloneCheckpoints) {
            if (cp.checkpointId == checkpointId) {
                cp.name = std::string(newName);
                return true;
            }
        }
    }
    return false;
}

bool PlatformerCheckpointService::deleteCheckpoint(
    GderProfile& profile,
    int64_t levelId,
    uint64_t checkpointId
) {
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        auto& vec = lvl.standaloneCheckpoints;
        auto it = std::remove_if(vec.begin(), vec.end(), [checkpointId](const PlatformerCheckpointData& c) {
            return c.checkpointId == checkpointId;
        });
        if (it != vec.end()) {
            vec.erase(it, vec.end());
            return true;
        }
    }
    return false;
}

std::vector<PlatformerCheckpointData> PlatformerCheckpointService::listCheckpoints(
    const GderProfile& profile,
    int64_t levelId
) {
    for (const auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) return lvl.standaloneCheckpoints;
    }
    return {};
}

std::optional<PlatformerCheckpointData> PlatformerCheckpointService::getCheckpointByIndex(
    const GderProfile& profile,
    int64_t levelId,
    size_t index
) {
    for (const auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId && index < lvl.standaloneCheckpoints.size()) {
            return lvl.standaloneCheckpoints[index];
        }
    }
    return std::nullopt;
}

std::optional<PlatformerCheckpointData> PlatformerCheckpointService::quickSwitch(
    const GderProfile& profile,
    int64_t levelId,
    uint64_t currentCheckpointId,
    int delta
) {
    for (const auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId || lvl.standaloneCheckpoints.empty()) continue;
        const auto& cps = lvl.standaloneCheckpoints;
        int idx = 0;
        for (size_t i = 0; i < cps.size(); ++i) {
            if (cps[i].checkpointId == currentCheckpointId) {
                idx = static_cast<int>(i);
                break;
            }
        }
        const int count = static_cast<int>(cps.size());
        int nextIdx = (idx + delta) % count;
        if (nextIdx < 0) nextIdx += count;
        return cps[static_cast<size_t>(nextIdx)];
    }
    return std::nullopt;
}

} // namespace gder::platformer
