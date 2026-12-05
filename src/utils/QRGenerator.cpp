#include "gder/Utils.hpp"

#include <algorithm>
#include <array>

namespace gder::utils {

namespace {
void placeFinder(std::vector<uint8_t>& grid, std::vector<uint8_t>& reserved, int n, int ox, int oy) {
    for (int y = -1; y <= 7; ++y) {
        for (int x = -1; x <= 7; ++x) {
            const int gx = ox + x;
            const int gy = oy + y;
            if (gx < 0 || gy < 0 || gx >= n || gy >= n) continue;
            const bool isBorder = (x == -1 || x == 7 || y == -1 || y == 7);
            const bool isRing = (x == 0 || x == 6 || y == 0 || y == 6);
            const bool isCenter = (x >= 2 && x <= 4 && y >= 2 && y <= 4);
            grid[static_cast<size_t>(gy * n + gx)] = (!isBorder && (isRing || isCenter)) ? 1 : 0;
            reserved[static_cast<size_t>(gy * n + gx)] = 1;
        }
    }
}

void placeAlignment(std::vector<uint8_t>& grid, std::vector<uint8_t>& reserved, int n, int cx, int cy) {
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            const int gx = cx + dx;
            const int gy = cy + dy;
            if (gx < 0 || gy < 0 || gx >= n || gy >= n) continue;
            const bool dark = (std::max(std::abs(dx), std::abs(dy)) != 1);
            grid[static_cast<size_t>(gy * n + gx)] = dark ? 1 : 0;
            reserved[static_cast<size_t>(gy * n + gx)] = 1;
        }
    }
}

uint8_t gfMul(uint8_t a, uint8_t b) {
    uint8_t r = 0;
    for (int i = 0; i < 8; ++i) {
        if (b & 1) r ^= a;
        bool hi = (a & 0x80) != 0;
        a <<= 1;
        if (hi) a ^= 0x1D;
        b >>= 1;
    }
    return r;
}

std::vector<uint8_t> rsEncode(const std::vector<uint8_t>& data, int eccLen) {
    std::vector<uint8_t> gen(static_cast<size_t>(eccLen + 1), 0);
    gen[0] = 1;
    uint8_t root = 1;
    for (int i = 0; i < eccLen; ++i) {
        for (int j = eccLen; j >= 1; --j) {
            gen[j] = gen[j - 1] ^ gfMul(gen[j], root);
        }
        gen[0] = gfMul(gen[0], root);
        root = gfMul(root, 2);
    }
    std::vector<uint8_t> rem(static_cast<size_t>(eccLen), 0);
    for (uint8_t byte : data) {
        uint8_t factor = byte ^ rem[0];
        std::rotate(rem.begin(), rem.begin() + 1, rem.end());
        rem.back() = 0;
        for (int j = 0; j < eccLen; ++j) {
            rem[j] ^= gfMul(gen[static_cast<size_t>(eccLen - 1 - j)], factor);
        }
    }
    return rem;
}
} // namespace

QrMatrix generateLanQrMatrix(std::string_view payload) {
    // Version 2 QR (25x25), Level L: 34 data codewords, 10 EC codewords (44 total)
    constexpr int kSize = 25;
    constexpr int kDataCodewords = 34;
    constexpr int kEccCodewords = 10;

    QrMatrix out;
    out.size = kSize;
    out.modules.assign(static_cast<size_t>(kSize * kSize), 0);
    std::vector<uint8_t> reserved(static_cast<size_t>(kSize * kSize), 0);

    placeFinder(out.modules, reserved, kSize, 0, 0);
    placeFinder(out.modules, reserved, kSize, kSize - 7, 0);
    placeFinder(out.modules, reserved, kSize, 0, kSize - 7);
    placeAlignment(out.modules, reserved, kSize, 18, 18);

    for (int i = 8; i < kSize - 8; ++i) {
        const uint8_t bit = (i % 2 == 0) ? 1 : 0;
        out.modules[static_cast<size_t>(6 * kSize + i)] = bit;
        reserved[static_cast<size_t>(6 * kSize + i)] = 1;
        out.modules[static_cast<size_t>(i * kSize + 6)] = bit;
        reserved[static_cast<size_t>(i * kSize + 6)] = 1;
    }
    // Dark module + reserve format info strips
    out.modules[static_cast<size_t>((kSize - 8) * kSize + 8)] = 1;
    reserved[static_cast<size_t>((kSize - 8) * kSize + 8)] = 1;
    for (int i = 0; i < 9; ++i) {
        if (i != 6) {
            reserved[static_cast<size_t>(8 * kSize + i)] = 1;
            reserved[static_cast<size_t>(i * kSize + 8)] = 1;
        }
    }
    for (int i = kSize - 8; i < kSize; ++i) {
        reserved[static_cast<size_t>(8 * kSize + i)] = 1;
        reserved[static_cast<size_t>(i * kSize + 8)] = 1;
    }

    // Encode byte mode (0100), 8-bit length (up to 32 bytes for V2-L)
    const size_t maxLen = 32;
    const size_t len = std::min(payload.size(), maxLen);
    std::vector<uint8_t> bits;
    auto pushBits = [&](uint32_t val, int count) {
        for (int b = count - 1; b >= 0; --b) {
            bits.push_back(static_cast<uint8_t>((val >> b) & 1u));
        }
    };
    pushBits(0b0100, 4);
    pushBits(static_cast<uint32_t>(len), 8);
    for (size_t i = 0; i < len; ++i) {
        pushBits(static_cast<uint8_t>(payload[i]), 8);
    }
    const size_t capBits = kDataCodewords * 8;
    const size_t term = std::min<size_t>(4, capBits - bits.size());
    pushBits(0, static_cast<int>(term));
    while (bits.size() % 8 != 0) bits.push_back(0);

    std::vector<uint8_t> codewords;
    codewords.reserve(kDataCodewords + kEccCodewords);
    for (size_t i = 0; i < bits.size(); i += 8) {
        uint8_t byte = 0;
        for (int b = 0; b < 8; ++b) {
            byte = static_cast<uint8_t>((byte << 1) | bits[i + static_cast<size_t>(b)]);
        }
        codewords.push_back(byte);
    }
    const uint8_t padBytes[2] = {0xEC, 0x11};
    size_t padIdx = 0;
    while (codewords.size() < kDataCodewords) {
        codewords.push_back(padBytes[padIdx % 2]);
        ++padIdx;
    }
    auto ecc = rsEncode(codewords, kEccCodewords);
    codewords.insert(codewords.end(), ecc.begin(), ecc.end());

    // Zig-zag module placement
    std::vector<uint8_t> allBits;
    allBits.reserve(codewords.size() * 8 + 7);
    for (uint8_t c : codewords) {
        for (int b = 7; b >= 0; --b) allBits.push_back((c >> b) & 1u);
    }
    while (allBits.size() < 44 * 8 + 7) allBits.push_back(0);

    size_t bitCursor = 0;
    bool upward = true;
    for (int right = kSize - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int step = 0; step < kSize; ++step) {
            int y = upward ? (kSize - 1 - step) : step;
            for (int dx = 0; dx < 2; ++dx) {
                int x = right - dx;
                size_t idx = static_cast<size_t>(y * kSize + x);
                if (!reserved[idx] && bitCursor < allBits.size()) {
                    uint8_t dataBit = allBits[bitCursor++];
                    // Mask pattern 0: (y + x) % 2 == 0
                    if ((y + x) % 2 == 0) dataBit ^= 1u;
                    out.modules[idx] = dataBit;
                }
            }
        }
        upward = !upward;
    }

    // Format string for Level L (01), Mask 0 (000) -> BCH encoded 15-bit: 0x77C4
    constexpr uint16_t kFmt = 0x77C4;
    for (int i = 0; i < 6; ++i) {
        uint8_t b = (kFmt >> i) & 1u;
        out.modules[static_cast<size_t>(8 * kSize + i)] = b;
        out.modules[static_cast<size_t>((kSize - 1 - i) * kSize + 8)] = b;
    }
    out.modules[static_cast<size_t>(8 * kSize + 7)] = (kFmt >> 6) & 1u;
    out.modules[static_cast<size_t>(8 * kSize + 8)] = (kFmt >> 7) & 1u;
    out.modules[static_cast<size_t>(7 * kSize + 8)] = (kFmt >> 8) & 1u;
    for (int i = 9; i < 15; ++i) {
        uint8_t b = (kFmt >> i) & 1u;
        out.modules[static_cast<size_t>((14 - i) * kSize + 8)] = b;
    }
    for (int i = 6; i < 8; ++i) {
        out.modules[static_cast<size_t>(8 * kSize + (kSize - 15 + i + 7))] = (kFmt >> i) & 1u;
    }
    for (int i = 8; i < 15; ++i) {
        out.modules[static_cast<size_t>(8 * kSize + (kSize - 15 + i))] = (kFmt >> i) & 1u;
    }

    return out;
}

} // namespace gder::utils
