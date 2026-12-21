// pad_buttons.cpp - the game's gamepad by its id, so a gamepad that is gone is never touched.
#include "mod/pad_buttons.h"
#include <bit>

namespace dtvr {

void PadButtons::seen(const SdlTable &sdl, SDL_Gamepad *gamepad) {
    if (gamepad != seen_) {
        seen_ = gamepad;
        id_ = gamepad != nullptr ? sdl.SDL_GetGamepadID(gamepad) : 0;
    }
}

std::uint32_t PadButtons::down(const SdlTable &sdl, std::uint32_t wanted) const {
    if (wanted == 0 || id_ == 0) {
        return 0;
    }
    SDL_Gamepad *gamepad = sdl.SDL_GetGamepadFromID(id_);  // nullptr once it is closed
    if (gamepad == nullptr) {
        return 0;
    }
    std::uint32_t down = 0;
    for (std::uint32_t left = wanted; left != 0; left &= left - 1) {
        const int button = std::countr_zero(left);
        if (sdl.SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(button))) {
            down |= 1U << static_cast<unsigned>(button);
        }
    }
    return down;
}

}  // namespace dtvr
