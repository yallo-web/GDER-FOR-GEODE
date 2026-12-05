#include "gder/Profiles.hpp"
#include "gder/Save.hpp"
#include "gder/Utils.hpp"

#include <algorithm>

namespace gder::profiles {

GderProfile& ProfileManager::getActiveProfile(LocalSaveFile& saveFile) {
    if (saveFile.profiles.empty()) {
        GderProfile def;
        def.profileId = "default";
        def.displayName = "Default Profile";
        def.createdAtEpoch = utils::currentEpochSeconds();
        def.lastUsedEpoch = def.createdAtEpoch;
        saveFile.profiles.push_back(std::move(def));
        saveFile.activeProfileId = "default";
        return saveFile.profiles.front();
    }

    for (auto& p : saveFile.profiles) {
        if (p.profileId == saveFile.activeProfileId) {
            return p;
        }
    }
    saveFile.activeProfileId = saveFile.profiles.front().profileId;
    return saveFile.profiles.front();
}

const GderProfile& ProfileManager::getActiveProfile(const LocalSaveFile& saveFile) {
    for (const auto& p : saveFile.profiles) {
        if (p.profileId == saveFile.activeProfileId) {
            return p;
        }
    }
    return saveFile.profiles.front();
}

bool ProfileManager::createProfile(
    LocalSaveFile& saveFile,
    std::string_view displayName,
    std::string& outNewProfileId,
    std::string& outError
) {
    if (displayName.empty()) {
        outError = "Profile name cannot be empty";
        return false;
    }

    std::string baseId;
    for (char c : displayName) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) baseId.push_back(c);
        else if (c >= 'A' && c <= 'Z') baseId.push_back(static_cast<char>(c - 'A' + 'a'));
        else if (c == ' ' || c == '-' || c == '_') baseId.push_back('_');
    }
    if (baseId.empty()) baseId = "profile";

    std::string candidate = baseId;
    int suffix = 2;
    auto exists = [&](std::string_view id) {
        return std::any_of(saveFile.profiles.begin(), saveFile.profiles.end(),
            [id](const GderProfile& p) { return p.profileId == id; });
    };
    while (exists(candidate)) {
        candidate = baseId + "_" + std::to_string(suffix++);
    }

    GderProfile p;
    p.profileId = candidate;
    p.displayName = std::string(displayName);
    p.createdAtEpoch = utils::currentEpochSeconds();
    p.lastUsedEpoch = p.createdAtEpoch;
    saveFile.profiles.push_back(std::move(p));
    outNewProfileId = candidate;
    return true;
}

bool ProfileManager::switchProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string& outError) {
    for (auto& p : saveFile.profiles) {
        if (p.profileId == profileId) {
            saveFile.activeProfileId = p.profileId;
            p.lastUsedEpoch = utils::currentEpochSeconds();
            return true;
        }
    }
    outError = "Profile not found: " + std::string(profileId);
    return false;
}

bool ProfileManager::renameProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string_view newName) {
    if (newName.empty()) return false;
    for (auto& p : saveFile.profiles) {
        if (p.profileId == profileId) {
            p.displayName = std::string(newName);
            return true;
        }
    }
    return false;
}

bool ProfileManager::deleteProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string& outError) {
    if (saveFile.profiles.size() <= 1) {
        outError = "Cannot delete the last remaining profile";
        return false;
    }
    auto it = std::remove_if(saveFile.profiles.begin(), saveFile.profiles.end(),
        [profileId](const GderProfile& p) { return p.profileId == profileId; });
    if (it == saveFile.profiles.end()) {
        outError = "Profile not found";
        return false;
    }
    saveFile.profiles.erase(it, saveFile.profiles.end());
    if (saveFile.activeProfileId == profileId) {
        saveFile.activeProfileId = saveFile.profiles.front().profileId;
    }
    return true;
}

bool ProfileManager::exportProfile(
    const LocalSaveFile& saveFile,
    std::string_view profileId,
    const std::filesystem::path& outFile,
    std::string& outError
) {
    for (const auto& p : saveFile.profiles) {
        if (p.profileId != profileId) continue;
        LocalSaveFile single;
        single.activeProfileId = p.profileId;
        single.profiles.push_back(p);
        auto ser = save::LocalSaveCodec::serialize(single);
        if (!ser.ok) {
            outError = ser.error;
            return false;
        }
        auto wr = utils::writeFileAtomic(outFile, ser.bytes);
        if (!wr.ok) {
            outError = wr.error;
            return false;
        }
        return true;
    }
    outError = "Profile not found for export";
    return false;
}

bool ProfileManager::importProfile(
    LocalSaveFile& saveFile,
    const std::filesystem::path& inFile,
    std::string& outImportedId,
    std::string& outError
) {
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(inFile, bytes, outError)) {
        return false;
    }
    auto res = save::LocalSaveCodec::deserialize(bytes);
    if (!res.ok || res.data.profiles.empty()) {
        outError = res.error.empty() ? "Invalid profile archive" : res.error;
        return false;
    }

    GderProfile imported = res.data.profiles.front();
    std::string baseId = imported.profileId.empty() ? "imported" : imported.profileId;
    std::string candidate = baseId;
    int suffix = 2;
    auto exists = [&](std::string_view id) {
        return std::any_of(saveFile.profiles.begin(), saveFile.profiles.end(),
            [id](const GderProfile& p) { return p.profileId == id; });
    };
    while (exists(candidate)) {
        candidate = baseId + "_imp" + std::to_string(suffix++);
    }
    imported.profileId = candidate;
    outImportedId = candidate;
    saveFile.profiles.push_back(std::move(imported));
    return true;
}

void ProfileManager::toggleFavoriteFeature(GderProfile& profile, std::string_view featureId) {
    auto it = std::find(profile.favoriteFeatures.begin(), profile.favoriteFeatures.end(), featureId);
    if (it != profile.favoriteFeatures.end()) {
        profile.favoriteFeatures.erase(it);
    } else {
        profile.favoriteFeatures.push_back(std::string(featureId));
    }
}

bool ProfileManager::isFavoriteFeature(const GderProfile& profile, std::string_view featureId) {
    return std::find(profile.favoriteFeatures.begin(), profile.favoriteFeatures.end(), featureId) !=
           profile.favoriteFeatures.end();
}

} // namespace gder::profiles
