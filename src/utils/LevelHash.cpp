#include "gder/Utils.hpp"

#include <cstdio>

namespace gder::utils {

uint64_t fnv1a64(std::string_view data) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string computeLevelDataHash(std::string_view levelString, int64_t levelId, int32_t levelVersion) {
    const uint64_t h1 = fnv1a64(levelString);
    const uint32_t h2 = crc32(levelString);
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "%lld:v%d:%016llX:%08X",
        static_cast<long long>(levelId),
        levelVersion,
        static_cast<unsigned long long>(h1),
        h2);
    return std::string(buf);
}

} // namespace gder::utils
