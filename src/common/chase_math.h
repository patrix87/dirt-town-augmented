// chase_math.h - the game's camera behind the player, as the game works it out, and what is steady of it. The game
// turns an arm around a point at the player, which follows the feet over every edge of the ground, then raises the
// camera out of the ground and over what hides the player from it, and tilts it to look at the player from there. The
// arm and the player's turns are the game's; the point's height and the raise are what the mod steadies. The sums are
// those of the game's code (docs/game-memory.md, "The camera behind the player"). Pure code. Metres, radians.
#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include "common/geometry.h"
#include "common/steady_feet.h"

namespace dtvr {

// What the game keeps of its camera behind the player in a frame. Places are in the world, y up.
struct ChaseView {
    Vector3 pivot;               // the point the camera turns around
    Vector3 lookAt;              // the point it looks at
    double yaw = 0.0;            // positive to the right; 0 looks along -z
    double elevation = 0.0;      // of the camera seen from the pivot, positive when it is above
    double distance = 0.0;       // from the pivot
    double raise = 0.0;          // straight up from there, out of the ground and over what hides the player
    double lookUp = 0.0;         // more tilt upwards, when the player looks up past the lowest elevation
    bool behindMachine = false;  // not behind the walker or a rider: the tilt is worked out more simply
};

// Where the camera is before it is raised.
inline Vector3 chasePlace(const ChaseView &view) {
    const double level = view.distance * std::cos(view.elevation);
    return view.pivot +
           Vector3{-std::sin(view.yaw) * level, view.distance * std::sin(view.elevation), std::cos(view.yaw) * level};
}

// The camera's tilt, upwards positive, with that much raise.
inline double chasePitch(const ChaseView &view, double raise) {
    constexpr double kMost = 1.5;
    const Vector3 toLookAt = view.lookAt - chasePlace(view);
    const double ahead = toLookAt.x * std::sin(view.yaw) - toLookAt.z * std::cos(view.yaw);
    const double raised = std::clamp(std::atan2(toLookAt.y - raise, ahead), -kMost, kMost);
    if (view.behindMachine) {
        return std::min(raised + view.lookUp, kMost);
    }
    const double unraised = std::clamp(std::atan2(toLookAt.y, ahead), -kMost, kMost);
    return std::clamp(std::min(raised + std::max(unraised, 0.0), unraised) + view.lookUp, -kMost, kMost);
}

// Whether the camera the game draws with is that view: the check that the game still works its camera out so, and that
// it is this camera now, not one in a cab, in a menu or of another kind.
inline bool isCameraOf(const ChaseView &view, const Vector3 &place, double yaw, double pitch) {
    constexpr double kSamePlace = 0.01;  // metres; the game's arm is in floats
    constexpr double kSameTurn = 0.002;  // radians
    const Vector3 apart = chasePlace(view) + Vector3{0.0, view.raise, 0.0} - place;
    return dot(apart, apart) < kSamePlace * kSamePlace &&
           std::fabs(std::remainder(yaw - view.yaw, 2.0 * std::numbers::pi)) < kSameTurn &&
           std::fabs(pitch - chasePitch(view, view.raise)) < kSameTurn;
}

// The raise without its unrest: the game works it out anew from the blocks of the ground in each frame. It goes
// after the game's softly, and not at all for small changes.
class CalmRaise {
  public:
    // The game's may be this much more before the camera rises, and this much less before it sinks, metres.
    static constexpr double kMore = 0.03;
    static constexpr double kLess = 0.30;
    // Where the game needs no raise, what is left goes this slowly, metres a second: too slow to feel.
    static constexpr double kBack = 0.10;

    // The raise to show in a frame. The first one, and after a pause, is the game's.
    // strength: how softly, 1 as below; 0 shows the game's.
    double update(double game, double seconds, double strength = 1.0) {
        if (!started_ || !(strength > 0.0) || !(seconds >= 0.0) || seconds > SteadyFeet::kLongest) {
            started_ = true;
            wanted_ = game;
            raise_ = {.off = game, .speed = 0.0};
            return game;
        }
        wanted_ = std::clamp(wanted_, std::max(game - kMore, 0.0), game + kLess);
        if (game <= 0.0) {
            wanted_ = std::max(wanted_ - kBack * seconds, 0.0);
        }
        raise_.off -= wanted_;
        raise_.pull(kTime * strength, kFarOff, seconds);
        raise_.off += wanted_;
        return raise_.off;
    }

    // The next one is shown as it is.
    void reset() {
        started_ = false;
    }

  private:
    // Stiff soon: backing up a bank of 30 degrees at a walk it trails by 0.19 m, inside what chase_view.cpp allows, so
    // the game's steps do not show through.
    static constexpr double kTime = 0.3;     // seconds, as SteadyFeet::kHeightTime
    static constexpr double kFarOff = 0.12;  // metres, as SteadyFeet::kFarBehind

    bool started_ = false;
    double wanted_ = 0.0;
    DampedSpring raise_;
};

}  // namespace dtvr
