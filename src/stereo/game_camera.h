// game_camera.h - the camera the game's scene renderer takes, and the matrices it makes of it.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include "common/geometry.h"

namespace dtvr::stereo {

// The renderer reads it through a pointer and loads the position with 32-byte instructions, hence the alignment.
// Layout found by dirttown-vr-mod; checked in builds up to 27366926.
struct alignas(32) GameCamera {
    std::array<double, 4> position{};  // world, metres; the fourth is unused
    float yaw = 0.0f;                  // radians, positive to the right; 0 looks along -z
    float pitch = 0.0f;                // radians, positive upwards
    float fovDegrees = 0.0f;           // vertical
    float roll = 0.0f;                 // radians, positive to the left: in a cab it leans with the machine
    float nearM = 0.0f;
    float farM = 0.0f;
    std::array<float, 2> padding{};  // not the game's: fills the size up to the alignment
};

constexpr std::size_t kGameCameraBytes = 56;  // what the game has of it

// In the world, metres.
Vector3 placeOf(const GameCamera &camera);

// Both at once, see below.
Pose poseOf(const GameCamera &camera);

// The camera's direction and lean as a rotation from its own axes to the world's, and the other way round.
Rotation turnOf(const GameCamera &camera);
void turnTo(GameCamera &camera, const Rotation &worldFromCamera);

// Whether the values make sense for a camera: what the memory behind a pointer is checked with.
bool plausible(const GameCamera &camera);

// The game's view of one camera, as it gives it to its shaders. World positions are relative to the camera there, so
// the view is a rotation only. Depth is reversed: 1 at the near plane, 0 at the far one.
struct ViewMatrices {
    Matrix4 viewProjection{};
    Matrix4 inverse{};
    Matrix4 view{};
};

// The size of the game's view block: 2128 bytes in the full game.
constexpr std::size_t kViewBlockFloats = 532;

// The matrices in a block of shader constants, when it is the game's view block.
std::optional<ViewMatrices> readViewBlock(std::span<const float> block);

// Whether this is the view of the camera itself, not of a mirror or of another camera: whether it looks the same way.
bool isViewOf(const ViewMatrices &matrices, const GameCamera &camera);

// The width of the game's outlines in its view block, in pixels: the floats are its "outline" constant, whose first
// value the outline shader steps aside by to find an edge (up to four times as far, for poles and the like).
constexpr std::size_t kOutlineWidthAt = 100;

// The size of the picture in pixels that outline_fs divides its ring of steps by, to texture coordinates: the first
// two of its "post01" constants, at byte 784 (dxc -dumpbin of outline_fs.dxil, build 27535554).
constexpr std::size_t kOutlinePictureAt = 196;

// The first of the sizes in pixels, across and up, of the pictures that the game's passes over the whole picture read:
// its "post01", "post23" and "post4" constants, five sizes one after the other, of which each of those passes steps
// aside by a pixel. The outlines', the bloom's, the composite's and the FXAA's shaders read them, and no other of the
// game's; none asks a texture for its size or reads one by a pixel's place (dxc -dumpbin of every one, 2026-12-27).
constexpr std::size_t kPictureSizesAt = kOutlinePictureAt;
constexpr std::size_t kPictureSizes = 5;

// The switch of the game's FXAA in its view block: the first of its "flags" constants, at byte 448. Only the shader of
// the renderer's last pass reads it, fxaa_fs, in the block its pixels get: below 0.5 it gives the picture as it is
// (read in every compiled shader of the game with dxc -dumpbin, build 27535554).
constexpr std::size_t kFxaaSwitchAt = 112;

// Leaves the game's FXAA out of a view block, for a picture the mod smooths itself: out gets the block with the
// switch off. copied: out has the block already, with the eye's view in it, and only the switch is changed.
// False, and nothing is written, when the block has not a view block's size, out is smaller, or the FXAA is off in it.
bool withoutFxaa(std::span<const float> block, std::span<float> out, bool copied);

// Where the view block has what the shaders find the shadow maps' texels with, in floats: the names are the game's own,
// from its compiled shaders (build 27535554). All 23 that sample shadowMap read it so, and cloud_map_fs, which draws
// the clouds' shadow into a corner of the same image; no other shader reads either number.
constexpr std::size_t kShadowTexelAt = 71;      // params, its fourth: one over the image's height
constexpr std::size_t kCloudTexelsAt = 403;     // cabShadowB, its fourth: texels across the clouds' corner
constexpr float kShadowTexel = 1.0F / 2048.0F;  // as the game has it

// Whether it is a view block, of a game that counts its shadow maps' texels so.
bool countsShadowTexels(std::span<const float> block);

// The view block with those numbers for shadow maps twice as wide and high (src/stereo/shadow_atlas.h). False when it
// is none that countsShadowTexels. out: at least as long as the block, and may be the block itself.
bool forTwiceTheTexels(std::span<const float> block, std::span<float> out);

// How depth comes out of a view-projection: a point at distance d ahead has the depth offset / d - scale.
struct DepthRange {
    double scale = 0.0;
    double offset = 0.0;  // metres; the near plane's distance, or a little more
};

DepthRange depthRange(const ViewMatrices &matrices);

// Whose picture the game draws: the camera's it was given, or a camera's of its own, such as a mirror's. A mirror's
// camera has the same projection as the game's, so its matrices look like the view's times an object's place.
enum class Picture : std::uint8_t {
    camera,
    otherCamera
};

// Puts one view in the place of another in shader constants.
class ViewReplacement {
  public:
    ViewReplacement(const ViewMatrices &from, const ViewMatrices &with);

    // Replaces the view's matrices wherever the block has them, and with them, in the camera's picture, the matrices
    // the game has made of its view-projection and an object's place: it draws single objects (poles, wheels, the
    // figure) with those. How many it replaced.
    std::size_t apply(std::span<float> block, Picture picture = Picture::camera) const;

    // The same into out, which takes a copy of block at the first replacement only: most of the game's blocks have
    // nothing to replace, and are left as they are, uncopied. out: as large as block, not the same memory.
    std::size_t apply(std::span<const float> block, std::span<float> out, Picture picture = Picture::camera) const;

    // The same in the view block of a pixel shader, where the view-projection stays the game's. Pixels only use it to
    // find the lights near them: the game sorts those into cells of its own view, which is not quite the eye's (found
    // in all of its pixel shaders, 2026-12-17).
    std::size_t applyForPixels(std::span<float> block, Picture picture = Picture::camera) const;
    std::size_t applyForPixels(std::span<const float> block, std::span<float> out,
                               Picture picture = Picture::camera) const;

  private:
    bool isDerived(std::span<const float> matrix) const;

    ViewMatrices from_;
    ViewMatrices with_;
    Matrix4 correction_;  // from's image of a point to with's
    DepthRange depth_;    // of from
};

}  // namespace dtvr::stereo
