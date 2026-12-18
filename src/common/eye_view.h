// eye_view.h - where an eye is and what it sees, as the headset reports it, and where the player started from.
#pragma once
#include "common/geometry.h"

namespace dtvr {

// One eye in the player's room, as OpenXR locates it.
struct EyeView {
    Vector3 position;  // metres
    Rotation orientation;
    // Tangents of the angles from straight ahead to the edges of the view; left and down are negative.
    double left = 0.0;
    double right = 0.0;
    double up = 0.0;
    double down = 0.0;
};

// The place and heading in the room that count as the middle: where the head was at the last recenter.
struct TrackingOrigin {
    Vector3 position;
    double heading = 0.0;  // radians, positive to the left
};

}  // namespace dtvr
