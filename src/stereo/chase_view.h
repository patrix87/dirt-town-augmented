// chase_view.h - the camera behind the player in the headset, locked to the character: the game's arm from the player,
// turned by the player as in the game, without the ground's shaking and with a calm raise over what is in the way
// (src/common/chase_math.h).
#pragma once
#include <optional>
#include "common/chase_math.h"
#include "common/soft_turn.h"
#include "common/steady_feet.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

class ChaseSteadier {
  public:
    // The camera to draw a frame with. view: how the game worked its camera out; without it, or when that is not the
    // game's camera now (isCameraOf), the camera is the game's own. seconds: that the player's step in this frame was
    // made for.
    GameCamera camera(const GameCamera &game, const std::optional<ChaseView> &view, double seconds);

    // How softly the camera goes after the character, and how softly the player turns it around the character:
    // seconds that it trails by (SteadyFeet, SoftTurn), 0 not at all.
    void setSmoothing(double movement, double turning) {
        movement_ = movement;
        turning_ = turning;
        feet_.setTime(movement);
    }

    // The next camera is the game's.
    void reset() {
        feet_.reset();
        raise_.reset();
        yaw_.reset();
        elevation_.reset();
        lookUp_.reset();
        steadies_ = false;
        wait_ = 0.0;
    }

    // Whether the last camera was steadied.
    bool steadies() const {
        return steadies_;
    }

  private:
    SteadyFeet feet_;
    CalmRaise raise_;
    SoftTurn yaw_;
    SoftTurn elevation_;
    SoftTurn lookUp_;
    double movement_ = 0.0;  // seconds
    double turning_ = 0.0;
    double ground_ = 0.0;  // the height the game last raised its camera to (raiseFor)
    bool steadies_ = false;
    double wait_ = 0.0;  // seconds, before the camera is steadied again
};

}  // namespace dtvr::stereo
