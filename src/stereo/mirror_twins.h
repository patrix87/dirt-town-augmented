// mirror_twins.h - the other eye's copies of the images the game makes its mirrors' pictures in (Eye Drawing: One Run):
// what a mirror's pass draws into, what its finishing pass draws into, and the one picture all of a machine's mirrors
// are copied into side by side, which the glasses read. Unlike the eye's own images (src/stereo/eye_twins.h), which the
// eyes always differ in, a mirror's is the same for both until its passes are played again in this run: only then does
// its copy stand for it, so a mirror that is not played again shows both eyes the game's one picture.
// On the game's render thread, but released(), which the game may call on any thread.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "mod/sdl_table.h"
#include "stereo/eye_twins.h"

namespace dtvr::stereo {

// The game's copy of a part of one texture into another.
struct TextureCopy {
    SDL_GPUTextureLocation from{};
    SDL_GPUTextureLocation into{};
    Uint32 width = 0;  // pixels
    Uint32 height = 0;
    Uint32 depth = 0;
};

class MirrorTwins {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // The game releases a texture. Any thread.
    void released(const SDL_GPUTexture *texture) {
        twins_.released(texture);
    }

    // A run of the renderer begins: the eyes differ in no mirror's image yet. The copies are kept.
    void runStarts();

    // The other eye's copy of an image, when the eyes differ in it: nullptr when both see the game's.
    SDL_GPUTexture *existing(const SDL_GPUTexture *source) const;

    // The copy of an image a pass is played again into, made the first time: the eyes differ in it from here on.
    // nullptr when SDL cannot make it.
    SDL_GPUTexture *drawnInto(const SDL_GPUTexture *source);

    // The game drew into an image for both eyes, or both are to see the game's of every image from here on.
    void shared(const SDL_GPUTexture *source);
    void allShared();

    // The game copies one texture into another, in this copy pass: the same for the other eye when the eyes differ in
    // either. Before the first copy into an image in a run, all it holds goes into its twin. False when that cannot be
    // done: an image of several layers or levels, or no twin.
    bool copied(SDL_GPUCopyPass *pass, const TextureCopy &copy);

    std::size_t count() const {
        return twins_.count();
    }

    std::uint64_t bytes() const {
        return twins_.bytes();
    }

  private:
    EyeTwins twins_;
    SdlTable sdl_;
    std::vector<const SDL_GPUTexture *> apart_;  // the images the eyes differ in: a handful
};

}  // namespace dtvr::stereo
