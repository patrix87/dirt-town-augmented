// walk_view.h - first person on foot, which the game does not have: the view from the walker's eyes.
// It looks where the game's camera does, to the side; up and down is for the player's own head, and as an option also
// for the mouse and the stick. The walk goes that way too, as the game steers it by its camera.
#pragma once
#include <optional>
#include "common/geometry.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

class WalkView {
  public:
    // The walker's eyes above the feet, metres.
    static constexpr Vector3 kEyes{0.0, 1.65, 0.0};

    // The camera to draw a frame with: at the walker's eyes when there is a walker, the game's own otherwise.
    GameCamera camera(const GameCamera &game, const std::optional<Pose> &walker);

    // Moves the view from the eyes: x right, y up, -z ahead, metres.
    void setOffset(const Vector3 &offset) {
        offset_ = offset;
    }

    // Whether the mouse and the stick tilt the view up and down too: then it tilts as far as the game's camera has from
    // where it was when the walk began, or since level() (the game's camera behind the walker always looks down).
    void lookUpAndDown(bool looks) {
        looksUp_ = looks;
    }

    // The game's camera's tilt now is level, from the next frame.
    void level() {
        levelPitch_.reset();
    }

    // The walker in the last frame.
    const std::optional<Pose> &walker() const {
        return walker_;
    }

  private:
    std::optional<Pose> walker_;
    Vector3 offset_;
    bool looksUp_ = false;
    std::optional<float> levelPitch_;  // the game's camera's, radians
};

}  // namespace dtvr::stereo
