#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gder::utils {

uint32_t crc32(const uint8_t* data, size_t size) noexcept;
uint32_t crc32(std::string_view text) noexcept;
std::string toHex32(uint32_t value);

// Deterministic FNV-1a 64-bit + structural hash for GD level string compatibility checks
uint64_t fnv1a64(std::string_view data) noexcept;
std::string computeLevelDataHash(std::string_view levelString, int64_t levelId, int32_t levelVersion);

int64_t currentEpochSeconds() noexcept;
std::string formatDuration(double seconds);
std::string formatTimestamp(int64_t epochSeconds);

// Atomic file write via temp file + verification + rename
struct FileWriteResult {
    bool ok = false;
    std::string error;
    size_t bytesWritten = 0;
};

FileWriteResult writeFileAtomic(
    const std::filesystem::path& targetPath,
    const std::vector<uint8_t>& bytes
);

bool readFileBytes(
    const std::filesystem::path& sourcePath,
    std::vector<uint8_t>& outBytes,
    std::string& outError
);

// Lightweight self-contained QR matrix generator (Version 2/3 byte-mode for LAN room codes/URLs)
struct QrMatrix {
    int size = 0;
    std::vector<uint8_t> modules; // 0 = light, 1 = dark

    bool at(int x, int y) const noexcept {
        if (x < 0 || y < 0 || x >= size || y >= size) return false;
        return modules[static_cast<size_t>(y * size + x)] != 0;
    }
};

QrMatrix generateLanQrMatrix(std::string_view payload);

} // namespace gder::utils
