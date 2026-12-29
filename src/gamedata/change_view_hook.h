// change_view_hook.h - a press of the game's own control "Change view", whatever key or button the player gave it.
// The game does an action for a press with one function, also for this one: in a machine it changes between its cab and
// its chase view, and on foot nothing. A hook on it notes the press for the mod, which has a view on foot, and the game
// goes on as it would. All on the game's render thread: its play screen reads the input and runs the renderer in the
// same function.
#pragma once

namespace dtvr::gamedata {

// Once, before the game plays: finds the function and hooks it. Where that fails the log says so, once, and there is
// never a press.
void hookChangeView();

// For each frame: whether the player pressed it since the last call.
bool takeChangeView();

}  // namespace dtvr::gamedata
