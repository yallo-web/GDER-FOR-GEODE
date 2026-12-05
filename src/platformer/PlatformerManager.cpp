#include "gder/Platformer.hpp"
#include "gder/Save.hpp"
#include "gder/Utils.hpp"

#include <algorithm>
#include <cctype>

namespace gder::platformer {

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

std::vector<const PlatformerLevelRecord*> PlatformerManager::queryLevels(
    const GderProfile& profile,
    const LevelFilterOptions& filter
) {
    std::vector<const PlatformerLevelRecord*> out;
    for (const auto& lvl : profile.platformerLevels) {
        if (filter.onlyWithSaves && lvl.slots.empty()) continue;
        if (filter.onlyCompleted && !lvl.completed) continue;
        if (!filter.searchQuery.empty()) {
            const std::string idStr = std::to_string(lvl.levelId);
            if (!icontains(lvl.levelName, filter.searchQuery) &&
                !icontains(lvl.levelCreator, filter.searchQuery) &&
                !icontains(idStr, filter.searchQuery)) {
                continue;
            }
        }
        out.push_back(&lvl);
    }

    std::sort(out.begin(), out.end(), [&filter](const PlatformerLevelRecord* a, const PlatformerLevelRecord* b) {
        switch (filter.sortBy) {
            case LevelFilterOptions::SortBy::Name:
                return a->levelName < b->levelName;
            case LevelFilterOptions::SortBy::BestPercent:
                return a->bestPercent > b->bestPercent;
            case LevelFilterOptions::SortBy::SlotCount:
                return a->slots.size() > b->slots.size();
            case LevelFilterOptions::SortBy::Recent:
            default:
                return a->lastPlayedEpoch > b->lastPlayedEpoch;
        }
    });
    return out;
}

bool PlatformerManager::deleteAllLevelSaves(GderProfile& profile, int64_t levelId) {
    auto it = std::remove_if(profile.platformerLevels.begin(), profile.platformerLevels.end(),
        [levelId](const PlatformerLevelRecord& lvl) { return lvl.levelId == levelId; });
    if (it != profile.platformerLevels.end()) {
        profile.platformerLevels.erase(it, profile.platformerLevels.end());
        return true;
    }
    return false;
}

bool PlatformerManager::exportLevelSaves(
    const GderProfile& profile,
    int64_t levelId,
    const std::filesystem::path& outFile,
    std::string& outError
) {
    for (const auto& lvl : profile.platformerLevels) {
        if (lvl.levelId != levelId) continue;
        LocalSaveFile bundle = save::SaveManager::createDefaultSave();
        bundle.profiles[0].profileId = profile.profileId;
        bundle.profiles[0].displayName = profile.displayName;
        bundle.profiles[0].platformerLevels.push_back(lvl);
        auto ser = save::LocalSaveCodec::serialize(bundle);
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
    outError = "No platformer saves found for level ID " + std::to_string(levelId);
    return false;
}

bool PlatformerManager::importLevelSaves(
    GderProfile& profile,
    const std::filesystem::path& inFile,
    std::string& outError
) {
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(inFile, bytes, outError)) {
        return false;
    }
    auto res = save::LocalSaveCodec::deserialize(bytes);
    if (!res.ok || res.data.profiles.empty()) {
        outError = res.error.empty() ? "Invalid level export bundle" : res.error;
        return false;
    }
    for (const auto& importedLvl : res.data.profiles[0].platformerLevels) {
        bool merged = false;
        for (auto& existing : profile.platformerLevels) {
            if (existing.levelId == importedLvl.levelId) {
                for (const auto& slot : importedLvl.slots) {
                    PlatformerSaveService::saveToSlot(profile, slot, slot.slotIndex, false);
                }
                for (const auto& cp : importedLvl.standaloneCheckpoints) {
                    PlatformerCheckpointService::addCheckpoint(profile, importedLvl.levelId, importedLvl.levelName, cp);
                }
                merged = true;
                break;
            }
        }
        if (!merged) {
            profile.platformerLevels.push_back(importedLvl);
        }
    }
    return true;
}

} // namespace gder::platformer
