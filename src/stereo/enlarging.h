// enlarging.h - what drawing an eye with fewer pixels and having DLSS enlarge the picture needs worked out: the size
// the game draws at, how many shifts of the picture there are, and how much finer the game's textures are read.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dtvr::stereo {

// How much smaller than it is shown the game draws a picture that is smoothed over frames and enlarged, as NVIDIA
// and AMD name it.
enum class UpscaleMode : std::uint8_t {
    native,       // not at all: only smoothed (NVIDIA's DLAA, AMD's Native AA)
    quality,      // two thirds of each side
    balanced,     // 58 % of each side (NVIDIA), 59 % (AMD)
    performance,  // half of each side
    ultra,        // 0.77 of each side, NVIDIA's Ultra Quality, of the mod's own size
};

// The size of a picture, pixels.
struct PictureSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const PictureSize &, const PictureSize &) = default;
};

// The size the game draws an eye at, for the size DLSS names as its best for a picture shown at `shown`: each side
// even, as the eye's own size is (sideAt in src/common/settings.h), one pixel more where DLSS's is odd. Nothing when
// DLSS's size is none, or not smaller than the picture shown.
std::optional<PictureSize> drawnSize(const PictureSize &best, const PictureSize &shown);

// The size AMD's FSR draws a picture at that it enlarges to `shown` in this mode: the side shown over AMD's ratio,
// 1.5 for Quality, 1.7 for Balanced, 2 for Performance (its ffx_upscale.h), cut to whole pixels as AMD's own query
// does. Nothing for Native AA, and for a mode AMD has not.
std::optional<PictureSize> fsrBestSize(UpscaleMode mode, const PictureSize &shown);

// How many shifts of the picture there are before they repeat, for a picture drawn at one size and shown at another.
// NVIDIA's guide to DLSS: 8 times the pixels shown for each pixel drawn, so that every pixel shown is covered as
// often as without enlarging; 18 for two thirds of each side, 32 for half. Never fewer than for a picture that is not
// enlarged (kShifts in src/stereo/eye_motion.h).
std::size_t shiftCount(const PictureSize &drawn, const PictureSize &shown);

// What is added to the mip bias of the game's texture samplers, for a picture drawn at one size and shown at
// another: the textures are read as fine as the picture shown needs them, not the smaller one drawn. NVIDIA's guide
// to DLSS: the base 2 logarithm of the drawn width over the shown one; -0.58 for two thirds of each side, -1 for
// half. 0 for a picture that is not enlarged.
float textureBias(const PictureSize &drawn, const PictureSize &shown);

}  // namespace dtvr::stereo
