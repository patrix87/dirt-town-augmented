// look_input.h - whether the player is looking around with the mouse, a gamepad or the arrow keys.
// The game's camera also moves by itself: a bending loader turns it, the ground tilts it. The view only follows what
// the player does.
#pragma once
#include <cmath>
#include <optional>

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
        foot_.mouseRight += right;  // on foot the player paints and digs while looking around
        foot_.mouseDown += down;
    }

    // The right stick, as the game reads it: -1 to 1, right and down are positive. Of several gamepads, the one that is
    // used counts, here and below.
    void stickRight(double value) {
        stickRight_.read(value);
    }

    void stickDown(double value) {
        stickDown_.read(value);
        foot_.stickDown = value;
    }

    // Whether one of the buttons the game looks around with is down: the d-pad, as in an excavator, or an arrow key.
    void sideButton(bool down) {
        sideButtons_.read(down ? 1.0 : 0.0);
    }

    void upDownButton(bool down) {
        upDownButtons_.read(down ? 1.0 : 0.0);
    }

    // Whether the left stick is pushed in: the game's button to look ahead again.
    void leftStickIn(bool down) {
        leftStick_.read(down ? 1.0 : 0.0);
    }

    // For each frame. pitch: how far up the game's camera looks, and tilted: the change since the last frame, radians.
    // now: seconds.
    Looking update(double pitch, double tilted, double now);

    // Whether the left stick was pushed in, once for each time. To be asked every frame.
    bool looksAhead();

    // Whether the right stick looks around, as far as the game's camera tells: the game can give it to a control.
    bool stickLooks() const {
        return stickLooks_;
    }

    // On foot, each frame: the mouse's counts since the last frame, which way, and the right stick now.
    struct Foot {
        double mouseRight = 0.0;  // counts, right positive
        double mouseDown = 0.0;   // counts, down positive
        double stickDown = 0.0;   // -1 to 1, down positive
    };

    Foot takeFoot() {
        const Foot foot = foot_;
        foot_.mouseRight = 0.0;
        foot_.mouseDown = 0.0;
        return foot;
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

        // Not the player's looking around: as if it had read nothing.
        void drop() {
            fresh_ = false;
            value_ = 0.0;
        }

      private:
        double value_ = 0.0;
        bool fresh_ = false;  // read in this frame
    };

    double followStick(double down, double pitch, double tilted, double now);

    Reading stickRight_;
    Reading stickDown_;
    Reading sideButtons_;
    Reading upDownButtons_;
    Reading leftStick_;
    std::optional<double> turnedAt_;  // when the player last did, seconds
    std::optional<double> tiltedAt_;
    std::optional<double> pushedAt_;  // since when the stick is up or down and watched
    double tiltedSince_ = 0.0;        // the camera, radians
    double mouseRight_ = 0.0;         // counts since the last frame, whichever way
    double mouseDown_ = 0.0;
    Foot foot_;
    bool stickLooks_ = true;
    bool leftStickWasIn_ = false;
};

}  // namespace dtvr::stereo
