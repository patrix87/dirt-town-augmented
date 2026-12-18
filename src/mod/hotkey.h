// hotkey.h - a key of the mod on the keyboard.
// The game is known to use F1, F8 (debug dump) and F9 (record), and Steam F12 (screenshot) and Shift+Tab (2026-12-16):
// the mod's keys stay clear of those.
#pragma once

namespace dtvr {

// Whether keys go to the game now: its window is in front.
bool gameHasKeyboard();

class Hotkey {
  public:
    // A Windows virtual key code.
    explicit Hotkey(int key) : key_(key) {}

    // Once for each time it is pushed down while the game has the keyboard. To be asked every frame.
    bool pressed();

    // Whether it is down while the game has the keyboard.
    bool down() const;

  private:
    int key_;
    bool held_ = false;
};

}  // namespace dtvr
