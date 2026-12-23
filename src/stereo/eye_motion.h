// eye_motion.h - what smoothing an eye's picture over frames needs of the eye's camera: a shift of the picture by less
// than a pixel, another in each frame, and where each pixel was in the picture of the frame before.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include "common/eye_view.h"
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

// How far what an eye sees is moved in its picture, in pixels of that picture: x to the right, y down.
struct PixelShift {
    double x = 0.0;
    double y = 0.0;
};

// How many shifts there are before they repeat, for a picture that is not enlarged. NVIDIA's guide to DLSS asks for
// at least 8 then, and prefers 16 or more. An enlarged picture has more (src/stereo/enlarging.h).
constexpr std::size_t kShifts = 16;

// The shift of a frame, each within half a pixel: the Halton sequence of bases 2 and 3, which DLSS is trained with,
// around the middle of the pixel. count: how many shifts there are before they repeat, 1 or more.
PixelShift shiftOf(std::uint64_t frame, std::size_t count = kShifts);

// The eye's view with its picture of this size shifted so: the edges of the view move, the eye does not.
EyeView shifted(const EyeView &eye, const PixelShift &shift, std::uint32_t width, std::uint32_t height);

// The same shift of a picture the game draws with its own matrices (the flat picture): what shifted() does to a view's
// edges, as a move in clip space before the view-projection, x by 2 shift.x / width and y by -2 shift.y / height times
// w; its inverse the other way after the game's inverse. The view itself stays.
ViewMatrices shiftedMatrices(const ViewMatrices &matrices, const PixelShift &shift, std::uint32_t width,
                             std::uint32_t height);

// One eye as a frame was drawn for it.
struct EyeFrame {
    Vector3 place;          // world, metres
    Rotation worldFromEye;  // x right, y up, -z ahead of the eye
    EyeView view;           // without the frame's shift
    DepthRange depth;       // how the game's depth image tells distance
};

// A matrix, column by column, that takes a pixel of this frame's picture and its depth to the same point in the
// picture of the frame before: from (x, y, depth, 1), x and y from -1 at the left and bottom edge to 1 at the right
// and top one, as the picture is without its shift, to a point whose x and y over its w are the same kind of place in
// the last picture. A w of 0 or less: the point was not ahead of the eye then.
// For what stands still in the world. carriedNow and carriedThen: for what moves with something whose place in the
// world is known in both frames instead, as a cab's inside with its seat.
Matrix4 motionMatrix(const EyeFrame &now, const EyeFrame &then);
Matrix4 motionMatrix(const EyeFrame &now, const EyeFrame &then, const Pose &carriedNow, const Pose &carriedThen);

// The depth, as the game's depth image has it, of a point so many metres ahead of the eye.
double depthAt(const DepthRange &depth, double metres);

// Whether the picture of the frame before is of no use for this one, as after a jump of the camera: the eye is more
// than a few metres from where it was, or looks another way altogether.
bool isCut(const EyeFrame &now, const EyeFrame &then);

}  // namespace dtvr::stereo
