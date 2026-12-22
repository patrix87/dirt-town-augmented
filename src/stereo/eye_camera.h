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

// The player's line of sight: from the dominant eye, straight ahead of the head, which is midway between where the two
// eyes' pictures face (a headset may turn each picture outwards, the Valve Index by 5 degrees). World, metres.
AimRay sightRay(const EyeCamera &dominant, const EyeCamera &other);

// How much smaller things are in the eye's picture than in the game's own, for the same height in pixels.
double pictureScale(const GameCamera &game, const EyeView &eye);

// The width of outlines in the eye's picture, from the game's for a picture of the same height, both in pixels: whole
// pixels, at least one. share: the player's, 1 for all of it, 0 for none.
double outlineWidth(double gameWidth, double pictureScale, double share);

// The eye's exact view, with the head's roll and the uneven edges, and the depths the game works with.
ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth);

}  // namespace dtvr::stereo
