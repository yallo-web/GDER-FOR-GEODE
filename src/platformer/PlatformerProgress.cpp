#include "gder/Platformer.hpp"
#include "gder/Utils.hpp"

#include <algorithm>
#include <cstdio>

namespace gder::platformer {

void PlatformerProgressTracker::recordAttempt(GderProfile& profile, int64_t levelId, std::string_view levelName) {
    profile.platformerStats.currentLevelId = levelId;
    profile.platformerStats.currentLevelName = std::string(levelName);
    profile.platformerStats.totalAttempts += 1;

    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) {
            lvl.totalAttempts += 1;
            lvl.lastPlayedEpoch = utils::currentEpochSeconds();
            return;
        }
    }

    PlatformerLevelRecord rec;
    rec.levelId = levelId;
    rec.levelName = std::string(levelName);
    rec.totalAttempts = 1;
    rec.lastPlayedEpoch = utils::currentEpochSeconds();
    profile.platformerLevels.push_back(std::move(rec));
}

void PlatformerProgressTracker::recordRunProgress(
    GderProfile& profile,
    int64_t levelId,
    std::string_view levelName,
    float percent,
    double elapsedSeconds,
    bool completed
) {
    profile.platformerStats.currentLevelId = levelId;
    profile.platformerStats.currentLevelName = std::string(levelName);
    profile.platformerStats.bestRunPercent = std::max(profile.platformerStats.bestRunPercent, percent);
    profile.platformerStats.totalPlaytimeSeconds += elapsedSeconds;

    bool wasCompletedBefore = false;
    PlatformerLevelRecord* target = nullptr;
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) {
            target = &lvl;
            wasCompletedBefore = lvl.completed;
            break;
        }
    }
    if (!target) {
        PlatformerLevelRecord rec;
        rec.levelId = levelId;
        rec.levelName = std::string(levelName);
        profile.platformerLevels.push_back(std::move(rec));
        target = &profile.platformerLevels.back();
    }

    target->bestPercent = std::max(target->bestPercent, percent);
    target->lastPlayedEpoch = utils::currentEpochSeconds();
    if (completed) {
        target->completed = true;
        if (target->bestTimeSeconds <= 0.0 || elapsedSeconds < target->bestTimeSeconds) {
            target->bestTimeSeconds = elapsedSeconds;
        }
        if (!wasCompletedBefore) {
            profile.platformerStats.completedLevels += 1;
        }
    }

    char entry[160]{};
    std::snprintf(entry, sizeof(entry), "%s | %.1f%% | %s%s",
        std::string(levelName).c_str(),
        percent,
        utils::formatDuration(elapsedSeconds).c_str(),
        completed ? " [CLEAR]" : "");
    profile.platformerStats.runHistory.insert(profile.platformerStats.runHistory.begin(), entry);
    if (profile.platformerStats.runHistory.size() > 50) {
        profile.platformerStats.runHistory.resize(50);
    }
}

void PlatformerProgressTracker::recordResume(
    GderProfile& profile,
    int64_t levelId,
    std::string_view slotName,
    float percent
) {
    profile.platformerStats.totalResumes += 1;
    for (auto& lvl : profile.platformerLevels) {
        if (lvl.levelId == levelId) {
            lvl.totalResumes += 1;
            break;
        }
    }
    char entry[160]{};
    std::snprintf(entry, sizeof(entry), "Resumed #%lld '%s' (%.1f%%)",
        static_cast<long long>(levelId),
        std::string(slotName).c_str(),
        percent);
    profile.platformerStats.resumeHistory.insert(profile.platformerStats.resumeHistory.begin(), entry);
    if (profile.platformerStats.resumeHistory.size() > 50) {
        profile.platformerStats.resumeHistory.resize(50);
    }
}

void PlatformerProgressTracker::recordCheckpointCreated(GderProfile& profile, std::string_view locationLabel) {
    profile.platformerStats.lastSavedLocationLabel = std::string(locationLabel);
}

} // namespace gder::platformer
