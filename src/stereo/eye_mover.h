// eye_mover.h - the keys that move the view in a cab, the six above the arrows, which keyboards without a numeric
// keypad have too, by default: Home and End ahead and back, Delete and Page Down to the left and right, Page Up and
// Insert up and down. The recentering key (F5) held for a second puts the view back where the driver's eyes are;
// pressed, it only recenters. The player can choose other keys, and gamepad buttons (src/common/keys.h).
#pragma once
#include <cstdint>
#include <optional>
#include "common/geometry.h"
#include "common/mod_input.h"

namespace dtvr::stereo {

class EyeMover {
  public:
    enum class Change : std::uint8_t {
        none,
        moving,
        done,   // the last key was let go
        reset,  // the recentering key was held: the view is back where the driver's eyes are
    };

    // For each frame in a cab: moves this offset, in the seat's axes. down: the mod's actions held in this frame. now:
    // seconds.
    Change move(Vector3 &offset, ActionsDown down, double now);

  private:
    std::optional<double> resetFrom_;  // when the recentering key went down, seconds
    double before_ = 0.0;              // seconds
    bool moving_ = false;
};

}  // namespace dtvr::stereo
