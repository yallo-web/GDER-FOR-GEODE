#include "gder/Save.hpp"

namespace gder::save {

bool SaveMigration::canMigrate(uint16_t fromVersion) noexcept {
    return fromVersion >= 1 && fromVersion <= kCurrentSaveFormatVersion;
}

bool SaveMigration::migrateToLatest(LocalSaveFile& saveFile, uint16_t fromVersion, std::string& outError) {
    if (!canMigrate(fromVersion)) {
        outError = "Cannot migrate from save format version " + std::to_string(fromVersion);
        return false;
    }

    if (fromVersion == 1) {
        // v1 -> v2: ensure honest platformer compatibility flags and default profile invariants
        for (auto& profile : saveFile.profiles) {
            if (profile.profileId.empty()) profile.profileId = "default";
            if (profile.displayName.empty()) profile.displayName = "Default";
            for (auto& lvl : profile.platformerLevels) {
                for (auto& slot : lvl.slots) {
                    slot.saveFormatVersion = kCurrentSaveFormatVersion;
                    slot.dynamicSpawnTriggersPartiallyRestored = true;
                    slot.arbitraryShaderUniformsRestored = false;
                }
            }
        }
        saveFile.formatVersion = kCurrentSaveFormatVersion;
    }

    return true;
}

} // namespace gder::save
