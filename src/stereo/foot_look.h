// foot_look.h - the player's own turning of the view in first person, from the mouse and the right stick, where it
// cannot be the game's camera's: up and down on foot, and every way on the dirt bike. That camera tilts by itself,
// rising over the ground behind the walker and looking down at it, and stops at its own limits (the product owner's
// test of 2026-12-21: the view tilted down with the back to a hill, and could not always look up); behind a bike it
// turns by itself too, or not, as the game's setting "Camera turns with the machine" has it.
#pragma once
#include <optional>

namespace dtvr::stereo {

class FootLook {
  public:
    // Radians a mouse count turns, until the game's own is learned: a common mouse at the game's default speed.
    static constexpr double kDefaultPerCount = 0.0015;

    // Each frame in which only the player turns the game's camera: how far it turns for a count of the mouse sideways,
    // the player's speed in the game, learned while the mouse moves sideways only, and not from its jumps, as it looks
    // behind. mouseRight, mouseDown: the counts since the last frame, right and down positive. gameYaw: that camera's
    // heading, radians.
    void learn(double mouseRight, double mouseDown, double gameYaw);

    // The game's camera may turn by itself now, as behind a bike: nothing is learned from this frame, nor from the turn
    // up to the next one.
    void pause() {
        yaw_.reset();
    }

    // How far the player turns the view along one axis in a frame, radians. counts: the mouse's since the last frame.
    // stick: -1 to 1. Positive the same way as those two. seconds: that the frame was made for.
    double turn(double counts, double stick, double seconds) const;

    // Radians a mouse count turns, as learned so far.
    double perCount() const {
        return perCount_;
    }

  private:
    std::optional<double> yaw_;  // the game's camera's, in the last frame, radians
    double perCount_ = kDefaultPerCount;
};

}  // namespace dtvr::stereo
