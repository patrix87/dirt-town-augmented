// look_around.h - where the player looks in a cab with the mouse, a gamepad or the arrow keys, on top of the headset.
// The view turns as far as the game turns its own camera, so the player's sensitivity, inverted axes and the game's
// limits all count. But only while the player does it: a bending loader turns the game's camera by itself.
#pragma once
#include <optional>
#include "stereo/game_camera.h"
#include "stereo/look_input.h"

namespace dtvr::stereo {

class LookAround {
  public:
    // For each frame in a cab: the game's camera, and the view fixed to the seat. now: seconds.
    void update(const GameCamera &game, const GameCamera &seat, LookInput &input, double now);

    // Straight ahead again.
    void center() {
        yaw_ = 0.0;
        pitch_ = 0.0;
    }

    // Out of the cab.
    void leave() {
        center();
        headYaw_.reset();
    }

    // The camera turned as the player looks, in the same place.
    GameCamera turned(const GameCamera &camera) const;

  private:
    std::optional<double> headYaw_;  // of the game's camera against the seat in the last frame, radians
    double headPitch_ = 0.0;
    double yaw_ = 0.0;    // radians, positive to the right
    double pitch_ = 0.0;  // radians, positive upwards
};

}  // namespace dtvr::stereo
