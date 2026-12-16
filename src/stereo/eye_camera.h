// eye_camera.h - the camera and the matrices the game draws one eye with, from its own camera and the headset.
#pragma once
#include "common/eye_view.h"
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

// The place and heading in the room that stand for the game's camera: where the head was at the last recenter.
struct TrackingOrigin {
    Vector3 position;
    double heading = 0.0;  // radians, positive to the left
};

// From the two eyes now.
TrackingOrigin originAt(const EyeView &leftEye, const EyeView &rightEye);

struct EyeCamera {
    GameCamera camera;  // for the renderer: what it draws, and what it leaves out as out of sight
    // For the shaders, see eyeMatrices().
    EyeView view;
    Rotation worldFromEye;
};

// The room turns and tilts with the game's camera. The third person camera circles its subject when the player looks up
// or down: with a level room the view would only rise and sink. aspect: width over height of the image the game draws.
EyeCamera eyeCamera(const GameCamera &game, const TrackingOrigin &origin, const EyeView &eye, double aspect);

// How much smaller things are in the eye's picture than in the game's own, for the same height in pixels. The game's
// outlines have a width in pixels, for its narrow view: unchanged, they stand beside thin things instead of around
// them.
double pictureScale(const GameCamera &game, const EyeView &eye);

// The eye's exact view, with the head's roll and the uneven edges, and the depths the game works with.
ViewMatrices eyeMatrices(const EyeCamera &eye, const DepthRange &depth);

}  // namespace dtvr::stereo
