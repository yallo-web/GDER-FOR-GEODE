#include "gder/Classic.hpp"
#include "gder/Utils.hpp"

#include <algorithm>

namespace gder::classic {

ClassicLevelSave& ClassicSaveService::getOrCreateLevel(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName
) {
    for (auto& c : profile.classicLevels) {
        if (c.levelId == levelId) {
            if (!levelName.empty()) c.levelName = std::string(levelName);
            return c;
        }
    }
    ClassicLevelSave created;
    created.levelId = levelId;
    created.levelName = std::string(levelName);
    created.updatedAtEpoch = utils::currentEpochSeconds();
    profile.classicLevels.push_back(std::move(created));
    return profile.classicLevels.back();
}

ClassicCheckpointData& ClassicSaveService::addPracticeCheckpoint(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName,
    const ClassicCheckpointData& cp
) {
    auto& lvl = getOrCreateLevel(profile, levelId, levelName);
    uint64_t maxId = 0;
    for (const auto& existing : lvl.checkpoints) {
        maxId = std::max(maxId, existing.id);
    }
    ClassicCheckpointData copy = cp;
    copy.id = maxId + 1;
    if (copy.createdAtEpoch <= 0) copy.createdAtEpoch = utils::currentEpochSeconds();
    if (copy.label.empty()) {
        copy.label = "Practice CP " + std::to_string(lvl.checkpoints.size() + 1);
    }
    lvl.checkpoints.push_back(std::move(copy));
    lvl.updatedAtEpoch = utils::currentEpochSeconds();
    return lvl.checkpoints.back();
}

bool ClassicSaveService::deleteCheckpoint(GderProfile& profile, int64_t levelId, uint64_t checkpointId) {
    for (auto& lvl : profile.classicLevels) {
        if (lvl.levelId != levelId) continue;
        auto it = std::remove_if(lvl.checkpoints.begin(), lvl.checkpoints.end(),
            [checkpointId](const ClassicCheckpointData& cp) { return cp.id == checkpointId; });
        if (it != lvl.checkpoints.end()) {
            lvl.checkpoints.erase(it, lvl.checkpoints.end());
            return true;
        }
    }
    return false;
}

std::optional<ClassicCheckpointData> ClassicSaveService::getLatestCheckpoint(const GderProfile& profile, int64_t levelId) {
    for (const auto& lvl : profile.classicLevels) {
        if (lvl.levelId == levelId && !lvl.checkpoints.empty()) {
            return lvl.checkpoints.back();
        }
    }
    return std::nullopt;
}

void ClassicSaveService::recordAttempt(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName,
    float percent,
    bool isPractice,
    double durationSeconds
) {
    auto& lvl = getOrCreateLevel(profile, levelId, levelName);
    lvl.totalAttempts += 1;
    lvl.updatedAtEpoch = utils::currentEpochSeconds();
    if (isPractice) {
        lvl.bestPracticePercent = std::max(lvl.bestPracticePercent, percent);
        lvl.totalPracticeSeconds += durationSeconds;
    } else {
        lvl.bestNormalPercent = std::max(lvl.bestNormalPercent, percent);
    }
    lvl.attemptHistoryPercents.push_back(static_cast<uint32_t>(std::clamp(percent, 0.0f, 100.0f)));
    if (lvl.attemptHistoryPercents.size() > 100) {
        lvl.attemptHistoryPercents.erase(lvl.attemptHistoryPercents.begin());
    }
}

} // namespace gder::classic
