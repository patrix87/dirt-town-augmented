// eye_camera.h - the camera and the matrices the game draws one eye with, from its own camera and the headset.
#pragma once
#include <array>
#include "common/aim_ray.h"
#include "common/eye_view.h"
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

// From the two eyes now.
TrackingOrigin originAt(const EyeView &leftEye, const EyeView &rightEye);

struct EyeCamera {
    GameCamera camera;  // for the renderer: what it draws, and what it leaves out as out of sight
    // For the shaders, see eyeMatrices().
    EyeView view;
    Rotation worldFromEye;
    // Where the eye is from the camera above, world axes, metres: none when the renderer is given the eye's own place;
    // when both eyes are drawn from one camera between them (pairCamera), each eye's offset from it.
    Vector3 drawnFrom;
};

// Where the eye is in the world, metres.
Vector3 eyePlace(const EyeCamera &eye);

// The player's head as a camera of the game: midway between the two eyes, and between the ways their pictures face,
// which a headset may turn outwards. The rest is the left eye's.
GameCamera headCamera(const EyeCamera &left, const EyeCamera &right);

// The origin stands for the game's camera; the room turns and tilts with it. The third person camera circles its
// subject when the player looks up or down: with a level room the view would only rise and sink. aspect: width over
// height of the image the game draws.
EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect);

// Both eyes drawn from one camera of the renderer (the Eye Drawing setting's Same Camera and One Run), so that the game
// works out its shadow maps, its culling and its details once for both: the game sees the same world for each eye.
struct EyePair {
    GameCamera camera;              // for the renderer: between the eyes, a little behind them
    std::array<EyeCamera, 2> eyes;  // left, right: each with that camera and its offset from it
    double pulledBackM = 0.0;       // how far behind the eyes' middle the camera is
    bool covers = true;             // its field of view covers all of both eyes; false past the widest it can be
};

// The camera both eyes are drawn from, from each eye's own camera (eyeCamera): it looks along the middle of the two
// eyes' ways, with the head's lean, from behind their middle by as much as its field of view needs for each eye's own
// place to be inside it (some 15 mm), and its field of view, symmetric as the game's, covers every corner of both eyes'
// pictures as they go out from each eye, with the same 5 % margin as an eye's own (cullingFov), and at most 170
// degrees upright. aspect: width over height of the image the game draws.
EyePair pairCamera(const EyeCamera &left, const EyeCamera &right, double aspect);

// Whether that camera can see all of what this headset's eyes see, by how they are turned and how far they see, however
// the head is held: false for displays so wide and so angled that things would be missing at the edges.
bool oneCameraCovers(const EyeView &leftEye, const EyeView &rightEye, double aspect);

// The flat game's one picture as an eye: the camera as the game would draw it in its window, seen straight ahead, with
// its own field of view upright and aspect (width over height) across. For the mod's work on the flat picture, as on
// an eye's (launched flat, or the headset off).
EyeCamera flatEye(const GameCamera &camera, double aspect);

// The shapes of two pictures, width over height: the one shown and the image the game draws.
struct PictureShapes {
    double shape = 1.0;
    double aspect = 1.0;
};

// What a monitor shows of what the player sees, as an eye in the room: from the middle of the two eyes, along the
// middle of their ways, with the head's lean; as far up and down as the game's own field of view, and as far to the
// sides as the monitor's shape has it. Less, in a window so wide that the game's camera, in its own image's shape,
// could not see all of it (170 degrees upright).
EyeView headView(const EyeView &leftEye, const EyeView &rightEye, double fovDegrees, const PictureShapes &shapes);

// The line of sight of the flat picture: from the camera, where it looks. World, metres.
AimRay cameraRay(const GameCamera &camera);

// The player's line of sight: from the dominant eye, straight ahead of the head, which is midway between where the two
// eyes' pictures face (a headset may turn each picture outwards, the Valve Index by 5 degrees). World, metres.
AimRay sightRay(const EyeCamera &dominant, const EyeCamera &other);

// How much smaller things are in the eye's picture than in the game's own, for the same height in pixels.
double pictureScale(const GameCamera &game, const EyeView &eye);

// The eye's exact view, with the head's roll and the uneven edges, and the depths the game works with. The game's
// shaders get places relative to the camera it was given: the view takes them on to the eye by drawnFrom, so its
// matrix is no longer a rotation alone when the eye is not that camera.
ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth);

}  // namespace dtvr::stereo
