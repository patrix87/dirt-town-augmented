// seat_view.cpp - the camera above the seat.
#include "stereo/seat_view.h"

namespace dtvr::stereo {

GameCamera SeatView::camera(const GameCamera &game, const std::optional<Pose> &seat,
                            const std::optional<Vector3> &known, double now) {
    if (!seat) {
        seat_.reset();
        boardedAt_.reset();
        settled_ = false;
        return game;
    }
    seat_ = seat;
    if (!boardedAt_) {
        boardedAt_ = now;
        // In a kind of machine the player was in before, the eyes are where they were then. The driver's head is not,
        // by a centimetre or two, and more when the player had turned it.
        settled_ = known.has_value();
        eyes_ = known.value_or(eyes_);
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
