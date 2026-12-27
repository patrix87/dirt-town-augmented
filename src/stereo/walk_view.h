// walk_view.h - first person on foot and on the dirt bike, which the game does not have: the view from the
// player's eyes.
// It looks where the game's camera does, to the side; up and down is for the player's own head, and as an option also
// for the mouse and the stick. The walk goes that way too, as the game steers it by its camera, or where the head
// looks, as an option (src/gamedata/walk_hook.h).
#pragma once
#include <optional>
#include "common/even_turn.h"
#include "common/geometry.h"
#include "common/soft_turn.h"
#include "common/steady_feet.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

class WalkView {
  public:
    // The walker's eyes above the feet, metres.
    static constexpr Vector3 kEyes{0.0, 1.65, 0.0};
    // The rider's, on the dirt bike or the snowmobile: from the place the game draws the rider at, in the rider's own
    // axes, as they lean with the bike. 1.30 m straight up, as in Laffer's DirtTownVR, was too low and much too near
    // the handlebars (product owner's test, 2026-12-27); this is a guess from those words, to be tried.
    static constexpr Vector3 kRiderEyes{0.0, 1.45, 0.30};

    // The camera to draw a frame with: at the walker's eyes when there is a walker, the game's own otherwise.
    // playerTilt: radians the player tilts the view up in this frame with the mouse and the stick (FootLook), used when
    // lookUpAndDown is on: the game's camera's own tilt is not, as it tilts by itself over the ground.
    // evenly: the frame's times to even out the player's turning by, heading and tilt; none: as the game has it.
    // seconds: that the walker's step in this frame was made for. The eyes go with the feet without the shaking of the
    // ground (SteadyFeet).
    GameCamera camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt = 0.0,
                      const std::optional<TurnFrame> &evenly = std::nullopt, double seconds = 0.0);

    // The same from the eyes of a rider: level all the same, and turned by the player as on foot, but in place with
    // the bike, not steadied: the bike's parts are right before the eyes, and against them the least trailing shakes.
    // rider: where the game draws the rider in this frame.
    GameCamera ride(const GameCamera &game, const Pose &rider, double playerTilt = 0.0,
                    const std::optional<TurnFrame> &evenly = std::nullopt, double seconds = 0.0);

    // How softly the view goes after the feet and the player's turns (strengthOf in src/common/settings.h): 1 is
    // normal, 0 not at all.
    void setSmoothing(double movement, double turning) {
        feet_.setStrength(movement);
        turning_ = turning;
    }

    // Whether the last view was from a rider's eyes.
    bool rides() const {
        return rides_;
    }

    // How far the player's turning is ahead of the view shown in the last frame, radians.
    const ViewTurn &behind() const {
        return behind_;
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
        heading_.reset();
        elevation_.reset();
        behind_ = {};
    }

    // The walker or the rider in the last frame, where the game draws it: not where the view has its feet.
    const std::optional<Pose> &walker() const {
        return walker_;
    }

  private:
    GameCamera look(const GameCamera &game, double playerTilt, const std::optional<TurnFrame> &evenly, double seconds);

    std::optional<Pose> walker_;
    bool rides_ = false;
    Vector3 offset_;
    bool looksUp_ = false;
    double pitch_ = 0.0;  // the player's tilt of the view, radians, up positive
    EvenView even_;       // the turn in even steps, then softly
    double turning_ = 0.0;
    SoftTurn heading_;
    SoftTurn elevation_;
    ViewTurn behind_;
    SteadyFeet feet_;  // the place shown
};

}  // namespace dtvr::stereo
