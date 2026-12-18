// sdl_hooks.h - the SDL functions the mod replaces in the game's table, to follow the game's graphics.
#pragma once
#include "mod/sdl_table.h"

namespace dtvr {

// Replaces them in the game's table, already filled by the real SDL of this version.
void installSdlHooks(SdlTable &game, int sdlVersion);

}  // namespace dtvr
