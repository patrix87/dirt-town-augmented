// pad_buttons.h - the buttons of the gamepad the game plays with, for the mod's actions.
// On the game's render thread, which reads the gamepad too (src/mod/sdl_hooks.cpp).
#pragma once
#include <cstdint>
#include "mod/sdl_table.h"

namespace dtvr {

class PadButtons {
  public:
    // The game reads this gamepad: the mod reads the same one.
    void seen(const SdlTable &sdl, SDL_Gamepad *gamepad);

    // Which of these buttons (a bit for each of SDL's numbers) are down on it now; none without a gamepad.
    std::uint32_t down(const SdlTable &sdl, std::uint32_t wanted) const;

    // The gamepad the game reads, as SDL's events name it; 0: none yet.
    SDL_JoystickID id() const {
        return id_;
    }

  private:
    SDL_Gamepad *seen_ = nullptr;  // only compared: the pointer may be gone
    SDL_JoystickID id_ = 0;
};

}  // namespace dtvr
