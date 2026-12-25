// turn_evenness.h - how even a turn is in the headset, for the log with the debug setting: the turning speed by the
// display time, frame against frame, as the game gives the turn and as it is shown.
#pragma once
#include <cmath>
#include <numbers>
#include <optional>

namespace dtvr {

class TurnEvenness {
  public:
    // A frame's headings, radians, which may go around: the game's and the one shown. shownAfter: the display time
    // since the last frame, seconds; none after a pause.
    void add(double game, double shown, std::optional<double> shownAfter) {
        const std::optional<Speeds> before = last_;
        last_.reset();
        if (at_ && shownAfter) {
            last_ =
                Speeds{.game = turned(at_->game, game) / *shownAfter, .shown = turned(at_->shown, shown) / *shownAfter};
        }
        at_ = Speeds{.game = game, .shown = shown};
        constexpr double kTurning = 10.0 * std::numbers::pi / 180.0;  // radians a second: slower is no turn to judge
        if (!before || !last_ || std::fabs(before->shown) < kTurning || std::fabs(last_->shown) < kTurning) {
            return;
        }
        gameChanges_ += squared(last_->game - before->game);
        shownChanges_ += squared(last_->shown - before->shown);
        speeds_ += squared(last_->shown);
        frames_++;
    }

    // Nothing turned in this frame, or another view: the next one has no frame before it.
    void pause() {
        at_.reset();
        last_.reset();
    }

    struct Report {
        int frames = 0;          // that turned
        double speed = 0.0;      // degrees a second
        double gamePart = 0.0;   // how much the speed changes from frame to frame, percent of it: the game's
        double shownPart = 0.0;  // and as shown
    };

    // Since the last report, when there were enough frames to judge.
    std::optional<Report> take() {
        constexpr int kLeastFrames = 30;
        constexpr double kPercent = 100.0;
        constexpr double kDegrees = 180.0 / std::numbers::pi;
        if (frames_ < kLeastFrames) {
            return std::nullopt;
        }
        const Report report{.frames = frames_,
                            .speed = std::sqrt(speeds_ / frames_) * kDegrees,
                            .gamePart = std::sqrt(gameChanges_ / speeds_) * kPercent,
                            .shownPart = std::sqrt(shownChanges_ / speeds_) * kPercent};
        frames_ = 0;
        gameChanges_ = 0.0;
        shownChanges_ = 0.0;
        speeds_ = 0.0;
        return report;
    }

  private:
    struct Speeds {
        double game = 0.0;
        double shown = 0.0;
    };

    static double turned(double from, double until) {
        return std::remainder(until - from, 2.0 * std::numbers::pi);
    }

    static double squared(double value) {
        return value * value;
    }

    std::optional<Speeds> at_;    // the last frame's headings
    std::optional<Speeds> last_;  // and its speeds, radians a second
    double gameChanges_ = 0.0;    // sums of squares
    double shownChanges_ = 0.0;
    double speeds_ = 0.0;
    int frames_ = 0;
};

}  // namespace dtvr
