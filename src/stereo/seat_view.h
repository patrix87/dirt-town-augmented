// seat_view.h - a view from a fixed place above the driver's seat, that looks where the seat does.
// The game's own cab camera is on the driver's head, which the mouse turns and slides, and which breathes. Some
// machines also turn it towards their tool. None of that moves this view.
#pragma once
#include <optional>
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

class SeatView {
  public:
    // The camera to draw a frame with. seat: in that frame, when the player is in a cab with a driver; without it, the
    // camera is the game's own. known: where the driver's eyes were in this kind of machine before, in the seat's axes;
    // then the view is there from the first frame. now: seconds.
    GameCamera camera(const GameCamera &game, const std::optional<Pose> &seat, const std::optional<Vector3> &known,
                      double now);

    // Where the driver's eyes are in this cab, in the seat's axes, once that is settled.
    std::optional<Vector3> eyes() const {
        return settled_ ? std::optional(eyes_) : std::nullopt;
    }

    // Moves the view from there, in the seat's axes: x right, y up, -z ahead, metres. Kept until it is set again, so it
    // can be set before the player is at the seat.
    void setOffset(const Vector3 &offset) {
        offset_ = offset;
    }

    // The seat in the last frame, when the camera was on it.
    const std::optional<Pose> &seat() const {
        return seat_;
    }

    // Whether the last camera was on the seat.
    bool isFixed() const {
        return boardedAt_.has_value();
    }

  private:
    std::optional<Pose> seat_;
    std::optional<double> boardedAt_;  // when the player got into this cab
    Vector3 eyes_;                     // the driver's, in the seat's axes
    Vector3 offset_;                   // of the view from there
    bool settled_ = false;
};

}  // namespace dtvr::stereo
