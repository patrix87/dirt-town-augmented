// image_redirect.h - one of the game's images replaced by one of the mod's in the game's SDL calls, for a while.
// The game draws the eye drawn first straight into the mod's image with it, which saves copying it out of the game's.
#pragma once
#include "mod/sdl_table.h"

namespace dtvr::stereo {

// Hooks every SDL call that names a texture to draw into, read or copy. Once, before the game draws.
void installImageRedirect(SdlTable &game);

// From now on, the SDL calls of this thread get `into` wherever they name `from`: all of them, so that what the game
// draws and reads is one image. `into` is made like `from`, and both stay alive meanwhile. On the game's render thread.
void redirectImage(const SDL_GPUTexture *from, SDL_GPUTexture *into);

// The game's calls get the textures they name again. On the game's render thread.
void endImageRedirect();

}  // namespace dtvr::stereo
