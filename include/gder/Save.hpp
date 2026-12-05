#pragma once

#include "gder/Types.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace gder::save {

struct SerializationResult {
    bool ok = false;
    std::vector<uint8_t> bytes;
    std::string error;
};

struct DeserializationResult {
    bool ok = false;
    LocalSaveFile data;
    bool migrated = false;
    uint16_t sourceVersion = 0;
    std::string error;
};

struct ValidationReport {
    bool valid = false;
    uint16_t detectedVersion = 0;
    uint32_t expectedCrc32 = 0;
    uint32_t actualCrc32 = 0;
    size_t fileSizeBytes = 0;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};

// Binary codec with header, section directory, CRC32 checksum, and version migration
class LocalSaveCodec {
public:
    static SerializationResult serialize(const LocalSaveFile& file);
    static DeserializationResult deserialize(const std::vector<uint8_t>& bytes);
    static ValidationReport validateBytes(const std::vector<uint8_t>& bytes);
};

class SaveMigration {
public:
    static bool canMigrate(uint16_t fromVersion) noexcept;
    static bool migrateToLatest(LocalSaveFile& saveFile, uint16_t fromVersion, std::string& outError);
};

class SaveValidator {
public:
    static ValidationReport validateFile(const std::filesystem::path& path);
    static bool verifyProfileIntegrity(const GderProfile& profile, std::vector<std::string>& outWarnings);
};

struct BackupEntry {
    std::string filename;
    std::filesystem::path path;
    int64_t createdAtEpoch = 0;
    size_t sizeBytes = 0;
    bool crcValid = false;
};

class BackupManager {
public:
    explicit BackupManager(std::filesystem::path backupDir);

    bool createBackup(const std::filesystem::path& sourceSavePath, std::string_view tag, BackupEntry& outEntry, std::string& outError);
    std::vector<BackupEntry> listBackups() const;
    bool restoreBackup(const std::filesystem::path& backupPath, const std::filesystem::path& targetSavePath, std::string& outError);
    void pruneOldBackups(size_t maxKeep = 15);

private:
    std::filesystem::path m_backupDir;
};

class SaveManager {
public:
    explicit SaveManager(std::filesystem::path baseDir);

    const std::filesystem::path& saveFilePath() const noexcept { return m_savePath; }
    const std::filesystem::path& backupDir() const noexcept { return m_backupDir; }

    bool loadOrInitialize(LocalSaveFile& outData, std::string& outNotice);
    bool saveAll(LocalSaveFile& data, std::string& outError);
    bool createManualBackup(std::string_view tag, BackupEntry& outEntry, std::string& outError);
    bool restoreFromBackup(const std::filesystem::path& backupPath, LocalSaveFile& outRestoredData, std::string& outError);

    bool exportSave(const std::filesystem::path& exportPath, const LocalSaveFile& data, std::string& outError);
    bool importSave(const std::filesystem::path& importPath, LocalSaveFile& outData, std::string& outError);

    ValidationReport checkIntegrity() const;
    std::vector<BackupEntry> listBackups() const;

    // Safe Geometry Dash local game-data snapshot backup (never overwrites original GD files blindly)
    bool backupGeometryDashLocalFiles(const std::filesystem::path& gdSaveDir, std::string& outSummary);

    static LocalSaveFile createDefaultSave();

private:
    std::filesystem::path m_baseDir;
    std::filesystem::path m_savePath;
    std::filesystem::path m_backupDir;
    BackupManager m_backupManager;
};

} // namespace gder::save
