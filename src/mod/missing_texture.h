// missing_texture.h - an empty texture in the place of one the game draws with though it does not exist.
// The game's interface may bind no texture at all, as in a crash while its menu with the map opened (2026-12-28), and
// SDL reads through the null pointer.
#pragma once
#include <string>
#include "mod/sdl_table.h"

namespace dtvr {

// Hooks the game's binding of textures for pixel shaders, below every other hook of the mod: what the game binds, what
// the mod repeats of it into another pass and what it plays again for the other eye all come through here. played: how
// the game is played now, for the one line in the log; called on the thread that binds. Any thread; for each texture
// bound one comparison, no lock and no copy.
void installMissingTextureGuard(SdlTable &game, std::string (*played)());

// Makes the empty texture, 1 x 1 and transparent, with commands of its own: as the game's device is made, on the render
// thread, before anything draws. Where it cannot be made, a call without a texture is left out.
void makeEmptyTexture(SDL_GPUDevice *device);

// Before the device goes.
void releaseEmptyTexture(SDL_GPUDevice *device);

}  // namespace dtvr
