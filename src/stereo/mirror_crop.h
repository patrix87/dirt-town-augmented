// mirror_crop.h - the part of an eye's picture the game's window shows while the headset is worn, in the window's
// shape or whole.
#pragma once
#include <array>
#include <cstdint>
#include "common/eye_view.h"

namespace dtvr::stereo {

// A part of a picture, in pixels from its top left corner.
struct PictureRect {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

// The largest part of a picture of width x height pixels that has the window's shape, around the point the eye looks
// straight at (its edges are uneven), and inside the picture. So the monitor shows the eye neither stretched nor with
// bars: an eye of the Valve Index is 2848 x 3168, taller than wide, and a window 16:9. The whole picture when the
// shapes are the same, or a size is 0.
PictureRect mirrorCrop(std::uint32_t width, std::uint32_t height, std::uint32_t windowWidth, std::uint32_t windowHeight,
                       const EyeView &eye);

// Where in the window all of a picture of width x height pixels goes, as large as fits, in its own shape and in the
// middle: with nothing beside it where the shapes are the same. All of the window when a size is 0.
PictureRect wholeInside(std::uint32_t width, std::uint32_t height, const PictureRect &window);

// The window's two halves, left and right, for both eyes side by side: the left one a pixel narrower when the width is
// odd.
std::array<PictureRect, 2> windowHalves(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height);

}  // namespace dtvr::stereo
