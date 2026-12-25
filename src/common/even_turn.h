// even_turn.h - the player's turning of the view, with the stick or the mouse, shown in even steps in the headset,
// always, for comfort (product owner, 2026-12-24). The game turns its camera by the time its clock says a frame took,
// and by whole counts of the mouse. When the headset's refreshes are missed, a frame is shown two or three refreshes
// after the last one, and where the headset is waited for after the game has moved its world, the game turns by the
// frame before's time: one refresh's turn is shown over two, then two refreshes' over one. The turning speed is learned
// from the game's steps, each over the time it was made for, and the view goes at that speed by the display time, a
// fixed moment behind the game, so a steady turn is even whatever refreshes are missed. Chosen by simulating it beside
// others, at a stick's 120 degrees a second with 3 frames in 10 late: the shown steps stray 0.03 degrees from even
// where the game's stray 0.64, and the view is 11 to 20 ms behind the game's (a critically damped spring of 50 ms: 0.04
// degrees and 42 ms). Pure code: nothing here knows the headset or the game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>

namespace dtvr {

// The times of one frame, seconds.
struct TurnFrame {
    double shown = 0.0;  // from the display time of the frame before to this frame's
    double game = 0.0;   // that the game's turn in this frame was made for: the same, or the frame before's (late)
    bool late = false;   // the game turned before the headset was waited for, so by the frame before's time
};

// Each frame's times, from the display times the headset predicts.
class TurnTimer {
  public:
    // At each frame drawn for the headset. displayNs: when it will be shown, nanoseconds, only the steps matter.
    // waitedAhead: the headset was waited for before the game moved its world for this frame, so its clock knew the
    // step. None for the first frame, and after a hitch or a pause, where the view is to be as the game has it.
    std::optional<TurnFrame> next(std::int64_t displayNs, bool waitedAhead) {
        constexpr double kSecondsPerNs = 1e-9;
        constexpr double kLongest = 0.1;  // seconds, as the Steady Game Clock's (SteadySteps::kMostStepNs)
        const std::optional<std::int64_t> last = std::exchange(lastNs_, displayNs);
        const double shown = last ? static_cast<double>(displayNs - *last) * kSecondsPerNs : 0.0;
        if (!(shown > 0.0) || shown > kLongest) {
            before_.reset();
            return std::nullopt;
        }
        const double before = std::exchange(before_, shown).value_or(shown);
        return TurnFrame{.shown = shown, .game = waitedAhead ? shown : before, .late = !waitedAhead};
    }

    // A frame the headset does not show.
    void reset() {
        lastNs_.reset();
        before_.reset();
    }

  private:
    std::optional<std::int64_t> lastNs_;
    std::optional<double> before_;  // the last frame's step, seconds
};

// One angle of the view, heading or elevation. Radians.
class EvenTurn {
  public:
    // The view is shown where the player's turn was this long before the frame's display time: longer than two
    // refreshes at 144 Hz, so that a frame shown a refresh late still has a turn of the game's to show. Seconds.
    static constexpr double kBehind = 0.020;
    // The turning speed is learned over this long: longer is more even with a mouse, and slower to start.
    static constexpr double kLearning = 0.080;
    // At this far off what was expected, as when a turn starts, it is learned twice as fast; more, faster still.
    static constexpr double kFarOff = 3.0 * std::numbers::pi / 180.0;
    // The view is never farther behind the game's than this, as in a flick of the mouse.
    static constexpr double kFarthest = 10.0 * std::numbers::pi / 180.0;
    // More than this in one frame is no turn of the player's: the game put the camera somewhere else.
    static constexpr double kJump = 40.0 * std::numbers::pi / 180.0;

    // The angle to show in a frame. angle: the game's, which may go around. Each frame the view goes towards the
    // game's angle and never past it, so it cannot swing back when the player stops. A jump is shown at once.
    double update(double angle, const TurnFrame &frame) {
        const double turned = last_ ? std::remainder(angle - *last_, 2.0 * std::numbers::pi) : 0.0;
        if (!last_ || std::fabs(turned) > kJump) {
            reset();
            last_ = angle;
            return angle;
        }
        last_ = angle;
        // From here on, everything is counted from the game's angle now.
        shown_ -= turned;
        const double expected = learned_ - turned + speed_ * frame.game;
        const double farOff = expected / kFarOff;
        const double kept = std::exp(-frame.game / kLearning * (1.0 + farOff * farOff));
        learned_ = expected * kept * kept;
        speed_ -= (1.0 - kept) * (1.0 - kept) * expected / frame.game;
        // The game's angle is the turn as it was a frame's step before the display time, or right at it.
        const double wanted = learned_ + speed_ * ((frame.late ? frame.shown : 0.0) - kBehind);
        const double from = std::clamp(shown_, -kFarthest, kFarthest);
        shown_ = std::clamp(wanted, std::min(from, 0.0), std::max(from, 0.0));
        return angle + shown_;
    }

    // The next angle is shown as it is.
    void reset() {
        last_.reset();
        shown_ = 0.0;
        learned_ = 0.0;
        speed_ = 0.0;
    }

  private:
    std::optional<double> last_;  // the game's angle in the last frame
    double shown_ = 0.0;          // the angle shown, from the game's
    double learned_ = 0.0;        // the player's turn as learned, from the game's angle
    double speed_ = 0.0;          // and its speed, radians a second
};

// Where a view looks, radians: heading positive to the right, elevation upwards.
struct ViewTurn {
    double heading = 0.0;
    double elevation = 0.0;
};

// Both angles of the view the player turns.
class EvenView {
  public:
    // The turn to show. frame: none flat or after a pause: the game's as it is.
    ViewTurn update(const ViewTurn &game, const std::optional<TurnFrame> &frame) {
        if (!frame) {
            reset();
            return game;
        }
        const ViewTurn shown{.heading = heading_.update(game.heading, *frame),
                             .elevation = elevation_.update(game.elevation, *frame)};
        behind_ = {.heading = game.heading - shown.heading, .elevation = game.elevation - shown.elevation};
        return shown;
    }

    // The player's view was put somewhere else: the next turn is shown as it is.
    void reset() {
        heading_.reset();
        elevation_.reset();
        behind_ = {};
    }

    // The game's turn less the one shown, in the last frame.
    const ViewTurn &behind() const {
        return behind_;
    }

  private:
    EvenTurn heading_;
    EvenTurn elevation_;
    ViewTurn behind_;
};

}  // namespace dtvr
