// look_behind_hook.h - the game's own control "Look behind", whatever key or button the player gave it: a tap of it
// recenters the mod's view too, and in the headset holding it no longer turns the view back.
// The play screen asks one function whether a control is down, once in each frame for this one. A hook on that function
// answers for this control as src/gamedata/look_behind.h has it. All on the game's render thread: its play screen reads
// the input and runs the renderer in the same function.
#pragma once

namespace dtvr::gamedata {

// Once, before the game plays: finds the function and hooks it. Where that fails the log says so, once, the control is
// the game's alone, and there is never a tap.
void hookLookBehind();

// For each frame: how the player plays now, and whether the mod's menu is open.
void lookBehindPlayed(bool inHeadset, bool menuOpen);

// For each frame, as the renderer runs: whether the game centred its camera since the last call. It does so before it
// draws, so a view recentered then cuts once, with the game's.
bool takeLookBehindTap();

}  // namespace dtvr::gamedata
