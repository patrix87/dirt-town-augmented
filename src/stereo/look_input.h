// look_input.h - whether the player is looking around with the mouse, a gamepad or the arrow keys.
// The game's camera also moves by itself: a bending loader turns it, the ground tilts it. The view only follows what
// the player does.
#pragma once
#include <cmath>
#include <optional>
#include <utility>

namespace dtvr::stereo {

class LookInput {
  public:
    // Whether the player turns the view to the side, and tilts it up or down.
    struct Looking {
        bool turns = false;
        bool tilts = false;
        // Radians of tilt that were followed in the last moments and were not the player's after all.
        double takeBack = 0.0;
    };

    // The mouse has moved to look around, by SDL's counts; buttonHeld: with a mouse button down.
    void mouseMoved(double right, double down, bool buttonHeld) {
        if (!buttonHeld) {  // in a cab a held button works a control with the mouse
            mouseRight_ += std::fabs(right);
            mouseDown_ += std::fabs(down);
        }
        mouse_.mouseRight += right;  // on foot the player paints and digs while looking around
        mouse_.mouseDown += down;
    }

    // The right stick, as the game reads it: -1 to 1, right and down are positive. Of several gamepads, the one that is
    // used counts, here and below.
    void stickRight(double value) {
        stickRight_.read(value);
        footRight_.read(value);
    }

    void stickDown(double value) {
        stickDown_.read(value);
        footDown_.read(value);
    }

    // Whether one of the buttons the game looks around with is down: the d-pad, as in an excavator, or an arrow key.
    void sideButton(bool down) {
        sideButtons_.read(down ? 1.0 : 0.0);
    }

    // The arrow keys to the side, each frame.
    void sideArrows(bool left, bool right) {
        arrows_ = (right ? 1.0 : 0.0) - (left ? 1.0 : 0.0);
        sideButton(left || right);
    }

    void upDownButton(bool down) {
        upDownButtons_.read(down ? 1.0 : 0.0);
    }

    // For each frame. pitch: how far up the game's camera looks, and tilted: the change since the last frame, radians.
    // now: seconds.
    Looking update(double pitch, double tilted, double now);

    // Whether the right stick looks around, as far as the game's camera tells: the game can give it to a control.
    bool stickLooks() const {
        return stickLooks_;
    }

    // On foot and on a bike: the mouse's counts since the last frame, which way, and the right stick now. The d-pad is
    // not in it: the game looks around with it in an excavator only, unless the player binds it (its default bindings).
    struct Foot {
        double mouseRight = 0.0;  // counts, right positive
        double mouseDown = 0.0;   // counts, down positive
        double stickRight = 0.0;  // -1 to 1, right positive; an arrow key is the stick all the way
        double stickDown = 0.0;   // -1 to 1, down positive
    };

    // In each frame, so that nothing is saved up. seconds: since the last frame.
    Foot takeFoot(double seconds) {
        const Foot mouse = std::exchange(mouse_, {});
        const double right = footRight_.takeRecent(seconds);
        return {.mouseRight = mouse.mouseRight,
                .mouseDown = mouse.mouseDown,
                .stickRight = arrows_ != 0.0 ? arrows_ : right,
                .stickDown = footDown_.takeRecent(seconds)};
    }

    // The game's action wheel is open: what the mouse, the right stick, the d-pad and the arrow keys did since the
    // last frame moved on the wheel, and was no looking around. Before update and takeFoot, in each frame it is open.
    void still();

    // Another camera: what the stick does there is not known yet.
    void restart();

  private:
    // The farthest the game has read something in a frame, until it reads it again.
    class Reading {
      public:
        void read(double value);

        // The value in this frame, which ends with it.
        double take() {
            fresh_ = false;
            return value_;
        }

        // The same for what turns the view by itself: nothing once the game has not read it for a moment, as when the
        // gamepad is gone with its stick pushed. seconds: since the last frame.
        double takeRecent(double seconds) {
            constexpr double kLasting = 0.1;  // seconds; the game may read it less often than it draws
            unread_ = fresh_ ? 0.0 : unread_ + seconds;
            return unread_ <= kLasting ? take() : 0.0;
        }

        // Not the player's looking around: as if it had read nothing.
        void drop() {
            fresh_ = false;
            value_ = 0.0;
        }

      private:
        double value_ = 0.0;
        double unread_ = 0.0;  // seconds since it was read, for takeRecent
        bool fresh_ = false;   // read in this frame
    };

    double followStick(double down, double pitch, double tilted, double now);

    Reading stickRight_;
    Reading stickDown_;
    Reading sideButtons_;
    Reading upDownButtons_;
    Reading footRight_;  // the stick once more, taken by takeFoot
    Reading footDown_;
    double arrows_ = 0.0;             // -1 left, 1 right
    std::optional<double> turnedAt_;  // when the player last did, seconds
    std::optional<double> tiltedAt_;
    std::optional<double> pushedAt_;  // since when the stick is up or down and watched
    double tiltedSince_ = 0.0;        // the camera, radians
    double mouseRight_ = 0.0;         // counts since the last frame, whichever way
    double mouseDown_ = 0.0;
    Foot mouse_;  // and which way, without the stick
    bool stickLooks_ = true;
};

}  // namespace dtvr::stereo
