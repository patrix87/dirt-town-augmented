// eye_passes.h - which of the passes inside one run of the game's renderer draw an eye's own picture and which draw
// what both eyes share (the shadow maps, the probes, a mirror's picture), by the sizes of the images they draw into.
// Pure: for the census of a run (src/stereo/run_census.h) and for drawing both eyes from one run.
#pragma once
#include <cstdint>
#include <optional>
#include <span>

namespace dtvr::stereo {

struct ImageSize {
    std::uint32_t width = 0;  // pixels
    std::uint32_t height = 0;

    bool operator==(const ImageSize &) const = default;
};

enum class PassKind : std::uint8_t {
    eye,     // the eye's own picture, or a part of it: drawn again for the other eye
    mirror,  // a camera of the game's own, such as a mirror's: a picture with its own depth, of another size
    shared,  // the same for both eyes: the shadow maps, the probes, anything not of the eye's size
};

// Whether an image is of the eye's picture: the scene's own size, or a half of it, a quarter and so on down to a 64th
// (the game's bloom halves its picture again and again: DirtTownVR's v1.0.19 found the halves), each side within a
// pixel of it, the same halving both ways. A halving under 8 pixels a side is too small to tell from anything else.
bool isEyeSized(ImageSize image, ImageSize scene);

// The size of such an image when the eye's picture has another size: wanted, halved as many times as the image is of
// the scene. None when it is not of the eye's picture.
std::optional<ImageSize> resized(ImageSize image, ImageSize scene, ImageSize wanted);

// The sizes of the pictures its passes over the whole picture read, in the game's view block (kPictureSizesAt), each
// where it is of the eye's picture, as they are when that picture has the wanted size.
void resizePictures(std::span<float> block, ImageSize scene, ImageSize wanted);

// A pass by its colour images and its depth image, if it has one: of the eye when a colour image is eye sized, or the
// depth image has the scene's own size (a pass of depth alone, as the game's shadows are, is shared at any other size);
// a mirror's when it has colour and depth of another size (square, before the scene, as DirtTownVR found them); shared
// otherwise.
PassKind passKind(std::span<const ImageSize> colours, std::optional<ImageSize> depth, ImageSize scene);

}  // namespace dtvr::stereo
