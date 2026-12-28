// steady_feet.h - the place under a view that goes with the player's figure, on foot or behind it: the feet without the
// shaking of the ground. The game's ground is made of blocks and the feet follow every edge of it at once, which is a
// jolt of the whole world in a headset. The height follows as a weight on a spring damped so that it does not swing
// past the feet: a kerb becomes a soft rise. The spring is stiffer the farther it trails, so that a steep slope or a
// fall is followed without a limit, where the view would jerk, and it stops at the feet, however far it came. Sideways
// only the unevenness is taken out: the walking speed is learned, so at a steady speed the view is right over the feet.
// Laffer's DirtTownVR showed that both are needed. Pure code: nothing here knows the headset or the game. Metres and
// seconds.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include "common/geometry.h"

namespace dtvr {

// What trails something that moves: a critically damped spring, solved exactly over each step, so it is the same
// whatever the frame rate, and stable however long the frame.
struct DampedSpring {
    double off = 0.0;    // from what it goes after, metres
    double speed = 0.0;  // of what is shown, metres a second
    double rate = 0.0;   // how stiff it was in the last frame, per second

    // Draws it in for a frame. time: a steady motion is trailed by the way made in this time, seconds. stiffer:
    // trailing by this much, the spring is twice as stiff; more, stiffer still, metres.
    void pull(double time, double stiffer, double seconds) {
        constexpr double kStiffest = 60.0;  // per second
        const double farOff = off / stiffer;
        const double wanted = std::min(2.0 / time * (1.0 + farOff * farOff), kStiffest);
        // Slackening as it comes near, it would arrive too fast and swing past: under the feet by 0.4 m after a fall
        // of 4 m, at 1.5 s. So it slackens no faster than its own swing dies out. Cutting its speed instead, as until
        // 1.2.2, was a jolt of its own: three times this one's over rough ground, at 0.25 s.
        constexpr double kSlackens = 0.25;
        rate = std::max(wanted, rate / (1.0 + kSlackens * rate * seconds));
        const double drawn = speed + rate * off;
        const double kept = std::exp(-rate * seconds);
        off = (off + drawn * seconds) * kept;
        speed = (speed - rate * drawn * seconds) * kept;
    }
};

// A place that goes at the speed learned from the steps made, older ones counting less: the steps are evened out, and a
// steady motion is not trailed.
struct PacedSpring {
    double off = 0.0;    // of the place shown from the one followed, metres
    double speed = 0.0;  // as learned, metres a second

    // moved: the step of the place followed, metres, made in so many seconds. time: how long the past counts, seconds.
    void follow(double moved, double seconds, double time) {
        const double expected = off - moved + speed * seconds;
        const double kept = std::exp(-seconds / time);
        off = expected * kept * kept;
        speed -= (1.0 - kept) * (1.0 - kept) * expected / seconds;
    }
};

class SteadyFeet {
  public:
    // Trailing the height by this much, metres, its spring is twice as stiff.
    static constexpr double kFarBehind = 0.40;
    // The sideways steps are evened out over the player's time, but at most this one, seconds: longer, a stop would
    // carry the view past the feet.
    static constexpr double kMostSideTime = 0.10;
    // Farther than this in one frame from where the last speed leads is no step: the game put the player somewhere
    // else.
    static constexpr double kJump = 1.2;
    // A pause longer than this is no frame: a menu, a hitch.
    static constexpr double kLongest = 0.5;

    // The place to show in a frame. feet: where the game has them, in the world, y up. seconds: since the last frame.
    // The first place, a jump and a pause are shown as they are.
    Vector3 update(const Vector3 &feet, double seconds) {
        const Vector3 moved = last_ ? feet - *last_ : Vector3{};
        const Vector3 jumped = moved - Vector3{east_.speed, 0.0, south_.speed} * seconds;
        if (!last_ || !(time_ > 0.0) || dot(jumped, jumped) > kJump * kJump || !(seconds >= 0.0) ||
            seconds > kLongest) {
            reset();
            last_ = feet;
            return feet;
        }
        if (seconds > 0.0) {
            height_.off -= moved.y;
            height_.pull(time_, kFarBehind, seconds);
            const double sideTime = std::min(time_, kMostSideTime) * 0.5;
            east_.follow(moved.x, seconds, sideTime);
            south_.follow(moved.z, seconds, sideTime);
        } else {  // the same moment again: the view stays where it is
            height_.off -= moved.y;
            east_.off -= moved.x;
            south_.off -= moved.z;
        }
        last_ = feet;
        return feet + Vector3{east_.off, height_.off, south_.off};
    }

    // How softly it follows, seconds: a slow climb is trailed by the way made in this time; 0 shows the feet as they
    // are.
    void setTime(double seconds) {
        time_ = seconds;
    }

    // The next place is shown as it is.
    void reset() {
        last_.reset();
        height_ = {};
        east_ = {};
        south_ = {};
    }

  private:
    std::optional<Vector3> last_;  // the feet in the last frame
    double time_ = 0.0;            // seconds
    DampedSpring height_;
    PacedSpring east_;  // the two axes of the ground plane
    PacedSpring south_;
};

}  // namespace dtvr
