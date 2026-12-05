#pragma once

#include "gder/Types.hpp"
#include <string>
#include <vector>

namespace gder::better_info {

struct ExtendedLevelInfo {
    int64_t levelId = 0;
    std::string name;
    std::string creatorName;
    std::string difficultyLabel;
    int32_t stars = 0;
    int32_t likes = 0;
    int32_t downloads = 0;
    std::string lengthLabel;
    bool isPlatformer = false;
    int32_t objectCount = 0;
    int32_t levelVersion = 1;

    // Local / verified player stats (never fabricated)
    float localBestNormalPercent = 0.0f;
    float localBestPracticePercent = 0.0f;
    uint32_t localAttempts = 0;
    double platformerBestTimeSec = 0.0;
    uint32_t platformerSavedSlots = 0;
    std::vector<std::string> platformerRunHistory;
    bool serverCommentsAvailable = false;
    std::vector<std::string> cachedComments;
};

struct ExtendedUserProfileInfo {
    int32_t accountId = 0;
    int32_t userId = 0;
    std::string username;
    int32_t stars = 0;
    int32_t moons = 0;
    int32_t secretCoins = 0;
    int32_t userCoins = 0;
    int32_t demons = 0;
    int32_t creatorPoints = 0;
    uint32_t localCreatedLevelsCount = 0;
    uint32_t localPlatformerClears = 0;
};

class InfoCollector {
public:
    static ExtendedLevelInfo enrichWithLocalData(
        ExtendedLevelInfo baseInfo,
        const GderProfile& profile
    );
    static ExtendedUserProfileInfo enrichUserWithLocalStats(
        ExtendedUserProfileInfo baseUser,
        const GderProfile& profile
    );
};

} // namespace gder::better_info
