#include "gder/Utils.hpp"

#include <array>
#include <cstdio>

namespace gder::utils {

namespace {
consteval std::array<uint32_t, 256> buildCrc32Table() noexcept {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        table[i] = c;
    }
    return table;
}

inline constexpr auto kCrcTable = buildCrc32Table();
} // namespace

uint32_t crc32(const uint8_t* data, size_t size) noexcept {
    if (!data || size == 0) return 0u;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc = kCrcTable[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

uint32_t crc32(std::string_view text) noexcept {
    return crc32(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::string toHex32(uint32_t value) {
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%08X", value);
    return std::string(buf);
}

} // namespace gder::utils
