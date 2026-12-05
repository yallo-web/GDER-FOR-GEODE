#include "gder/Utils.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <system_error>

namespace gder::utils {

int64_t currentEpochSeconds() noexcept {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string formatDuration(double seconds) {
    if (seconds < 0.0) seconds = 0.0;
    const auto totalMs = static_cast<uint64_t>(seconds * 1000.0);
    const auto mins = totalMs / 60000;
    const auto secs = (totalMs % 60000) / 1000;
    const auto ms = totalMs % 1000;
    char buf[48]{};
    std::snprintf(buf, sizeof(buf), "%02llu:%02llu.%03llu",
        static_cast<unsigned long long>(mins),
        static_cast<unsigned long long>(secs),
        static_cast<unsigned long long>(ms));
    return std::string(buf);
}

std::string formatTimestamp(int64_t epochSeconds) {
    if (epochSeconds <= 0) return "Never";
    std::time_t t = static_cast<std::time_t>(epochSeconds);
    std::tm tmBuf{};
#if defined(_WIN32)
    gmtime_s(&tmBuf, &t);
#else
    gmtime_r(&t, &tmBuf);
#endif
    char buf[80]{};
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
        tmBuf.tm_year + 1900,
        tmBuf.tm_mon + 1,
        tmBuf.tm_mday,
        tmBuf.tm_hour,
        tmBuf.tm_min,
        tmBuf.tm_sec);
    return std::string(buf);
}

FileWriteResult writeFileAtomic(
    const std::filesystem::path& targetPath,
    const std::vector<uint8_t>& bytes
) {
    FileWriteResult result;
    std::error_code ec;

    if (targetPath.has_parent_path()) {
        std::filesystem::create_directories(targetPath.parent_path(), ec);
        if (ec) {
            result.error = "Failed to create parent directory: " + ec.message();
            return result;
        }
    }

    const auto tmpPath = targetPath.string() + ".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            result.error = "Failed to open temporary file for atomic write";
            return result;
        }
        if (!bytes.empty()) {
            ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            std::filesystem::remove(tmpPath, ec);
            result.error = "Failed while flushing temporary file";
            return result;
        }
    }

    // Verify written file size matches payload before replacing live save
    const auto writtenSize = std::filesystem::file_size(tmpPath, ec);
    if (ec || writtenSize != bytes.size()) {
        std::filesystem::remove(tmpPath, ec);
        result.error = "Temporary file size verification failed";
        return result;
    }

    std::filesystem::rename(tmpPath, targetPath, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        result.error = "Atomic rename failed: " + ec.message();
        return result;
    }

    result.ok = true;
    result.bytesWritten = bytes.size();
    return result;
}

bool readFileBytes(
    const std::filesystem::path& sourcePath,
    std::vector<uint8_t>& outBytes,
    std::string& outError
) {
    std::error_code ec;
    if (!std::filesystem::exists(sourcePath, ec)) {
        outError = "File does not exist";
        return false;
    }
    const auto fileSize = std::filesystem::file_size(sourcePath, ec);
    if (ec) {
        outError = "Unable to stat file: " + ec.message();
        return false;
    }
    std::ifstream ifs(sourcePath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Unable to open file for reading";
        return false;
    }
    outBytes.resize(static_cast<size_t>(fileSize));
    if (fileSize > 0) {
        ifs.read(reinterpret_cast<char*>(outBytes.data()), static_cast<std::streamsize>(fileSize));
        if (!ifs) {
            outBytes.clear();
            outError = "Read failed before EOF";
            return false;
        }
    }
    return true;
}

} // namespace gder::utils
