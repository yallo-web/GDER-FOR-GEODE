#pragma once

#include "gder/Types.hpp"
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gder::profiles {

class ProfileManager {
public:
    static GderProfile& getActiveProfile(LocalSaveFile& saveFile);
    static const GderProfile& getActiveProfile(const LocalSaveFile& saveFile);

    static bool createProfile(
        LocalSaveFile& saveFile,
        std::string_view displayName,
        std::string& outNewProfileId,
        std::string& outError
    );

    static bool switchProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string& outError);
    static bool renameProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string_view newName);
    static bool deleteProfile(LocalSaveFile& saveFile, std::string_view profileId, std::string& outError);

    static bool exportProfile(
        const LocalSaveFile& saveFile,
        std::string_view profileId,
        const std::filesystem::path& outFile,
        std::string& outError
    );
    static bool importProfile(
        LocalSaveFile& saveFile,
        const std::filesystem::path& inFile,
        std::string& outImportedId,
        std::string& outError
    );

    static void toggleFavoriteFeature(GderProfile& profile, std::string_view featureId);
    static bool isFavoriteFeature(const GderProfile& profile, std::string_view featureId);
};

} // namespace gder::profiles
