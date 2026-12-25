// input_hiding.h - the game's other readings of the player's input, beside its events, its keyboard's state and its
// gamepad's (src/mod/sdl_hooks.cpp): the mouse's state and motion, the keyboard's modifiers, joysticks such as wheels
// and pedals. While the mod's settings menu is open they tell the game the player does nothing.
#pragma once
#include "mod/sdl_table.h"

namespace dtvr {

// Replaces them in the game's table, below what is there. menuOpen: whether the menu is open, from any thread; one
// atomic load in each call while it is closed.
void installInputHiding(SdlTable &game, bool (*menuOpen)());

}  // namespace dtvr
