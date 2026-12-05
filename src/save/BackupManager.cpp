#include "gder/Save.hpp"
#include "gder/Utils.hpp"

#include <algorithm>
#include <cstdio>

namespace gder::save {

BackupManager::BackupManager(std::filesystem::path backupDir)
    : m_backupDir(std::move(backupDir)) {}

bool BackupManager::createBackup(
    const std::filesystem::path& sourceSavePath,
    std::string_view tag,
    BackupEntry& outEntry,
    std::string& outError
) {
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(sourceSavePath, bytes, outError)) {
        return false;
    }

    auto validation = LocalSaveCodec::validateBytes(bytes);
    if (!validation.valid) {
        outError = "Refusing to back up invalid save file: " +
            (validation.errors.empty() ? "CRC mismatch" : validation.errors.front());
        return false;
    }

    const int64_t now = utils::currentEpochSeconds();
    std::string safeTag;
    safeTag.reserve(tag.size());
    for (char c : tag) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_') {
            safeTag.push_back(c);
        } else {
            safeTag.push_back('_');
        }
    }
    if (safeTag.empty()) safeTag = "manual";

    char fname[128]{};
    std::snprintf(fname, sizeof(fname), "local_%lld_%s.save.bak",
        static_cast<long long>(now), safeTag.c_str());

    const auto dst = m_backupDir / fname;
    auto wr = utils::writeFileAtomic(dst, bytes);
    if (!wr.ok) {
        outError = wr.error;
        return false;
    }

    outEntry.filename = fname;
    outEntry.path = dst;
    outEntry.createdAtEpoch = now;
    outEntry.sizeBytes = bytes.size();
    outEntry.crcValid = true;
    return true;
}

std::vector<BackupEntry> BackupManager::listBackups() const {
    std::vector<BackupEntry> entries;
    std::error_code ec;
    if (!std::filesystem::exists(m_backupDir, ec)) return entries;

    for (const auto& entry : std::filesystem::directory_iterator(m_backupDir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const auto name = entry.path().filename().string();
        if (name.find(".save.bak") == std::string::npos) continue;

        BackupEntry be;
        be.filename = name;
        be.path = entry.path();
        be.sizeBytes = entry.file_size(ec);
        auto rep = SaveValidator::validateFile(entry.path());
        be.crcValid = rep.valid;
        auto ftime = entry.last_write_time(ec);
        (void)ftime;
        // Parse epoch from filename local_<epoch>_<tag>.save.bak when available
        if (name.rfind("local_", 0) == 0) {
            try {
                be.createdAtEpoch = std::stoll(name.substr(6));
            } catch (...) {
                be.createdAtEpoch = 0;
            }
        }
        entries.push_back(std::move(be));
    }

    std::sort(entries.begin(), entries.end(), [](const BackupEntry& a, const BackupEntry& b) {
        return a.createdAtEpoch > b.createdAtEpoch;
    });
    return entries;
}

bool BackupManager::restoreBackup(
    const std::filesystem::path& backupPath,
    const std::filesystem::path& targetSavePath,
    std::string& outError
) {
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(backupPath, bytes, outError)) {
        return false;
    }

    auto rep = LocalSaveCodec::validateBytes(bytes);
    if (!rep.valid) {
        outError = "Backup integrity check failed: " +
            (rep.errors.empty() ? "unknown error" : rep.errors.front());
        return false;
    }

    // Preserve current live save as pre-restore safety backup if valid
    std::error_code ec;
    if (std::filesystem::exists(targetSavePath, ec)) {
        BackupEntry ignored;
        std::string ignoredErr;
        createBackup(targetSavePath, "pre_restore", ignored, ignoredErr);
    }

    auto wr = utils::writeFileAtomic(targetSavePath, bytes);
    if (!wr.ok) {
        outError = wr.error;
        return false;
    }
    return true;
}

void BackupManager::pruneOldBackups(size_t maxKeep) {
    auto backups = listBackups();
    if (backups.size() <= maxKeep) return;
    std::error_code ec;
    for (size_t i = maxKeep; i < backups.size(); ++i) {
        std::filesystem::remove(backups[i].path, ec);
    }
}

} // namespace gder::save
