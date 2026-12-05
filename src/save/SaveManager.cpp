#include "gder/Save.hpp"
#include "gder/Utils.hpp"

namespace gder::save {

SaveManager::SaveManager(std::filesystem::path baseDir)
    : m_baseDir(std::move(baseDir)),
      m_savePath(m_baseDir / "local.save"),
      m_backupDir(m_baseDir / "backups"),
      m_backupManager(m_backupDir) {}

LocalSaveFile SaveManager::createDefaultSave() {
    LocalSaveFile file;
    file.magic = kSaveMagic;
    file.formatVersion = kCurrentSaveFormatVersion;
    file.savedAtEpoch = utils::currentEpochSeconds();
    file.activeProfileId = "default";
    file.gdVersion = std::string(kTargetGdVersion);
    file.modVersion = std::string(kModVersion);

    GderProfile def;
    def.profileId = "default";
    def.displayName = "Default Profile";
    def.createdAtEpoch = file.savedAtEpoch;
    def.lastUsedEpoch = file.savedAtEpoch;
    def.favoriteFeatures = {"platformer.continue", "platformer.save_slot", "gameplay.speedhack"};
    file.profiles.push_back(std::move(def));
    return file;
}

bool SaveManager::loadOrInitialize(LocalSaveFile& outData, std::string& outNotice) {
    std::error_code ec;
    std::filesystem::create_directories(m_baseDir, ec);
    std::filesystem::create_directories(m_backupDir, ec);

    if (!std::filesystem::exists(m_savePath, ec)) {
        outData = createDefaultSave();
        std::string err;
        if (!saveAll(outData, err)) {
            outNotice = "Initialized in-memory default save (write warning: " + err + ")";
            return false;
        }
        outNotice = "Created fresh local.save";
        return true;
    }

    std::vector<uint8_t> bytes;
    std::string readErr;
    if (utils::readFileBytes(m_savePath, bytes, readErr)) {
        auto res = LocalSaveCodec::deserialize(bytes);
        if (res.ok) {
            outData = std::move(res.data);
            outNotice = res.migrated
                ? ("Loaded and migrated local.save from v" + std::to_string(res.sourceVersion))
                : "Loaded local.save cleanly";
            if (res.migrated) {
                std::string dummy;
                saveAll(outData, dummy);
            }
            return true;
        }
        outNotice = "Primary local.save corrupted (" + res.error + "), attempting automatic backup recovery";
    } else {
        outNotice = "Failed to read primary local.save (" + readErr + "), attempting backup recovery";
    }

    // Attempt recovery from newest valid backup without deleting corrupted file
    for (const auto& bak : m_backupManager.listBackups()) {
        if (!bak.crcValid) continue;
        std::vector<uint8_t> bakBytes;
        std::string bakErr;
        if (!utils::readFileBytes(bak.path, bakBytes, bakErr)) continue;
        auto res = LocalSaveCodec::deserialize(bakBytes);
        if (res.ok) {
            outData = std::move(res.data);
            outNotice += " -> Restored from backup " + bak.filename;
            return true;
        }
    }

    outData = createDefaultSave();
    outNotice += " -> No valid backup found; started safe session without deleting damaged local.save";
    return false;
}

bool SaveManager::saveAll(LocalSaveFile& data, std::string& outError) {
    data.savedAtEpoch = utils::currentEpochSeconds();
    auto ser = LocalSaveCodec::serialize(data);
    if (!ser.ok) {
        outError = ser.error;
        return false;
    }

    // Rotate rolling safety backup before overwriting existing valid save
    std::error_code ec;
    if (std::filesystem::exists(m_savePath, ec)) {
        auto currentCheck = SaveValidator::validateFile(m_savePath);
        if (currentCheck.valid) {
            BackupEntry bak;
            std::string bakErr;
            m_backupManager.createBackup(m_savePath, "auto", bak, bakErr);
            m_backupManager.pruneOldBackups(12);
        }
    }

    auto wr = utils::writeFileAtomic(m_savePath, ser.bytes);
    if (!wr.ok) {
        outError = wr.error;
        return false;
    }
    return true;
}

bool SaveManager::createManualBackup(std::string_view tag, BackupEntry& outEntry, std::string& outError) {
    return m_backupManager.createBackup(m_savePath, tag, outEntry, outError);
}

bool SaveManager::restoreFromBackup(
    const std::filesystem::path& backupPath,
    LocalSaveFile& outRestoredData,
    std::string& outError
) {
    if (!m_backupManager.restoreBackup(backupPath, m_savePath, outError)) {
        return false;
    }
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(m_savePath, bytes, outError)) {
        return false;
    }
    auto res = LocalSaveCodec::deserialize(bytes);
    if (!res.ok) {
        outError = res.error;
        return false;
    }
    outRestoredData = std::move(res.data);
    return true;
}

bool SaveManager::exportSave(const std::filesystem::path& exportPath, const LocalSaveFile& data, std::string& outError) {
    auto ser = LocalSaveCodec::serialize(data);
    if (!ser.ok) {
        outError = ser.error;
        return false;
    }
    auto wr = utils::writeFileAtomic(exportPath, ser.bytes);
    if (!wr.ok) {
        outError = wr.error;
        return false;
    }
    return true;
}

bool SaveManager::importSave(const std::filesystem::path& importPath, LocalSaveFile& outData, std::string& outError) {
    std::vector<uint8_t> bytes;
    if (!utils::readFileBytes(importPath, bytes, outError)) {
        return false;
    }
    auto res = LocalSaveCodec::deserialize(bytes);
    if (!res.ok) {
        outError = "Import rejected: " + res.error;
        return false;
    }
    // Backup current live save before replacing
    std::error_code ec;
    if (std::filesystem::exists(m_savePath, ec)) {
        BackupEntry bak;
        std::string ignored;
        m_backupManager.createBackup(m_savePath, "pre_import", bak, ignored);
    }
    auto wr = utils::writeFileAtomic(m_savePath, bytes);
    if (!wr.ok) {
        outError = wr.error;
        return false;
    }
    outData = std::move(res.data);
    return true;
}

ValidationReport SaveManager::checkIntegrity() const {
    return SaveValidator::validateFile(m_savePath);
}

std::vector<BackupEntry> SaveManager::listBackups() const {
    return m_backupManager.listBackups();
}

bool SaveManager::backupGeometryDashLocalFiles(const std::filesystem::path& gdSaveDir, std::string& outSummary) {
    std::error_code ec;
    if (!std::filesystem::exists(gdSaveDir, ec)) {
        outSummary = "Geometry Dash save directory not found: " + gdSaveDir.string();
        return false;
    }

    const auto targetDir = m_baseDir / "gd_backups" / std::to_string(utils::currentEpochSeconds());
    std::filesystem::create_directories(targetDir, ec);
    if (ec) {
        outSummary = "Failed to create GD backup directory: " + ec.message();
        return false;
    }

    const char* candidateFiles[] = {
        "CCGameManager.dat",
        "CCGameManager2.dat",
        "CCLocalLevels.dat",
        "CCLocalLevels2.dat"
    };

    int copiedCount = 0;
    for (const char* name : candidateFiles) {
        const auto src = gdSaveDir / name;
        if (!std::filesystem::exists(src, ec)) continue;
        std::vector<uint8_t> bytes;
        std::string err;
        if (utils::readFileBytes(src, bytes, err)) {
            auto wr = utils::writeFileAtomic(targetDir / name, bytes);
            if (wr.ok) ++copiedCount;
        }
    }

    outSummary = "Backed up " + std::to_string(copiedCount) + " GD local save file(s) to " + targetDir.string() +
        " (read-only snapshot; does not replace official cloud saves)";
    return copiedCount > 0;
}

} // namespace gder::save
