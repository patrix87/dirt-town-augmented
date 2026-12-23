// shadow_probe.h - where the game's shadow maps lie around a camera, read from its shader constants: for the log.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "common/geometry.h"

namespace dtvr::stereo {

// Where the game's view block has what its pixel shaders find the sun's shadow with, in floats. The names are the
// game's own, from its compiled shaders (shaders/mesh_fs.dxil and the others that sample shadowMap, build 27535554,
// read with dxc -dumpbin). Each matrix takes a place relative to the camera, in metres, to a place in its map: x and y
// from -1 to 1 across it, the depth from 0, nearest the sun, to 1. Outside of that a pixel is lit.
constexpr std::size_t kSunLightAt = 32;    // lightViewProj: the map around the camera
constexpr std::size_t kSunAt = 72;         // light: the direction to the sun, in the world
constexpr std::size_t kCabLightAt = 380;   // cabLightViewProj: the finer map of a box, which replaces the first there
constexpr std::size_t kCabShadowAt = 396;  // cabShadow: its second value is above 0 when that map is used
constexpr std::size_t kCabBoxAt = 400;     // cabShadowB: the depth of the box's middle, and half its depth
constexpr std::size_t kFarLightAt = 404;   // farLightViewProj: the coarser map beyond the first
constexpr std::size_t kFarShadowAt = 420;  // farShadow: its first value is above 0 when that map is used

struct ShadowMap {
    bool used = false;
    double widthM = 0.0;  // across the map
    double depthM = 0.0;  // from its nearest depth to its farthest
    double x = 0.0;       // the camera's place in the map, -1 to 1 inside it
    double y = 0.0;
    double depth = 0.0;   // the camera's, 0 to 1 inside the map
    double reachM = 0.0;  // how far from the camera towards the sun the map goes: what stands farther casts no shadow
};

struct ShadowMaps {
    double sunLeftDegrees = 0.0;  // the sun's bearing from straight ahead of the camera, positive to the left
    double sunUpDegrees = 0.0;    // above the horizon
    ShadowMap sunMap;
    ShadowMap farMap;
    ShadowMap cabMap;
    double cabBox = 0.0;  // below 1: the camera is in the box of the cab's map; from 0.75 that map fades out
};

// From the game's view block, as its pixel shaders get it; nothing when the block is not one or has no sun.
std::optional<ShadowMaps> readShadowMaps(std::span<const float> viewBlock);

// What one run of the renderer was drawn with, for the log: the game fits its maps to the camera it is given, which in
// the headset sees much more than flat (docs/product.md, the shadows that reach further in VR).
struct ShadowView {
    bool flat = false;        // the flat game's picture; else an eye's
    double fovDegrees = 0.0;  // the camera's, upright
    double aspect = 0.0;      // of the picture, width over height
    double farM = 0.0;        // the camera's far plane
};

// What the game's shaders get for the shadows while one eye, or the flat picture, is drawn: the light matrices its
// vertex shaders draw the maps with, and the ones its pixel shaders look a shadow up with. They must be the same ones.
class ShadowWatch {
  public:
    // The eye's renderer starts, with this camera, and has run: what the shaders get is only taken in between.
    void start(const ShadowView &view = {});
    void stop();

    // Whether a whole run was watched and had the pixels' view block in it.
    bool complete() const;

    // Constants the game gives its vertex shaders.
    void vertexBlock(std::span<const float> block);

    // The view block the game gives its pixel shaders, of the eye's own view.
    void pixelView(std::span<const float> viewBlock);

    const std::optional<ShadowMaps> &maps() const;

    const ShadowView &view() const {
        return view_;
    }

    // How many different light matrices the vertex shaders got, and how many of them are in the pixels' view block.
    std::size_t lights() const;
    std::size_t lightsOfView() const;

  private:
    void note(std::span<const float> matrix);

    static constexpr std::size_t kMostLights = 8;
    std::array<Matrix4, kMostLights> lights_{};
    std::size_t count_ = 0;
    std::array<Matrix4, 3> ofView_{};
    std::optional<ShadowMaps> maps_;
    ShadowView view_;
    bool watching_ = false;
};

}  // namespace dtvr::stereo
