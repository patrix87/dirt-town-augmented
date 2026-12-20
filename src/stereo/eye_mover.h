// eye_mover.h - the keys that move the view in a cab, the six above the arrows, which keyboards without a numeric
// keypad have too, by default: Home and End ahead and back, Delete and Page Down to the left and right, Page Up and
// Insert up and down. The recentering key (F5) held for a second puts the view back where the driver's eyes are;
// pressed, it only recenters. The player can choose other keys (src/common/keys.h).
#pragma once
#include <cstdint>
#include <optional>
#include "common/geometry.h"
#include "common/keys.h"
#include "mod/hotkey.h"

namespace dtvr::stereo {

class EyeMover {
  public:
    enum class Change : std::uint8_t {
        none,
        moving,
        done,  // the last key was let go, or the place was reset
    };

    // For each frame in a cab: moves this offset, in the seat's axes. keys: SDL's keyboard state of this frame. now:
    // seconds.
    Change move(Vector3 &offset, const bool *keys, double now);

    // The player's keys, from the settings.
    void useKeys(const ModKeys &keys);

  private:
    Hotkey ahead_{SDL_SCANCODE_HOME};
    Hotkey back_{SDL_SCANCODE_END};
    Hotkey left_{SDL_SCANCODE_DELETE};
    Hotkey right_{SDL_SCANCODE_PAGEDOWN};
    Hotkey up_{SDL_SCANCODE_PAGEUP};
    Hotkey down_{SDL_SCANCODE_INSERT};
    Hotkey reset_{SDL_SCANCODE_F5};
    std::optional<double> resetFrom_;  // when the recentering key went down, seconds
    double before_ = 0.0;              // seconds
    bool moving_ = false;
};

}  // namespace dtvr::stereo
