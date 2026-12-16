// sdl_hooks.h - the SDL functions the mod replaces in the game's table, to follow the game's graphics.
#pragma once

namespace dtvr {

// Replaces them in the game's table (kSdlTableBytes long), already filled by the real SDL of this version.
void installSdlHooks(void *table, int sdlVersion);

}  // namespace dtvr
