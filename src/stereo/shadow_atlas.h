// shadow_atlas.h - the game's shadow maps drawn at twice their size (the setting Sharper Shadows).
// The game keeps its three maps in one depth image, 5120 x 2048 (3072 without the machine's), and draws and reads it
// inside a run of its renderer only. While the setting is on, a copy twice as wide and high stands in for it: the
// passes that draw into it have their places doubled, what reads it gets the copy, and the two numbers of the view
// block that are in texels are the copy's. The sharp map then covers twice as many metres each way with texels of the
// same size (src/common/shadow_fit.h), and the coarse map's are half as large.
// On the game's render thread, but textureReleased(), which the game may call on any thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include "stereo/eye_twins.h"
#include "stereo/game_camera.h"
#include "stereo/image_redirect.h"

namespace dtvr::stereo {

// Whether an image is the game's shadow maps: depth, that shaders read, of the one height and one of the two widths.
bool isShadowAtlas(const SDL_GPUTextureCreateInfo &info);

class ShadowAtlas final : public ImageStandIns {
  public:
    ShadowAtlas() = default;
    ~ShadowAtlas() = default;
    ShadowAtlas(const ShadowAtlas &) = delete;
    ShadowAtlas &operator=(const ShadowAtlas &) = delete;
    ShadowAtlas(ShadowAtlas &&) = delete;
    ShadowAtlas &operator=(ShadowAtlas &&) = delete;

    void start(SDL_GPUDevice *device, const SdlTable &sdl) {
        twins_.start(device, sdl);
    }

    // The copy released.
    void stop() {
        twins_.stop();
        doubling_ = false;
    }

    // A run of the renderer begins, with the setting on or off. Whether its maps are drawn at twice their size: not
    // before a view block has shown that the game counts its texels as expected, nor after something failed.
    bool runStarts(bool wanted);
    void runEnds();

    // Constants for a pixel shader, as the mod gives them: the same, or with the copy's texels. Valid until the next
    // call. forPixels: else only looked at.
    std::span<const std::byte> constants(std::span<const std::byte> given, bool forPixels);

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
    void giveUp(const char *why);

    EyeTwins twins_;
    std::array<float, kViewBlockFloats> block_{};
    bool texelKnown_ = false;  // the game's view blocks have the texel expected
    bool wanted_ = false;
    bool doubling_ = false;  // in this run
    bool inPass_ = false;    // the pass now draws into the copy
    bool gaveUp_ = false;
    bool logged_ = false;
};

}  // namespace dtvr::stereo
