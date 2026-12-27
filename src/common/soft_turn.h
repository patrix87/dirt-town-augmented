// soft_turn.h - the turn of a view going softly after the game's: the player's turning with the mouse and the stick,
// and what the game turns by itself. Never the player's own head, which would make one sick at once. Pure code: nothing
// here knows the headset or the game. Radians and seconds.
#pragma once
#include <cmath>
#include <numbers>
#include <optional>
#include "common/steady_feet.h"

namespace dtvr {

// One angle, on a spring damped so that it does not swing past the game's.
class SoftTurn {
  public:
    // At the normal strength a steady turn is trailed by the way made in this time, seconds.
    static constexpr double kTime = 0.10;
    // Trailing by this much, the spring is twice as stiff: a quick turn is not left far behind.
    static constexpr double kFarBehind = 15.0 * std::numbers::pi / 180.0;
    // More than this in one frame is no turn: the game put the camera somewhere else.
    static constexpr double kJump = 40.0 * std::numbers::pi / 180.0;

    // The angle to show in a frame. game: the game's, which may go around. seconds: that it was made for. strength: 1
    // is normal, 0 the game's own. The first angle, a jump and a pause are shown as they are.
    double update(double game, double seconds, double strength) {
        const double turned = last_ ? std::remainder(game - *last_, 2.0 * std::numbers::pi) : 0.0;
        if (!last_ || !(strength > 0.0) || std::fabs(turned) > kJump || !(seconds >= 0.0) ||
            seconds > SteadyFeet::kLongest) {
            spring_ = {};
            last_ = game;
            return game;
        }
        last_ = game;
        spring_.off -= turned;
        if (seconds > 0.0) {
            spring_.pull(kTime * strength, kFarBehind, seconds);
        }
        return game + spring_.off;
    }

    // The next angle is shown as it is.
    void reset() {
        last_.reset();
        spring_ = {};
    }

  private:
    std::optional<double> last_;  // the game's angle in the last frame
    DampedSpring spring_;         // radians
};

}  // namespace dtvr
