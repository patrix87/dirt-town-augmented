// look_behind.h - the game's own control "Look behind", told apart as the game does: held, it turns the view back, and
// a tap, let go sooner than the game's limit, centres it. Which of the two the game is told of. Pure code, for the hook
// on the reading (src/gamedata/look_behind_hook.cpp) and the tests.
#pragma once
#include <cstdint>
#include <utility>

namespace dtvr::gamedata {

// How the player plays as the game asks.
struct LookBehindNow {
    double seconds = 0.0;    // of a clock that never goes back
    bool inHeadset = false;  // played in VR
    bool menuOpen = false;   // the mod's own: nothing pressed then is meant for the game
};

// In the headset the view never turns back: it would turn the world around the player's head. So the game is told
// nothing while the control is held, and a tap once it is let go, as one frame's press: the game centres its camera in
// the frame after that, and the mod's view with it. On the desktop the game is told what the player does. The time is
// a clock's and not the frames' sum: nothing asks while the game shows a menu or loads, and a control let go
// meanwhile was held for that long, so it is no late tap.
class TapOrHold {
  public:
    // limit: the game's, seconds.
    explicit TapOrHold(double limit = 0.0) : limit_(limit) {}

    // Once a frame, as the game asks. down: the control. What the game is told.
    bool read(bool down, const LookBehindNow &now) {
        const Press before = std::exchange(press_, down ? press_ : Press::none);
        if (before == Press::told) {  // the game asked since: it centres its camera now
            tapped_ = true;
            press_ = Press::none;  // down again already is the next press, from the next frame on
            return false;
        }
        if (!down) {
            const bool tap =
                before == Press::held && inHeadset_ == now.inHeadset && !now.menuOpen && now.seconds - since_ < limit_;
            press_ = tap && now.inHeadset ? Press::told : Press::none;
            tapped_ = tapped_ || (tap && !now.inHeadset);
            return press_ == Press::told;
        }
        if (before == Press::none) {
            press_ = Press::held;
            since_ = now.seconds;
            inHeadset_ = now.inHeadset;
        }
        if (inHeadset_ != now.inHeadset || now.menuOpen) {
            press_ = Press::over;
        }
        return !now.inHeadset && (press_ == Press::held || !inHeadset_);
    }

    // Whether the game centred its camera since the last call.
    bool takeTap() {
        return std::exchange(tapped_, false);
    }

  private:
    enum class Press : std::uint8_t {
        none,
        held,
        over,  // still down, and no tap any more: the headset was put on or taken off, or the mod's menu opened
        told,  // let go, and the game was told of a tap
    };

    double limit_;
    double since_ = 0.0;      // when it went down, seconds
    bool inHeadset_ = false;  // as it went down
    Press press_ = Press::none;
    bool tapped_ = false;
};

}  // namespace dtvr::gamedata
