// input_hiding.h - the game's other readings of the player's input, beside its events, its keyboard's state and its
// gamepad's (src/mod/sdl_hooks.cpp): the mouse's state and motion, the keyboard's modifiers, joysticks such as wheels
// and pedals. While the mod's settings menu is open they tell the game the player does nothing; else only that a
// joystick's button is up while the player presses it with a held one for one of the mod's actions.
#pragma once
#include <cstdint>
#include "mod/sdl_table.h"

namespace dtvr {

// What decides it, called on the thread the game reads on.
struct InputHiding {
    bool (*menuOpen)() = nullptr;  // whether the menu is open: one atomic load
    // For a button that is down, whether the game must not see it; for a hat that is pushed, what the game sees of it.
    bool (*hidesButton)(const SDL_Joystick *joystick, int button) = nullptr;
    std::uint8_t (*hatForGame)(const SDL_Joystick *joystick, int hat, std::uint8_t value) = nullptr;
};

// Replaces them in the game's table, below what is there. While the menu is closed each costs one atomic load.
void installInputHiding(SdlTable &game, const InputHiding &hiding);

}  // namespace dtvr
