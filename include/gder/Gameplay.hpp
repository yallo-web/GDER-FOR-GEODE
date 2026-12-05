#pragma once

#include "gder/Types.hpp"
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gder::gameplay {

enum class FeatureCategory {
    PracticeTools = 0,
    GameCustomization = 1,
    VisualTools = 2,
    PlatformerTools = 3,
    Performance = 4
};

struct FeatureDescriptor {
    std::string id;
    std::string name;
    std::string description;
    FeatureCategory category;
    bool isToggle = true;
};

class GameplayToolsRegistry {
public:
    static const std::vector<FeatureDescriptor>& allFeatures();
    static std::vector<FeatureDescriptor> searchFeatures(std::string_view query);
    static void resetDefaults(GameplayConfig& cfg);
    static bool getToggleValue(const GameplayConfig& cfg, std::string_view featureId);
    static bool setToggleValue(GameplayConfig& cfg, std::string_view featureId, bool enabled);
};

class PerLevelGameplayOverrides {
public:
    void setOverride(int64_t levelId, const GameplayConfig& cfg);
    bool hasOverride(int64_t levelId) const;
    GameplayConfig resolveForLevel(int64_t levelId, const GameplayConfig& profileDefault) const;
    void clearOverride(int64_t levelId);

private:
    std::unordered_map<int64_t, GameplayConfig> m_overrides;
};

} // namespace gder::gameplay
