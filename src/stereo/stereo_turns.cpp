// stereo_turns.cpp - StereoView's part for the player's turning of the view: the times it is evened out by, and with
// the debug setting what the frames' table and the log say of it.
#include <algorithm>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>
#include "common/even_turn.h"
#include "common/performance_stats.h"
#include "common/turn_evenness.h"
#include "gamedata/step_hook.h"
#include "mod/log.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {
namespace {

constexpr double kDegrees = 180.0 / std::numbers::pi;

void reportEvenness(std::string_view what, TurnEvenness &evenness) {
    if (const std::optional<TurnEvenness::Report> report = evenness.take()) {
        log::info(
            "turning, {}: its speed by the display time changes by {:.1f} % from frame to frame as the game gives "
            "it, {:.1f} % as shown, over {} frames at {:.0f} degrees a second",
            what, report->gamePart, report->shownPart, report->frames, report->speed);
    }
}

}  // namespace

// At each frame drawn for the headset: how long after the last one it is shown, by the headset's display time, or by
// the clock where there is none. A few subtractions.
void StereoView::timeTurn() {
    const std::int64_t shownAt =
        headset_.shownAt().value_or(static_cast<std::int64_t>(sdl_.SDL_GetTicksNS()));  // the same clock each time
    turnFrame_ = turnTimer_.next(shownAt, waitedAhead_);
}

// Flat, nothing is evened out: a monitor shows each frame as it comes, and the player's hand feels any delay.
void StereoView::leaveTurnTimes() {
    turnTimer_.reset();
    turnFrame_.reset();
}

// With the debug setting, at each frame's end: what the game's steps of its world took in it, for the table of frames.
void StereoView::noteSteps() {
    const gamedata::StepTimes steps = gamedata::takeStepTimes();
    times_.setSteps({.ended = steps.seconds,
                     .begun = steps.firsts,
                     .firstMs = steps.first,
                     .secondMs = steps.second,
                     .betweenMs = steps.between});
    if (steps.otherThread && !std::exchange(stepsElsewhere_, true)) {
        log::write("debug: the game makes steps of its world on more than one thread: their times in the table of "
                   "frames are not the render thread's alone");
    }
}

// With the debug setting, at each frame drawn for the headset: the headings of the view and of the machine's seat for
// the table of frames, and how evenly they turn for the log. camera: what the eyes were placed from.
void StereoView::noteTurn(const GameCamera &camera) {
    const std::optional<double> shownAfter = turnFrame_ ? std::optional(turnFrame_->shown) : std::nullopt;
    const bool onFoot = walkView_.walker().has_value();
    const double behind =
        viewIsFixed_ ? look_.behind().heading : (onFoot ? walkView_.behind().heading : 0.0);  // radians
    const double shown = camera.yaw;
    const std::optional<double> seat =
        seatView_.seat() ? std::optional(headingOf(seatView_.seat()->turn)) : std::nullopt;
    constexpr double kMsPerNs = 1e-6;
    times_.setTurn({.displayMs = static_cast<double>(headset_.displayTimeNs()) * kMsPerNs,
                    .gameHeading = (shown + behind) * kDegrees,
                    .shownHeading = shown * kDegrees,
                    .seatHeading = seat ? std::optional(*seat * kDegrees) : std::nullopt});
    if (onFoot && !viewIsFixed_) {
        footTurns_.add(shown + behind, shown, shownAfter);
    } else {
        footTurns_.pause();
    }
    if (viewIsFixed_) {
        const double looking = look_.shown().heading;  // from the seat
        lookTurns_.add(looking + behind, looking, shownAfter);
    } else {
        lookTurns_.pause();
    }
    if (seat) {
        seatTurns_.add(*seat, *seat, shownAfter);
    } else {
        seatTurns_.pause();
    }
}

// With the log's other lines of the debug setting, every ten seconds, for what turned since.
void StereoView::reportTurns() {
    reportEvenness("on foot", footTurns_);
    reportEvenness("looking around in the cab", lookTurns_);
    reportEvenness("the machine itself, which is not evened out", seatTurns_);
}

}  // namespace dtvr::stereo
