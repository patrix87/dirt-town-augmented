// shadow_hook.h - the game's sharp shadow map around the player instead of ahead of where they look.
// The game's renderer works out each of its shadow maps' matrices with one function, from the map's middle and width;
// what it draws into the map, and what its shaders find in it, all follow from that matrix. A hook on the function
// changes the sharp map's middle and width (src/common/shadow_fit.h). Three calls in a run of the renderer.
#pragma once
#include "common/shadow_fit.h"

namespace dtvr::gamedata {

// Once, before the game plays: finds the function in the game's code and hooks it. False when it is not found, or
// cannot be hooked, with the reason in the log: the shadows then stay the game's.
bool hookShadows();

// What is wanted of the maps the game works out from now on. On the thread the game's renderer runs on, around each of
// its runs; the game's own way outside of them.
void wantShadows(const ShadowWish &wish);

}  // namespace dtvr::gamedata
