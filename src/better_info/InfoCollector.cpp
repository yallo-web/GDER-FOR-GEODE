#include "gder/BetterInfo.hpp"
#include "gder/Utils.hpp"

#include <algorithm>
#include <cstdio>

namespace gder::better_info {

ExtendedLevelInfo InfoCollector::enrichWithLocalData(
    ExtendedLevelInfo baseInfo,
    const GderProfile& profile
) {
    if (baseInfo.isPlatformer) {
        for (const auto& lvl : profile.platformerLevels) {
            if (lvl.levelId != baseInfo.levelId) continue;
            baseInfo.localBestNormalPercent = std::max(baseInfo.localBestNormalPercent, lvl.bestPercent);
            baseInfo.localAttempts = std::max(baseInfo.localAttempts, lvl.totalAttempts);
            baseInfo.platformerBestTimeSec = lvl.bestTimeSeconds;
            baseInfo.platformerSavedSlots = static_cast<uint32_t>(lvl.slots.size());
            for (const auto& s : lvl.slots) {
                char row[128]{};
                std::snprintf(row, sizeof(row), "%s | %.1f%% | %s | %s",
                    s.slotName.c_str(),
                    s.progressPercent,
                    utils::formatDuration(s.elapsedSeconds).c_str(),
                    utils::formatTimestamp(s.savedAtEpoch).c_str());
                baseInfo.platformerRunHistory.push_back(row);
            }
            break;
        }
    } else {
        for (const auto& c : profile.classicLevels) {
            if (c.levelId != baseInfo.levelId) continue;
            baseInfo.localBestNormalPercent = std::max(baseInfo.localBestNormalPercent, c.bestNormalPercent);
            baseInfo.localBestPracticePercent = std::max(baseInfo.localBestPracticePercent, c.bestPracticePercent);
            baseInfo.localAttempts = std::max(baseInfo.localAttempts, c.totalAttempts);
            break;
        }
    }
    return baseInfo;
}

ExtendedUserProfileInfo InfoCollector::enrichUserWithLocalStats(
    ExtendedUserProfileInfo baseUser,
    const GderProfile& profile
) {
    baseUser.localCreatedLevelsCount = static_cast<uint32_t>(profile.editorProjects.size());
    baseUser.localPlatformerClears = profile.platformerStats.completedLevels;
    return baseUser;
}

} // namespace gder::better_info
