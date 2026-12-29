// look_around.h - where the player looks in a cab with the mouse, a gamepad or the arrow keys, on top of the headset.
// The view turns as far as the game turns its own camera, so the player's sensitivity, inverted axes and the game's
// limits all count. But only while the player does it: a bending loader turns the game's camera by itself.
#pragma once
#include <cmath>
#include <numbers>
#include <optional>
#include "common/even_turn.h"
#include "common/soft_turn.h"
#include "stereo/game_camera.h"
#include "stereo/look_input.h"

namespace dtvr::stereo {

class LookAround {
  public:
    // For each frame in a cab: the game's camera, and the view fixed to the seat. now: seconds. evenly: the frame's
    // times to even out the player's looking around by, against the seat, whose own turn stays as it is; none: as the
    // game has it. Then its damping, setDamping. A jump of the game's camera, as it looks behind while the player holds
    // its control for that and ahead again, is no looking around.
    void update(const GameCamera &game, const GameCamera &seat, LookInput &input, double now,
                const std::optional<TurnFrame> &evenly = std::nullopt);

    // How long the view trails the player's looking around in this frame, and the time the frame was made for, seconds
    // (SoftTurn).
    void setDamping(double time, double seconds) {
        damping_ = time;
        seconds_ = seconds;
    }

    // Straight ahead again, and the game's camera from here on: where it jumps to as it centres its view too, or as the
    // player gets into another cab, is no looking around.
    void center() {
        headYaw_.reset();
        yaw_ = 0.0;
        pitch_ = 0.0;
        shown_ = {};
        even_.reset();
        softYaw_.reset();
        softPitch_.reset();
    }

    // The camera turned as the player looks, in the same place.
    GameCamera turned(const GameCamera &camera) const;

    // Where the view looks from the seat, and how far the player's looking is ahead of it, in the last frame; radians.
    const ViewTurn &shown() const {
        return shown_;
    }

    ViewTurn behind() const {
        return {.heading = std::remainder(yaw_ - shown_.heading, 2.0 * std::numbers::pi),
                .elevation = pitch_ - shown_.elevation};
    }

  private:
    std::optional<double> headYaw_;  // of the game's camera against the seat in the last frame, radians
    double headPitch_ = 0.0;
    double yaw_ = 0.0;    // radians, positive to the right
    double pitch_ = 0.0;  // radians, positive upwards
    ViewTurn shown_;      // the two as shown
    EvenView even_;
    double damping_ = 0.0;  // seconds
    double seconds_ = 0.0;
    SoftTurn softYaw_;
    SoftTurn softPitch_;
};

}  // namespace dtvr::stereo
