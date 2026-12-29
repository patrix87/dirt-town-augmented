// walk_view.cpp - the camera at the walker's eyes.
#include "stereo/walk_view.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace dtvr::stereo {
namespace {

// The turn of a bike without its lean, climb and dip: its heading.
Rotation headingOnly(const Rotation &turn) {
    constexpr double kUpsideDown = 1e-6;  // no heading then
    const double about = std::hypot(turn.w, turn.y);
    if (about < kUpsideDown) {
        return {};
    }
    return {.x = 0.0, .y = turn.y / about, .z = 0.0, .w = turn.w / about};
}

// A lean in the bike's own heading, as an angle to the right and one ahead, radians: together the axis it leans about
// and how far. And back.
RideMotion tiltOf(const Rotation &lean) {
    constexpr double kUpright = 1e-9;
    const double half = std::hypot(lean.x, lean.z);
    if (half < kUpright) {
        return {};
    }
    const double angle = std::remainder(2.0 * std::atan2(half, lean.w), 2.0 * std::numbers::pi);
    return {.pitch = angle * lean.x / half, .roll = angle * lean.z / half};
}

Rotation leanOf(const RideMotion &tilt) {
    constexpr double kUpright = 1e-9;
    const double angle = std::hypot(tilt.pitch, tilt.roll);
    if (angle < kUpright) {
        return {};
    }
    const double share = std::sin(angle * 0.5) / angle;
    return {.x = tilt.pitch * share, .y = 0.0, .z = tilt.roll * share, .w = std::cos(angle * 0.5)};
}

}  // namespace

GameCamera WalkView::camera(const GameCamera &game, const std::optional<Pose> &walker, double playerTilt,
                            const std::optional<TurnFrame> &evenly, double seconds) {
    walker_ = walker;
    if (std::exchange(rides_, false)) {
        level();  // off the bike the view is the game's camera's: a cut, no swing from where the rider looked
    }
    softRide_.reset();
    if (!walker) {
        level();
        feet_.reset();
        crouched_ = 0.0;
        crouch_ = {};
        return game;
    }
    GameCamera eyes = look(game, playerTilt, evenly, seconds);
    // The eyes stay above the walker, turned with the heading only: turned with the tilt too, they swung forward and
    // back around the feet as the player looked up and down (product owner's test, 2026-12-22).
    const Vector3 place =
        feet_.update(walker->place, seconds) + rotate(aboutUp(-static_cast<double>(eyes.yaw)), kEyes + offset_);
    eyes.position = {place.x, place.y - lowered(seconds), place.z, game.position[3]};
    return eyes;
}

GameCamera WalkView::ride(const GameCamera &game, const RiderNow &now, double playerTilt,
                          const std::optional<TurnFrame> &evenly, double seconds) {
    constexpr double kCircle = 2.0 * std::numbers::pi;
    constexpr double kMostlyOver = 0.5;  // the cosine of half of 120 degrees from upright
    walker_ = now.rider;
    const bool gotOn = !std::exchange(rides_, true);
    if (gotOn) {
        level();  // on the bike the view looks ahead: a cut, no swing from where the walker looked
    }
    feet_.reset();
    crouched_ = 0.0;
    crouch_ = {};
    const Rotation ahead = headingOnly(now.rider.turn);
    followBike(-2.0 * std::atan2(ahead.y, ahead.w), std::hypot(now.rider.turn.w, now.rider.turn.y) < kMostlyOver,
               {.gotOn = gotOn, .level = now.level});
    aside_ = std::remainder(aside_ + now.turn, kCircle);
    GameCamera turned = game;
    turned.yaw = static_cast<float>(std::remainder((bikeDamped_ ? followed_ : 0.0) + aside_, kCircle));
    GameCamera eyes = look(turned, playerTilt, evenly, seconds);
    eyes.yaw = static_cast<float>(std::remainder(bikeYaw_ + aside_ - behind_.heading, kCircle));
    RideMotion bike = tiltOf(inverse(ahead) * now.rider.turn);
    bike.height = now.rider.place.y;
    const RideMotion shown =
        softRide_.update(bike, seconds, {.height = movement_, .pitch = movement_, .roll = movement_});
    if (!now.level) {
        turnTo(eyes, ahead * leanOf(shown) * inverse(ahead) * turnOf(eyes));
    }
    const Vector3 place = now.rider.place + rotate(now.rider.turn, kRiderEyes[now.mode] + offset_) +
                          Vector3{0.0, shown.height - bike.height, 0.0};
    eyes.position = {place.x, place.y, place.z, game.position[3]};
    return eyes;
}

// The bike's heading in a frame, for the view. As the bike goes over in a flip, its heading turns right round within a
// few degrees. A level view keeps the last one there, of this ride. A view that turns over with the bike needs the very
// heading its lean is taken from; that turning round is no turn to go softly after, so it is left out of followed_.
void WalkView::followBike(double yaw, bool over, const RideStart &start) {
    constexpr double kCircle = 2.0 * std::numbers::pi;
    const bool wasOver = std::exchange(over_, over);
    if (start.gotOn) {
        bikeYaw_ = yaw;
        followed_ = yaw;
    } else if (start.level) {
        bikeYaw_ = over ? bikeYaw_ : yaw;
        followed_ = bikeYaw_;
    } else {
        const double turned = std::remainder(yaw - std::exchange(bikeYaw_, yaw), kCircle);
        followed_ = std::remainder(followed_ + (over || wasOver ? 0.0 : turned), kCircle);
    }
}

// How much lower the eyes are in a frame as the player crouches, metres.
double WalkView::lowered(double seconds) {
    constexpr double kNeverStiffer = 100.0;  // metres: the whole way alike
    const double wanted = crouches_ ? kCrouched : 0.0;
    crouch_.off -= wanted - crouched_;
    crouched_ = wanted;
    if (seconds > 0.0) {
        crouch_.pull(kCrouching, kNeverStiffer, seconds);
    }
    return wanted + crouch_.off;
}

// Where the eyes look: level, to the side as the camera given, up and down as the player tilts them.
GameCamera WalkView::look(const GameCamera &game, double playerTilt, const std::optional<TurnFrame> &evenly,
                          double seconds) {
    constexpr float kNear = 0.1f;       // metres; the game's 0.3 would cut open what the player stands at
    constexpr double kMostPitch = 1.4;  // radians, 80 degrees up or down
    pitch_ = looksUp_ ? std::clamp(pitch_ + playerTilt, -kMostPitch, kMostPitch) : 0.0;
    GameCamera eyes = game;
    const ViewTurn even = even_.update({.heading = game.yaw, .elevation = pitch_}, evenly);
    const ViewTurn shown{.heading = heading_.update(even.heading, seconds, turning_),
                         .elevation = elevation_.update(even.elevation, seconds, turning_)};
    behind_ = {.heading = game.yaw - shown.heading, .elevation = pitch_ - shown.elevation};
    eyes.yaw = static_cast<float>(shown.heading);
    eyes.pitch = static_cast<float>(shown.elevation);
    eyes.roll = 0.0f;
    eyes.nearM = kNear;
    return eyes;
}

}  // namespace dtvr::stereo
