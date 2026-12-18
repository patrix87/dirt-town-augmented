// eye_mover.h - the keys that move the view in a cab, the six above the arrows, which keyboards without a numeric
// keypad have too: Home and End ahead and back, Delete and Page Down to the left and right, Page Up and Insert up and
// down. F5 held for a second puts the view back where the driver's eyes are; pressed, it only recenters.
#pragma once
#include <cstdint>
#include <optional>
#include <windows.h>
#include "common/geometry.h"
#include "mod/hotkey.h"

namespace dtvr::stereo {

class EyeMover {
  public:
    enum class Change : std::uint8_t {
        none,
        moving,
        done,  // the last key was let go, or the place was reset
    };

    // For each frame in a cab: moves this offset, in the seat's axes. now: seconds.
    Change move(Vector3 &offset, double now);

  private:
    Hotkey ahead_{VK_HOME};
    Hotkey back_{VK_END};
    Hotkey left_{VK_DELETE};
    Hotkey right_{VK_NEXT};
    Hotkey up_{VK_PRIOR};
    Hotkey down_{VK_INSERT};
    Hotkey reset_{VK_F5};
    std::optional<double> resetFrom_;  // when F5 went down, seconds
    double before_ = 0.0;              // seconds
    bool moving_ = false;
};

}  // namespace dtvr::stereo
