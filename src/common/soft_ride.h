// soft_ride.h - what a vehicle does to the view of who sits in it, softened: its turning, its tilt over the ground and
// its bounce. Pure code. Metres, radians and seconds.
#pragma once
#include <cmath>
#include <optional>
#include "common/soft_turn.h"
#include "common/steady_feet.h"

namespace dtvr {

// How a vehicle, or a camera on it, stands in a frame.
struct RideMotion {
    double height = 0.0;   // in the world
    double heading = 0.0;  // the way around does not matter; it may go around
    double pitch = 0.0;
    double roll = 0.0;
};

// How long each is trailed by, seconds, as SoftTurn's; 0 is the vehicle's own.
struct RideTimes {
    double height = 0.0;
    double heading = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
};

// The view of the driver as a head on a neck: it goes with the vehicle and leaves out its jolts.
class SoftRide {
  public:
    // The eyes are never farther than this above or below their place in the vehicle: the seat, the wheel and the
    // roof are close (a guess, to be tried).
    static constexpr double kMostOff = 0.06;

    // The motion to show in a frame, for the time it was made for. The first one, a jump and a pause are shown as they
    // are.
    RideMotion update(const RideMotion &vehicle, double seconds, const RideTimes &times) {
        return {.height = vehicle.height + bounce(vehicle.height, seconds, times.height),
                .heading = heading_.update(vehicle.heading, seconds, times.heading),
                .pitch = pitch_.update(vehicle.pitch, seconds, times.pitch),
                .roll = roll_.update(vehicle.roll, seconds, times.roll)};
    }

    // The next motion is shown as it is.
    void reset() {
        *this = {};
    }

  private:
    // How far the eyes are from their height in the vehicle. A steady climb is not trailed: only the jolts are left
    // out, so the eyes come back to their place on any slope.
    double bounce(double height, double seconds, double time) {
        const double moved = last_ ? height - *last_ : 0.0;
        const bool goesOn = last_ && time > 0.0 && seconds >= 0.0 && seconds <= SteadyFeet::kLongest &&
                            std::fabs(moved - height_.speed * seconds) <= SteadyFeet::kJump;
        last_ = height;
        if (!goesOn) {
            height_ = {};
            return 0.0;
        }
        if (seconds > 0.0) {
            constexpr double kHalf = 0.5;  // as SteadyFeet's sideways steps: evened out over about twice this
            height_.follow(moved, seconds, time * kHalf);
        } else {
            height_.off -= moved;
        }
        const double strain = height_.off / kMostOff;
        return height_.off / std::sqrt(1.0 + strain * strain);
    }

    std::optional<double> last_;  // the vehicle's height in the last frame
    PacedSpring height_;
    SoftTurn heading_;
    SoftTurn pitch_;
    SoftTurn roll_;
};

}  // namespace dtvr
