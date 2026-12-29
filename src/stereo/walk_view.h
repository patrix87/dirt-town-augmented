// walk_view.h - first person on foot and on the dirt bike, which the game does not have: the view from the
// player's eyes.
// On foot it looks where the game's camera does, to the side; up and down is for the player's own head, and as an
// option also for the mouse and the stick. The walk goes that way too, as the game steers it by its camera, or where
// the head looks, as an option (src/gamedata/walk_hook.h). On a bike it looks ahead of the bike, and from there where
// the player turns it: the game's camera may turn with the bike by itself, or not, as its own setting has it.
#pragma once
#include <optional>
#include "common/even_turn.h"
#include "common/geometry.h"
#include "common/play_mode.h"
#include "common/soft_ride.h"
#include "common/soft_turn.h"
#include "common/steady_feet.h"
#include "stereo/game_camera.h"

namespace dtvr::stereo {

// A rider on the dirt bike or the snowmobile, in a frame.
struct RiderNow {
    Pose rider;                    // where the game draws the rider
    PlayMode mode = PlayMode::vr;  // played now: where the eyes are by default
    bool level = true;             // the view stays level; else it leans, climbs and dips with the bike
    double turn = 0.0;  // that the player turns the view from the bike in this frame, radians, positive right
};

class WalkView {
  public:
    // The walker's eyes above the feet, metres.
    static constexpr Vector3 kEyes{0.0, 1.65, 0.0};
    // The rider's, on the dirt bike or the snowmobile: from the place the game draws the rider at, in the rider's own
    // axes, as they lean with the bike. Where the product owner moved them to in each mode (2026-12-27), but to the
    // side: on the monitor lower and farther back, for the handlebars to be in the picture, as no head looks down.
    static constexpr PerMode<Vector3> kRiderEyes{{0.0, 1.69, 0.21}, {0.0, 1.38, 0.48}};
    // How much lower the walker's eyes are while the player crouches, metres: half the walker's height (product owner,
    // 2026-12-27: "like 2.5 to 3ft lower"), to look and hook the chain under a machine.
    static constexpr double kCrouched = 0.85;
    // And the time of the spring that lowers them, seconds: nearly down after half a second, at 3 m/s at most.
    static constexpr double kCrouching = 0.2;

    // The camera to draw a frame with: at the walker's eyes when there is a walker, the game's own otherwise.
    // playerTilt: radians the player tilts the view up in this frame with the mouse and the stick (FootLook), used when
    // lookUpAndDown is on: the game's camera's own tilt is not, as it tilts by itself over the ground.
    // evenly: the frame's times to even out the player's turning by, heading and tilt; none: as the game has it.
    // seconds: that the walker's step in this frame was made for. The eyes go with the feet without the shaking of the
    // ground (SteadyFeet).
    GameCamera camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt = 0.0,
                      const std::optional<TurnFrame> &evenly = std::nullopt, double seconds = 0.0);

    // The same from the eyes of a rider: in place with the bike and turned with it in the very frame, as its parts are
    // right before the eyes: only its jolts up and down and, when the view leans with it, its lean are softened. The
    // bike's turning to the side and the player's own from there are evened out and damped together, as the game
    // camera's on foot. Getting on, the view looks ahead at once. Of game's angles nothing is used.
    GameCamera ride(const GameCamera &game, const RiderNow &now, double playerTilt = 0.0,
                    const std::optional<TurnFrame> &evenly = std::nullopt, double seconds = 0.0);

    // How softly the view goes after the feet and the player's turns: seconds that it trails by (SteadyFeet, SoftTurn),
    // 0 not at all.
    void setSmoothing(double movement, double turning) {
        feet_.setTime(movement);
        movement_ = movement;
        turning_ = turning;
    }

    // Whether the player holds the key to crouch: on foot the eyes go down, and up again when they let it go.
    void crouch(bool crouches) {
        crouches_ = crouches;
    }

    // TEMPORARY, to compare in the headset: whether the bike's turning is damped as the player's is, or followed in the
    // very frame. Returns whether it is damped from now on.
    bool switchBikeDamping() {
        bikeDamped_ = !bikeDamped_;
        even_.reset();  // what the view goes after is another angle: no swing to it
        heading_.reset();
        return bikeDamped_;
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

    // The view level again, and on a bike straight ahead: at once, nothing of the last turn goes on.
    void level() {
        aside_ = 0.0;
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
    struct RideStart {
        bool gotOn = false;  // the first frame of this ride
        bool level = true;   // as RiderNow's
    };

    void followBike(double yaw, bool over, const RideStart &start);
    double lowered(double seconds);
    GameCamera look(const GameCamera &game, double playerTilt, const std::optional<TurnFrame> &evenly, double seconds);

    std::optional<Pose> walker_;
    bool rides_ = false;
    Vector3 offset_;
    bool looksUp_ = false;
    double aside_ = 0.0;      // the player's turn of the view from the bike's heading, radians, positive right
    double bikeYaw_ = 0.0;    // the bike's heading, as a camera's yaw: radians, positive right, 0 along -z
    double followed_ = 0.0;   // and as the view goes after it
    bool bikeDamped_ = true;  // TEMPORARY (switchBikeDamping)
    bool over_ = false;       // the bike was mostly upside down in the last frame
    double pitch_ = 0.0;      // the player's tilt of the view, radians, up positive
    EvenView even_;           // the turn in even steps, then softly
    double movement_ = 0.0;   // seconds
    double turning_ = 0.0;
    SoftRide softRide_;  // the bike's motion
    bool crouches_ = false;
    double crouched_ = 0.0;  // how far down the player wants the eyes, metres
    DampedSpring crouch_;    // and how the eyes go there
    SoftTurn heading_;
    SoftTurn elevation_;
    ViewTurn behind_;
    SteadyFeet feet_;  // the place shown
};

}  // namespace dtvr::stereo
