#include "gder/Gameplay.hpp"

#include <algorithm>
#include <cctype>

namespace gder::gameplay {

namespace {
bool icontains(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) return true;
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        }
    );
    return it != haystack.end();
}
} // namespace

const std::vector<FeatureDescriptor>& GameplayToolsRegistry::allFeatures() {
    static const std::vector<FeatureDescriptor> kFeatures = {
        {"practice.enhanced", "Enhanced Practice", "Extended practice checkpoint controls & history", FeatureCategory::PracticeTools, true},
        {"practice.history", "Checkpoint History", "Keep list of practice checkpoints with restore", FeatureCategory::PracticeTools, true},
        {"practice.save_state", "Save Practice State", "Persist practice checkpoints into local.save", FeatureCategory::PracticeTools, true},
        {"practice.attempts", "Attempt Counter", "Show live session & total attempt counter", FeatureCategory::PracticeTools, true},
        {"practice.run_stats", "Run Statistics", "Show run duration, best %, and checkpoint count", FeatureCategory::PracticeTools, true},
        {"practice.autosave_cp", "Auto-Save Checkpoints", "Store practice checkpoints automatically", FeatureCategory::PracticeTools, true},

        {"gameplay.speedhack", "Game Speed Multiplier", "Scale game simulation speed cleanly", FeatureCategory::GameCustomization, true},
        {"gameplay.camera_custom", "Camera Override", "Custom camera zoom and offset controls", FeatureCategory::GameCustomization, true},
        {"gameplay.no_particles", "Disable Particles", "Hide non-essential particle emitters", FeatureCategory::GameCustomization, true},
        {"gameplay.no_shake", "Disable Shake", "Suppress screen shake triggers", FeatureCategory::GameCustomization, true},
        {"gameplay.hide_attempt", "Hide Attempt Text", "Hide default in-level Attempt label", FeatureCategory::GameCustomization, true},
        {"gameplay.fps_counter", "FPS Counter", "Display live frame rate HUD on Android", FeatureCategory::GameCustomization, true},
        {"gameplay.tps_counter", "TPS Counter", "Display physics step rate HUD", FeatureCategory::GameCustomization, true},

        {"visual.hide_bg", "Hide Background", "Hide level background layer for clarity", FeatureCategory::VisualTools, true},
        {"visual.hide_ground", "Hide Ground", "Hide floor sprite rendering", FeatureCategory::VisualTools, true},
        {"visual.custom_colors", "Personal Player Colors", "Override local player primary/secondary RGBA", FeatureCategory::VisualTools, true},
        {"visual.low_detail", "Low Detail Boost", "Force reduced visual load for mobile performance", FeatureCategory::VisualTools, true},

        {"platformer.continue", "Continue Platformer", "Resume any saved Platformer run safely", FeatureCategory::PlatformerTools, false},
        {"platformer.save_slot", "Platformer Save Slot", "Save full Platformer state to independent slot", FeatureCategory::PlatformerTools, false},
        {"platformer.verify_hash", "Verify Level Hash", "Block incompatible saves when level changes", FeatureCategory::PlatformerTools, true},

        {"perf.mode", "Performance Mode", "Reduce non-essential visual & polling overhead", FeatureCategory::Performance, true},
        {"perf.net_stats", "Network Statistics", "Show LAN ping, TX/RX bytes overlay", FeatureCategory::Performance, true},
        {"perf.ram_stats", "RAM Statistics", "Show Android process RSS memory HUD", FeatureCategory::Performance, true},
        {"perf.debug_log", "Debug Log Overlay", "Show internal diagnostic log viewer", FeatureCategory::Performance, true}
    };
    return kFeatures;
}

std::vector<FeatureDescriptor> GameplayToolsRegistry::searchFeatures(std::string_view query) {
    std::vector<FeatureDescriptor> out;
    for (const auto& f : allFeatures()) {
        if (icontains(f.name, query) || icontains(f.description, query) || icontains(f.id, query)) {
            out.push_back(f);
        }
    }
    return out;
}

void GameplayToolsRegistry::resetDefaults(GameplayConfig& cfg) {
    cfg = GameplayConfig{};
}

bool GameplayToolsRegistry::getToggleValue(const GameplayConfig& cfg, std::string_view featureId) {
    if (featureId == "practice.enhanced") return cfg.enhancedPractice;
    if (featureId == "practice.history") return cfg.checkpointHistoryEnabled;
    if (featureId == "practice.save_state") return cfg.savePracticeState;
    if (featureId == "practice.attempts") return cfg.showAttemptCounter;
    if (featureId == "practice.run_stats") return cfg.showRunStats;
    if (featureId == "practice.autosave_cp") return cfg.autoSavePracticeCheckpoints;
    if (featureId == "gameplay.speedhack") return cfg.speedhackEnabled;
    if (featureId == "gameplay.camera_custom") return cfg.cameraCustomEnabled;
    if (featureId == "gameplay.no_particles") return cfg.disableParticles;
    if (featureId == "gameplay.no_shake") return cfg.disableShakeEffects;
    if (featureId == "gameplay.hide_attempt") return cfg.hideAttemptText;
    if (featureId == "gameplay.fps_counter") return cfg.showFpsCounter;
    if (featureId == "gameplay.tps_counter") return cfg.showTpsCounter;
    if (featureId == "visual.hide_bg") return cfg.hideBackground;
    if (featureId == "visual.hide_ground") return cfg.hideGround;
    if (featureId == "visual.custom_colors") return cfg.customTrailColorEnabled;
    if (featureId == "visual.low_detail") return cfg.lowDetailBoost;
    if (featureId == "platformer.verify_hash") return cfg.platformerVerifyLevelHash;
    if (featureId == "perf.mode") return cfg.performanceMode;
    if (featureId == "perf.net_stats") return cfg.showNetworkStats;
    if (featureId == "perf.ram_stats") return cfg.showRamStats;
    if (featureId == "perf.debug_log") return cfg.showDebugLog;
    return false;
}

bool GameplayToolsRegistry::setToggleValue(GameplayConfig& cfg, std::string_view featureId, bool enabled) {
    if (featureId == "practice.enhanced") { cfg.enhancedPractice = enabled; return true; }
    if (featureId == "practice.history") { cfg.checkpointHistoryEnabled = enabled; return true; }
    if (featureId == "practice.save_state") { cfg.savePracticeState = enabled; return true; }
    if (featureId == "practice.attempts") { cfg.showAttemptCounter = enabled; return true; }
    if (featureId == "practice.run_stats") { cfg.showRunStats = enabled; return true; }
    if (featureId == "practice.autosave_cp") { cfg.autoSavePracticeCheckpoints = enabled; return true; }
    if (featureId == "gameplay.speedhack") { cfg.speedhackEnabled = enabled; return true; }
    if (featureId == "gameplay.camera_custom") { cfg.cameraCustomEnabled = enabled; return true; }
    if (featureId == "gameplay.no_particles") { cfg.disableParticles = enabled; return true; }
    if (featureId == "gameplay.no_shake") { cfg.disableShakeEffects = enabled; return true; }
    if (featureId == "gameplay.hide_attempt") { cfg.hideAttemptText = enabled; return true; }
    if (featureId == "gameplay.fps_counter") { cfg.showFpsCounter = enabled; return true; }
    if (featureId == "gameplay.tps_counter") { cfg.showTpsCounter = enabled; return true; }
    if (featureId == "visual.hide_bg") { cfg.hideBackground = enabled; return true; }
    if (featureId == "visual.hide_ground") { cfg.hideGround = enabled; return true; }
    if (featureId == "visual.custom_colors") { cfg.customTrailColorEnabled = enabled; return true; }
    if (featureId == "visual.low_detail") { cfg.lowDetailBoost = enabled; return true; }
    if (featureId == "platformer.verify_hash") { cfg.platformerVerifyLevelHash = enabled; return true; }
    if (featureId == "perf.mode") { cfg.performanceMode = enabled; return true; }
    if (featureId == "perf.net_stats") { cfg.showNetworkStats = enabled; return true; }
    if (featureId == "perf.ram_stats") { cfg.showRamStats = enabled; return true; }
    if (featureId == "perf.debug_log") { cfg.showDebugLog = enabled; return true; }
    return false;
}

void PerLevelGameplayOverrides::setOverride(int64_t levelId, const GameplayConfig& cfg) {
    m_overrides[levelId] = cfg;
}

bool PerLevelGameplayOverrides::hasOverride(int64_t levelId) const {
    return m_overrides.find(levelId) != m_overrides.end();
}

GameplayConfig PerLevelGameplayOverrides::resolveForLevel(int64_t levelId, const GameplayConfig& profileDefault) const {
    auto it = m_overrides.find(levelId);
    return (it != m_overrides.end()) ? it->second : profileDefault;
}

void PerLevelGameplayOverrides::clearOverride(int64_t levelId) {
    m_overrides.erase(levelId);
}

} // namespace gder::gameplay
