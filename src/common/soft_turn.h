// soft_turn.h - the turn of a view going softly after the game's: the player's turning with the mouse and the stick,
// and what the game turns by itself. Never the player's own head, which would make one sick at once. Pure code: nothing
// here knows the headset or the game. Radians and seconds.
#pragma once
#include <cmath>
#include <numbers>
#include <optional>
#include "common/steady_feet.h"

namespace dtvr {

// One angle, as on the fluid head of a camera's tripod (product owner, 2026-12-27: "smoothing should feel like
// viscosity, like on camera gear"): a turn starts softly, trails by the same time at every speed and ends softly, never
// past the game's angle. The drag is the same for a slow turn and a quick one: until 1.2.2 the view caught up quicker
// the farther it trailed, and a hand on the mouse felt that as acceleration. So too a turn that goes over from one
// angle into another, as the camera behind the player does at level, goes on evenly, and a slanted one stays straight.
class SoftTurn {
  public:
    // More than this in one frame is no turn: the game put the camera somewhere else.
    static constexpr double kJump = 40.0 * std::numbers::pi / 180.0;

    // The angle to show in a frame. game: the game's, which may go around. seconds: that it was made for. time: a
    // steady turn is trailed by the way made in this time, seconds; 0 is the game's own. The first angle, a jump and a
    // pause are shown as they are. Solved exactly for a turn that is even over the frame, so it is the same at every
    // frame rate, and when frames are late.
    double update(double game, double seconds, double time) {
        const double turned = last_ ? std::remainder(game - *last_, 2.0 * std::numbers::pi) : 0.0;
        if (!last_ || !(time > 0.0) || std::fabs(turned) > kJump || !(seconds >= 0.0) ||
            seconds > SteadyFeet::kLongest) {
            reset();
            last_ = game;
            return game;
        }
        last_ = game;
        if (seconds > 0.0) {
            const double turning = turned / seconds;  // the game's speed, radians a second
            const double rate = 2.0 / time;
            const double trailing = -time * turning;  // where the spring settles behind a turn of that speed
            const double from = off_ - trailing;
            const double speed = speed_ - turning;
            const double drawn = (speed + rate * from) * seconds;
            const double kept = std::exp(-rate * seconds);
            off_ = trailing + (from + drawn) * kept;
            speed_ = turning + (speed - rate * drawn) * kept;
        } else {  // the same moment again: the view stays where it is
            off_ -= turned;
        }
        return game + off_;
    }

    // The next angle is shown as it is.
    void reset() {
        last_.reset();
        off_ = 0.0;
        speed_ = 0.0;
    }

  private:
    std::optional<double> last_;  // the game's angle in the last frame
    double off_ = 0.0;            // of the angle shown from the game's
    double speed_ = 0.0;          // of the angle shown, radians a second
};

}  // namespace dtvr
