// panel.h - a flat picture that hangs in the player's room.
#pragma once
#include "common/geometry.h"

namespace dtvr {

// Faces the player when its orientation is that of somebody looking at it. Place in the room, sizes in metres.
struct Panel {
    Vector3 center;
    Rotation orientation;
    double width = 0.0;
    double height = 0.0;
};

}  // namespace dtvr
