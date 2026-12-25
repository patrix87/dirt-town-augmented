// walk_view.h - first person on foot, which the game does not have: the view from the walker's eyes.
// It looks where the game's camera does, to the side; up and down is for the player's own head, and as an option also
// for the mouse and the stick. The walk goes that way too, as the game steers it by its camera, or where the head
// looks, as an option (src/gamedata/walk_hook.h).
#pragma once
#include <optional>
#include "common/even_turn.h"
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

class WalkView {
  public:
    // The walker's eyes above the feet, metres.
    static constexpr Vector3 kEyes{0.0, 1.65, 0.0};

    // The camera to draw a frame with: at the walker's eyes when there is a walker, the game's own otherwise.
    // playerTilt: radians the player tilts the view up in this frame with the mouse and the stick (FootLook), used when
    // lookUpAndDown is on: the game's camera's own tilt is not, as it tilts by itself over the ground.
    // evenly: the frame's times to even out the player's turning by, heading and tilt; none: as the game has it.
    GameCamera camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt = 0.0,
                      const std::optional<TurnFrame> &evenly = std::nullopt);

    // How far the player's turning is ahead of the view shown in the last frame, radians.
    const ViewTurn &behind() const {
        return even_.behind();
    }

    // Moves the view from the eyes: x right, y up, -z ahead, metres.
    void setOffset(const Vector3 &offset) {
        offset_ = offset;
    }

    // Whether the mouse and the stick tilt the view up and down too, from level when the walk began or since level().
    void lookUpAndDown(bool looks) {
        looksUp_ = looks;
    }

    // The view level again.
    void level() {
        pitch_ = 0.0;
        even_.reset();
    }

    // The walker in the last frame.
    const std::optional<Pose> &walker() const {
        return walker_;
    }

  private:
    std::optional<Pose> walker_;
    Vector3 offset_;
    bool looksUp_ = false;
    double pitch_ = 0.0;  // the player's tilt of the view, radians, up positive
    EvenView even_;       // the turn shown
};

}  // namespace dtvr::stereo
