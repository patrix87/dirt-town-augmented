// look_behind_hook.h - the game's own control "Look behind", whatever key or button the player gave it: a tap of it
// recenters the mod's view too.
// The play screen asks one function whether a control is down, once in each frame for this one. A hook on that function
// notes the taps (src/gamedata/look_behind.h) and passes every answer on. All on the game's render thread: its play
// screen reads the input and runs the renderer in the same function.
#pragma once

namespace dtvr::gamedata {

// Once, before the game plays: finds the function and hooks it. Where that fails the log says so, once, and there is
// never a tap.
void hookLookBehind();

// For each frame, as the renderer runs: whether the game centred its camera since the last call. It does so before it
// draws, so a view recentered then cuts once, with the game's.
bool takeLookBehindTap();

}  // namespace dtvr::gamedata
