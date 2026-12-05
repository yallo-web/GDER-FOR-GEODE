#pragma once

#include "gder/Types.hpp"
#include <optional>
#include <string_view>
#include <vector>

namespace gder::classic {

// Strictly separated from Platformer Mode saves.
class ClassicSaveService {
public:
    static ClassicLevelSave& getOrCreateLevel(GderProfile& profile, int64_t levelId, std::string_view levelName);
    static ClassicCheckpointData& addPracticeCheckpoint(
        GderProfile& profile,
        int64_t levelId,
        std::string_view levelName,
        const ClassicCheckpointData& cp
    );
    static bool deleteCheckpoint(GderProfile& profile, int64_t levelId, uint64_t checkpointId);
    static std::optional<ClassicCheckpointData> getLatestCheckpoint(const GderProfile& profile, int64_t levelId);
    static void recordAttempt(
        GderProfile& profile,
        int64_t levelId,
        std::string_view levelName,
        float percent,
        bool isPractice,
        double durationSeconds
    );
};

} // namespace gder::classic
