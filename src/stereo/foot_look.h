// foot_look.h - the player's own tilt of the view in first person on foot, from the mouse and the right stick. Not from
// the game's camera: that one tilts by itself, rising over the ground behind the walker and looking down at it, and
// stops at its own limits (the product owner's test of 2026-12-21: the view tilted down with the back to a hill, and
// could not always look up).
#pragma once
#include <optional>

namespace dtvr::stereo {

class FootLook {
  public:
    // Radians a mouse count turns, until the game's own is learned: a common mouse at the game's default speed.
    static constexpr double kDefaultPerCount = 0.0015;

    // A frame. mouseRight, mouseDown: the mouse's counts since the last frame, right and down positive. stickDown: the
    // right stick, -1 to 1, down positive. gameYaw: the game's camera's heading, radians. seconds: since the last
    // frame. The tilt to add to the view, radians, up positive. The mouse tilts as much for a count as the game turns
    // its camera for a count sideways, learned while the mouse moves sideways only: the player's speed in the game.
    double tilt(double mouseRight, double mouseDown, double stickDown, double gameYaw, double seconds);

    // Signed radians for one axis, from mouse counts and a stick deflection in [-1, 1].
    double movement(double counts, double axis, double seconds) const;

    // Radians a mouse count turns, as learned so far.
    double perCount() const {
        return perCount_;
    }

  private:
    std::optional<double> yaw_;  // the game's camera's, in the last frame, radians
    double perCount_ = kDefaultPerCount;
};

}  // namespace dtvr::stereo
