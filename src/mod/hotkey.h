// hotkey.h - a key of the mod on the keyboard.
// The game is known to use F1, F8 (debug dump) and F9 (record), and Steam F12 (screenshot) and Shift+Tab (2026-12-16):
// the mod's keys stay clear of those.
#pragma once
#include <SDL3/SDL_scancode.h>

namespace dtvr {

// Whether keys go to the game now: its window is in front. Calls Windows: for a key the mod presses, not every frame.
bool gameHasKeyboard();

class Hotkey {
  public:
    explicit Hotkey(SDL_Scancode key) : key_(key) {}

    // keys: SDL's keyboard state of this frame (SDL_GetKeyboardState), which the game's window fills: nothing is down
    // while another window is in front. No call to Windows, as the state is there already.

    // Once for each time it is pushed down. To be asked every frame.
    bool pressed(const bool *keys);

    // Whether it is down.
    bool down(const bool *keys) const;

  private:
    SDL_Scancode key_;
    bool held_ = false;
};

}  // namespace dtvr
