// ride_fall.h - whether the dirt bike or the snowmobile the player rides lies on its side. Laffer's DirtTownVR measured
// that the bike leans 55 degrees at most in a turn; past that and slow, it has fallen, and a view from the rider's
// eyes would be on the ground. Fast it may be in a jump, whose turns the view goes through. Pure code.
#pragma once
#include <numbers>
#include <optional>
#include "common/geometry.h"

namespace dtvr {

class RideFall {
  public:
    static constexpr double kFallen = 62.0 * std::numbers::pi / 180.0;  // radians from upright
    static constexpr double kUpAgain = 50.0 * std::numbers::pi / 180.0;
    static constexpr double kSlow = 1.5;     // metres a second
    static constexpr double kLasting = 0.3;  // seconds, before it counts as fallen

    // For each frame: the rider's place in the world, metres, the lean from upright, radians, and the seconds since the
    // frame before. Whether the bike lies on its side.
    bool update(const Vector3 &place, double lean, double seconds) {
        const Vector3 moved = last_ ? place - *last_ : Vector3{};
        last_ = place;
        if (fallen_) {
            fallen_ = lean > kUpAgain;
            return fallen_;
        }
        const bool lies = lean > kFallen && dot(moved, moved) < kSlow * kSlow * seconds * seconds;
        lying_ = lies ? lying_ + seconds : 0.0;
        fallen_ = lying_ > kLasting;
        return fallen_;
    }

    // Off the bike.
    void reset() {
        *this = {};
    }

  private:
    std::optional<Vector3> last_;
    double lying_ = 0.0;  // seconds
    bool fallen_ = false;
};

}  // namespace dtvr
