// sized_images.h - the game's images of the eye's picture, each made anew at another size, for one more run of its
// renderer: the Streamer View's, which draws for the monitor at the window's own size and shape while the game's own
// images have an eye's. What the game draws into one of its images goes into the copy, and what it reads of them comes
// from there (src/stereo/image_redirect.h); the shadow maps, the probes and the mirrors stay the game's.
// On the game's render thread, but textureReleased(), which the game may call on any thread.
#pragma once
#include <span>
#include "stereo/eye_passes.h"
#include "stereo/eye_twins.h"
#include "stereo/image_redirect.h"

namespace dtvr::stereo {

class SizedImages final : public ImageStandIns {
  public:
    SizedImages() = default;
    ~SizedImages() = default;
    SizedImages(const SizedImages &) = delete;
    SizedImages &operator=(const SizedImages &) = delete;
    SizedImages(SizedImages &&) = delete;
    SizedImages &operator=(SizedImages &&) = delete;

    void start(SDL_GPUDevice *device, const SdlTable &sdl) {
        twins_.start(device, sdl);
    }

    // Every copy released: at 3840 x 2160 the game's nine are some 320 MB.
    void release() {
        twins_.stop();
    }

    // A run of the renderer begins, whose images have the scene's size and are to be drawn at the wanted one. Each copy
    // is made as the game first draws into its image, and again when the wanted size changes.
    void runStarts(ImageSize scene, ImageSize wanted);

    // The copy of one of the game's images, drawn in this run or an earlier one; nullptr when it has none.
    SDL_GPUTexture *existing(const SDL_GPUTexture *texture) const {
        return twins_.existing(texture);
    }

    // The game did something in the run that cannot be done at another size: its picture is not whole.
    bool failed() const {
        return failed_;
    }

    std::size_t count() const {
        return twins_.count();
    }

    std::uint64_t bytes() const {
        return twins_.bytes();
    }

    // The game releases a texture. Any thread.
    void textureReleased(const SDL_GPUTexture *texture) {
        twins_.released(texture);
    }

    // What the hooks ask while the run draws (ImageStandIns).
    void passBegins(std::span<SDL_GPUColorTargetInfo> targets, SDL_GPUDepthStencilTargetInfo *depth) override;
    SDL_GPUTexture *read(SDL_GPUTexture *texture) override;
    void moved(const SDL_GPUTexture *texture) override;
    void scale(SDL_GPUViewport &viewport) const override;
    void scale(SDL_Rect &scissor) const override;

  private:
    SDL_GPUTexture *copyOf(const SDL_GPUTexture *texture);

    EyeTwins twins_;
    ImageSize scene_;
    ImageSize wanted_;
    // Of the pass now: how much larger what it draws into is than the game's.
    double wider_ = 1.0;
    double higher_ = 1.0;
    bool failed_ = false;
};

}  // namespace dtvr::stereo
