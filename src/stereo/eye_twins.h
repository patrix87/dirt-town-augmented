// eye_twins.h - the other eye's copy of each of the game's images of the eye (Eye Drawing: One Run): a texture of the
// mod made like the game's the first time a pass of the eye is played again into it, and kept until the game releases
// its own. The other eye's final picture has the mod's own eye texture as its twin, so that it needs no copy. Or a copy
// of each at another size, for the Streamer View (src/stereo/sized_images.h).
// On the game's render thread, but released(), which the game may call on any thread.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>
#include "mod/sdl_table.h"
#include "stereo/eye_passes.h"

namespace dtvr::stereo {

class EyeTwins {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);

    // Every twin of the mod's released.
    void stop();

    // The twin of a texture, made like it the first time, or again when the game made another at its address since:
    // nullptr when SDL cannot make it. size: the twin's, in the place of the source's; made again when it changes.
    SDL_GPUTexture *twinOf(const SDL_GPUTexture *source, std::optional<ImageSize> size = std::nullopt);

    // The twin of a texture, when there is one; never made here.
    SDL_GPUTexture *existing(const SDL_GPUTexture *source) const;

    // A texture of the mod's own stands for a source's twin, the only one it stands for: the twin made for the
    // source before is released. Not released here.
    void standIn(const SDL_GPUTexture *source, SDL_GPUTexture *texture);

    // The mod releases a texture that may stand in: forgotten.
    void forget(const SDL_GPUTexture *texture);

    // The game releases a texture. Any thread: its twin goes at the next settle(). One atomic load while there is none.
    void released(const SDL_GPUTexture *texture);

    // The twins of the textures the game released since the last call go. A comparison when it released none.
    void settle();

    // The twins the mod made, and their bytes.
    std::size_t count() const;
    std::uint64_t bytes() const;

  private:
    struct Twin {
        const SDL_GPUTexture *source = nullptr;
        SDL_GPUTexture *twin = nullptr;
        SDL_GPUTextureCreateInfo info{};  // as the source was made: another texture at its address is not it
        ImageSize size;                   // the twin's, when it was made here
        std::uint64_t bytes = 0;
        bool owned = true;  // made here; else one of the mod's own textures standing in
    };

    void drop(std::size_t index);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    std::vector<Twin> twins_;
    std::mutex releasedLock_;  // for released_
    std::vector<const SDL_GPUTexture *> released_;
    std::atomic<bool> anyReleased_ = false;
    std::atomic<bool> holds_ = false;  // any twin
};

}  // namespace dtvr::stereo
