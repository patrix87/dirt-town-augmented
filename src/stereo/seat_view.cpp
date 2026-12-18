// seat_view.cpp - the camera above the seat.
#include "stereo/seat_view.h"

namespace dtvr::stereo {

namespace {

// Whether the seat is where it was: the machine stood still. Parked, a seat moved 0.0 mm (recorded 2026-12-16).
bool stillThere(const Pose &before, const Pose &now) {
    constexpr double kPlace = 0.01;  // metres
    constexpr double kTurn = 0.01;   // of a unit vector, half a degree
    const Vector3 apart = now.place - before.place;
    const Vector3 turned = rotate(now.turn, kForward) - rotate(before.turn, kForward);
    return dot(apart, apart) < kPlace * kPlace && dot(turned, turned) < kTurn * kTurn;
}

}  // namespace

GameCamera SeatView::camera(const GameCamera &game, const std::optional<Pose> &seat, double now) {
    if (!seat) {
        if (settled_ && seat_) {
            left_ = seat_;
        }
        seat_.reset();
        boardedAt_.reset();
        settled_ = false;
        offset_ = {};
        return game;
    }
    seat_ = seat;
    if (!boardedAt_) {
        boardedAt_ = now;
        // Back in the cab of a machine that stood still, as after a look from outside: the eyes are where they were.
        // The driver's head is not, by a centimetre or two, and more when the player had turned it.
        settled_ = left_ && stillThere(*left_, *seat);
        left_.reset();
    }
    // The height above the seat is the game's, as it differs between machines: 0.9 to 1.6 m. It is taken from the
    // driver on getting in, who looks straight ahead then. In the first frames the game's camera is up to 7 cm from
    // where it then stays (recorded 2026-12-16; it was right after 3 frames at 144 per second).
    constexpr double kSettling = 0.1;  // seconds
    if (!settled_) {
        settled_ = now - *boardedAt_ > kSettling;
    }
    if (!settled_) {
        eyes_ = rotate(inverse(seat->turn), placeOf(game) - seat->place);
    }
    const Vector3 place = seat->place + rotate(seat->turn, eyes_ + offset_);
    GameCamera fixed = game;
    fixed.position = {place.x, place.y, place.z, game.position[3]};
    turnTo(fixed, seat->turn);
    return fixed;
}

}  // namespace dtvr::stereo
