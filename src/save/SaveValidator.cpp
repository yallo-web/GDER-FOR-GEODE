#include "gder/Save.hpp"
#include "gder/Utils.hpp"

namespace gder::save {

ValidationReport SaveValidator::validateFile(const std::filesystem::path& path) {
    ValidationReport report;
    std::vector<uint8_t> bytes;
    std::string readErr;
    if (!utils::readFileBytes(path, bytes, readErr)) {
        report.errors.push_back(readErr);
        return report;
    }
    return LocalSaveCodec::validateBytes(bytes);
}

bool SaveValidator::verifyProfileIntegrity(const GderProfile& profile, std::vector<std::string>& outWarnings) {
    bool ok = true;
    if (profile.profileId.empty()) {
        outWarnings.push_back("Profile has empty profileId");
        ok = false;
    }
    for (const auto& lvl : profile.platformerLevels) {
        for (const auto& slot : lvl.slots) {
            if (slot.levelId != lvl.levelId) {
                outWarnings.push_back("Slot '" + slot.slotName + "' levelId mismatch");
                ok = false;
            }
            if (slot.progressPercent < 0.0f || slot.progressPercent > 100.0f) {
                outWarnings.push_back("Slot '" + slot.slotName + "' progress out of [0,100] range");
                ok = false;
            }
        }
    }
    return ok;
}

} // namespace gder::save
