// image_redirect.h - one of the game's images, or several, replaced by the mod's in the game's SDL calls, for a while.
// The game draws the eye drawn first straight into the mod's image with it, which saves copying it out of the game's,
// the Streamer View's whole picture into images of the window's size, and its shadow maps into a larger one.
#pragma once
#include <span>
#include "mod/sdl_table.h"

namespace dtvr::stereo {

// Hooks every SDL call that names a texture to draw into, read or copy. Once, before the game draws.
void installImageRedirect(SdlTable &game);

// From now on, the SDL calls of this thread get `into` wherever they name `from`: all of them, so that what the game
// draws and reads is one image. `into` is made like `from`, and both stay alive meanwhile. On the game's render thread.
void redirectImage(const SDL_GPUTexture *from, SDL_GPUTexture *into);

// What stands in for several of the game's images, of other sizes than theirs, asked by the calls that name one.
class ImageStandIns {
  public:
    // The game begins a pass that draws into these: changed to what stands in for them.
    virtual void passBegins(std::span<SDL_GPUColorTargetInfo> targets, SDL_GPUDepthStencilTargetInfo *depth) = 0;

    // What a shader reads in the place of this texture: itself, when nothing stands in for it.
    virtual SDL_GPUTexture *read(SDL_GPUTexture *texture) = 0;

    // The game copies, blits, uploads, downloads or computes with this texture, which is left as it is: the calls name
    // places in pixels.
    virtual void moved(const SDL_GPUTexture *texture) = 0;

    // Where the pass draws, from the game's pixels to those of what stands in.
    virtual void scale(SDL_GPUViewport &viewport) const = 0;
    virtual void scale(SDL_Rect &scissor) const = 0;

  protected:
    ImageStandIns() = default;
    ~ImageStandIns() = default;
    ImageStandIns(const ImageStandIns &) = default;
    ImageStandIns &operator=(const ImageStandIns &) = default;
    ImageStandIns(ImageStandIns &&) = default;
    ImageStandIns &operator=(ImageStandIns &&) = default;
};

// From now on, the SDL calls of this thread get what stands in for the textures they name. On the game's render thread.
void redirectImages(ImageStandIns &standIns);

// The game's calls get the textures they name again, after either. On the game's render thread.
void endImageRedirect();

// The same for the game's shadow maps (src/stereo/shadow_atlas.h), beside either of the above and on its own.
void redirectShadows(ImageStandIns &standIns);
void endShadowRedirect();

}  // namespace dtvr::stereo
