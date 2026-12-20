// hotkey.h - a press of one of the mod's actions, and whether the game's window has the keyboard.
// The game is known to use F1, F8 (debug dump) and F9 (record), and Steam F12 (screenshot) and Shift+Tab (2026-12-16):
// the mod's keys stay clear of those (src/common/keys.h).
#pragma once
#include <utility>

namespace dtvr {

// Whether keys go to the game now: its window is in front. Calls Windows: for a key the mod presses, not every frame.
bool gameHasKeyboard();

// Once for each time an action goes down. To be asked every frame, with whether it is down (src/common/mod_input.h).
class Hotkey {
  public:
    bool pressed(bool down) {
        return !std::exchange(held_, down) && down;
    }

  private:
    bool held_ = false;
};

}  // namespace dtvr
