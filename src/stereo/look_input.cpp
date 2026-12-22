// look_input.cpp - telling the player's looking around from what else the same stick does.
#include "stereo/look_input.h"
#include <cmath>
#include <utility>

namespace dtvr::stereo {

void LookInput::Reading::read(double value) {
    if (!fresh_ || std::fabs(value) > std::fabs(value_)) {
        value_ = value;
    }
    fresh_ = true;
}

// Whether the stick looks around or works a control, such as the bucket: when it is up or down, the camera tilts with
// the player. A machine also tilts the cab camera by itself, as that lags behind when the machine pitches on rough
// ground or on its bucket, and follows the bucket. But that is less: at most 3.3 degrees in a quarter of a second,
// and 1.7 with the bucket, when a player's was 9 in half of the cases (recorded in the large loader, 2026-12-16).
// Returns the tilt to take back.
double LookInput::followStick(double down, double pitch, double tilted, double now) {
    constexpr double kPushed = 0.6;      // of the stick's way, where the game's camera turns fast
    constexpr double kWhile = 0.25;      // seconds
    constexpr double kPlayers = 0.065;   // radians over that while, 3.7 degrees
    constexpr double kNearTheEnd = 1.0;  // radians; the game's camera stops a little further up and down
    if (std::fabs(down) < kPushed || std::fabs(pitch) > kNearTheEnd) {
        pushedAt_.reset();
        return 0.0;
    }
    if (!pushedAt_) {
        pushedAt_ = now;
        tiltedSince_ = 0.0;
    }
    tiltedSince_ += tilted;
    const bool players = std::fabs(tiltedSince_) > kPlayers;
    if (!players && now - *pushedAt_ < kWhile) {
        return 0.0;
    }
    const double takeBack = stickLooks_ && !players ? tiltedSince_ : 0.0;
    stickLooks_ = players;
    pushedAt_ = now;
    tiltedSince_ = 0.0;
    return takeBack;
}

LookInput::Looking LookInput::update(double pitch, double tilted, double now) {
    constexpr double kTouched = 0.1;   // of the stick's way
    constexpr double kShare = 0.25;    // of the other direction: less is a hand that is not quite steady
    constexpr double kLasting = 0.15;  // seconds; the game's camera comes to rest a little after the player does
    const auto meant = [](double value, double other, double least) {
        return std::fabs(value) > least && std::fabs(value) >= std::fabs(other) * kShare;
    };
    const double right = stickRight_.take();
    const double down = stickDown_.take();
    const double mouseRight = std::exchange(mouseRight_, 0.0);
    const double mouseDown = std::exchange(mouseDown_, 0.0);
    bool turns = sideButtons_.take() != 0.0 || meant(mouseRight, mouseDown, 0.0);
    bool tilts = upDownButtons_.take() != 0.0 || meant(mouseDown, mouseRight, 0.0);
    // The mouse and the buttons tilt the camera too.
    const double takeBack = tilts ? 0.0 : followStick(down, pitch, tilted, now);
    turns = turns || (stickLooks_ && meant(right, down, kTouched));
    tilts = tilts || (stickLooks_ && meant(down, right, kTouched));
    const auto lasts = [now](std::optional<double> &since, bool does) {
        if (does) {
            since = now;
        }
        return since && now - *since <= kLasting;
    };
    if (takeBack != 0.0) {
        tiltedAt_.reset();
    }
    return {.turns = lasts(turnedAt_, turns), .tilts = lasts(tiltedAt_, tilts), .takeBack = takeBack};
}

bool LookInput::looksAhead() {
    const bool isIn = leftStick_.take() != 0.0;
    return !std::exchange(leftStickWasIn_, isIn) && isIn;
}

void LookInput::still() {
    stickRight_.drop();
    stickDown_.drop();
    sideButtons_.drop();
    upDownButtons_.drop();
    mouseRight_ = 0.0;
    mouseDown_ = 0.0;
    foot_ = {};
}

void LookInput::restart() {
    pushedAt_.reset();
    turnedAt_.reset();
    tiltedAt_.reset();
    stickLooks_ = true;
}

}  // namespace dtvr::stereo
