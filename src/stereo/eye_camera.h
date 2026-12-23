// eye_camera.h - the camera and the matrices the game draws one eye with, from its own camera and the headset.
#pragma once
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
};

// The origin stands for the game's camera; the room turns and tilts with it. The third person camera circles its
// subject when the player looks up or down: with a level room the view would only rise and sink. aspect: width over
// height of the image the game draws.
EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect);

// The flat game's one picture as an eye: the camera as the game would draw it in its window, seen straight ahead, with
// its own field of view upright and aspect (width over height) across. For the mod's work on the flat picture, as on
// an eye's (launched flat, or the headset off).
EyeCamera flatEye(const GameCamera &camera, double aspect);

// The line of sight of the flat picture: from the camera, where it looks. World, metres.
AimRay cameraRay(const GameCamera &camera);

// The player's line of sight: from the dominant eye, straight ahead of the head, which is midway between where the two
// eyes' pictures face (a headset may turn each picture outwards, the Valve Index by 5 degrees). World, metres.
AimRay sightRay(const EyeCamera &dominant, const EyeCamera &other);

// How much smaller things are in the eye's picture than in the game's own, for the same height in pixels.
double pictureScale(const GameCamera &game, const EyeView &eye);

// The eye's exact view, with the head's roll and the uneven edges, and the depths the game works with.
ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth);

}  // namespace dtvr::stereo
