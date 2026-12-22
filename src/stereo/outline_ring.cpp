// outline_ring.cpp - the game's outline shader with the diagonal steps of its ring on whole pixels.
// The ring is a constant array of 16 floats in the shader's code, `kRingTaps`, in both of its copies of it (the code
// itself, and the one the shader carries for tools): 0.70710... becomes 0.5 and -0.70710... becomes -0.5. LLVM's
// bitcode keeps each in as many bits as before, so the change is a few bytes in place. Direct3D checks the checksum at
// the start of the file, a variant of MD5 over the rest, which is given here for the changed file (checked: SDL 3.4.16
// makes a Direct3D 12 pipeline with it on an RTX 4090, and refuses one with a single bit changed).
// tools/outline_ring.py makes these tables from the game's file, and checks them: run it when the game's shader
// changes.
#include "stereo/outline_ring.h"
#include <algorithm>
#include <array>

namespace dtvr::stereo {
namespace {

// The game's shaders/outline_fs.dxil, build 27535554: its size and checksum.
constexpr std::size_t kShaderSize = 12220;  // bytes
constexpr std::size_t kChecksumAt = 4;      // the checksum's 16 bytes, after "DXBC"
constexpr std::array<std::uint8_t, 16> kGameChecksum{0x96, 0xA7, 0xC0, 0x2A, 0x3D, 0xAD, 0xC0, 0x7E,
                                                     0x1B, 0xDA, 0x2D, 0xEB, 0x6A, 0x5B, 0xFB, 0x18};
constexpr std::array<std::uint8_t, 16> kRingChecksum{0x74, 0xD0, 0xEE, 0x46, 0x71, 0xE9, 0x2B, 0xD8,
                                                     0x4F, 0x3F, 0x7D, 0x71, 0x12, 0x8C, 0x26, 0xCA};

struct ByteChange {
    std::uint16_t at = 0;  // in the file
    std::uint8_t was = 0;  // the game's
    std::uint8_t becomes = 0;
};

// clang-format off
constexpr std::array<ByteChange, 70> kChanges{{
    {1967, 0x0B, 0x03}, {1968, 0xC9, 0x41}, {1969, 0x50, 0x10}, {1970, 0x9D, 0x84}, {1972, 0x21, 0x01},
    {1973, 0x24, 0x04}, {1974, 0x43, 0x41}, {1975, 0x75, 0x10}, {1977, 0x85, 0x05}, {1978, 0x90, 0x10},
    {1979, 0x0C, 0x04}, {1980, 0xD5, 0x41}, {1981, 0xF9, 0xF8}, {1982, 0x0B, 0x03}, {1983, 0xC9, 0x41},
    {1984, 0x50, 0x10}, {1985, 0x9D, 0x84}, {1987, 0x21, 0x01}, {1988, 0x24, 0x04}, {1989, 0x43, 0x41},
    {1990, 0x75, 0x10}, {1992, 0x85, 0x05}, {1993, 0x90, 0x10}, {1994, 0x0C, 0x04}, {1995, 0xD5, 0x41},
    {1996, 0xF9, 0xF8}, {1997, 0x0B, 0x03}, {1998, 0xC9, 0x41}, {1999, 0x50, 0x10}, {2000, 0x9D, 0x84},
    {2001, 0xBF, 0x3F}, {2002, 0x90, 0x10}, {2003, 0x0C, 0x04}, {2004, 0xD5, 0x41}, {2005, 0xF9, 0xF8},
    {7441, 0xBF, 0x3F}, {7442, 0x90, 0x10}, {7443, 0x0C, 0x04}, {7444, 0xD5, 0x41}, {7445, 0xF9, 0xF8},
    {7447, 0x42, 0x40}, {7448, 0x32, 0x10}, {7449, 0x54, 0x04}, {7450, 0xE7, 0xE1}, {7452, 0x08, 0x00},
    {7453, 0xC9, 0x41}, {7454, 0x50, 0x10}, {7455, 0x9D, 0x84}, {7456, 0xBF, 0x3F}, {7457, 0x90, 0x10},
    {7458, 0x0C, 0x04}, {7459, 0xD5, 0x41}, {7460, 0xF9, 0xF8}, {7462, 0x42, 0x40}, {7463, 0x32, 0x10},
    {7464, 0x54, 0x04}, {7465, 0xE7, 0xE1}, {7467, 0x08, 0x00}, {7468, 0xC9, 0x41}, {7469, 0x50, 0x10},
    {7470, 0x9D, 0x84}, {7471, 0xBF, 0x3F}, {7472, 0x90, 0x10}, {7473, 0x0C, 0x04}, {7474, 0xD5, 0x41},
    {7475, 0xF9, 0xF8}, {7476, 0x0B, 0x03}, {7477, 0xC9, 0x41}, {7478, 0x50, 0x10}, {7479, 0x9D, 0x84},
}};
// clang-format on

bool isGameShader(std::span<const std::uint8_t> code) {
    return code.size() == kShaderSize &&
           std::ranges::equal(code.subspan(kChecksumAt, kGameChecksum.size()), kGameChecksum) &&
           std::ranges::all_of(kChanges, [&](const ByteChange &change) { return code[change.at] == change.was; });
}

}  // namespace

std::vector<std::uint8_t> outlineRingOnPixels(std::span<const std::uint8_t> code) {
    if (!isGameShader(code)) {
        return {};
    }
    std::vector<std::uint8_t> changed(code.begin(), code.end());
    std::ranges::copy(kRingChecksum, changed.begin() + kChecksumAt);
    for (const ByteChange &change : kChanges) {
        changed[change.at] = change.becomes;
    }
    return changed;
}

}  // namespace dtvr::stereo
