// mirror_crop.h - the part of an eye's picture the game's window shows while the headset is worn, in the window's
// shape or whole, and the part of a picture of an eye's shape that the Streamer View draws for the window.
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

    bool operator==(const PictureRect &) const = default;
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

// How the game's flat picture is drawn into an image of another shape, with pixels as wide as high.
struct StreamerBand {
    double fovDegrees = 0.0;  // upright, of the camera whose view fills the whole image
    PictureRect shown;        // the part with the window's shape and the game's own view, in the middle
};

// width, height: the image's, in pixels. windowShape: the window's width over its height. fovDegrees: the game's own
// field of view, upright, for that window. An image narrower than the window has the game's view to the sides, and more
// than it up and down: at most 170 degrees, which a window some 7 times as wide as high would pass: it then sees less.
StreamerBand streamerBand(std::uint32_t width, std::uint32_t height, double windowShape, double fovDegrees);

// A part of an image of width x height pixels with 1/32 of its shorter side more around it, inside the image: for the
// passes that read the pixels beside the one they draw, such as the outlines, the FXAA and the bloom.
PictureRect withMargin(const PictureRect &part, std::uint32_t width, std::uint32_t height);

}  // namespace dtvr::stereo
