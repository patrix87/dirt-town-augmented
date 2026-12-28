// mirror_keeper.h - the last pictures of the machine's mirrors, shown while another mirror is drawn (mirror_rota.h).
// The game draws each mirror into one image and copies it beside the others', and the glasses read that image, by the
// mirror's place in the game's list, which changes. So the mod keeps a copy of each picture, for each viewer, and puts
// all of a run's into the game's image once those due are drawn; in One Run into the other eye's copy of it too
// (mirror_twins.h). Cost: for each viewer, one copy of a mirror's picture (256 x 256) for each mirror drawn and one for
// each in sight; nothing with fewer than two mirrors in sight. Three textures of six pictures, 3 MB each at most in the
// game's usual size, made as they are first needed.
//
// The glass finds its points in the picture with this frame's matrix, not the one the picture was drawn with: the glass
// is the window of the picture, whatever the camera behind it, so any frame's matrix takes a point of the glass to the
// same point of the picture, as long as it is given the glass where that frame has it. The old matrix with the glass of
// now would slide the picture off it as the head or the machine moves. What the picture shows is as old as it is.
// On the game's render thread.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include "gamedata/mirror_draw_hook.h"
#include "mod/sdl_table.h"
#include "stereo/eye_passes.h"
#include "stereo/mirror_rota.h"
#include "stereo/mirror_twins.h"

namespace dtvr::stereo {

class MirrorKeeper final : public gamedata::MirrorDrawer {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    void frameStarted() {
        rota_.frameStarted();
    }

    // All mirrors are drawn in the next run: another machine, or anything of how they are drawn has changed.
    void forget() {
        rota_.forget();
    }

    // A run of the renderer begins, for these viewers, with a scene of this size: another than before is another way of
    // drawing. twins: where the other viewer's copies of the game's images are.
    void runStarts(const MirrorViewers &viewers, ImageSize scene, const MirrorTwins &twins);

    void listed(std::span<const gamedata::ListedMirror> mirrors, std::uint32_t side) override;
    bool draws(std::size_t mirror) const override;
    bool drawn(std::size_t mirror, SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) override;
    void allDrawn(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) override;

  private:
    struct Place {
        SDL_GPUTexture *texture = nullptr;
        std::size_t index = 0;  // of the pictures side by side in it
    };

    bool prepare(const SDL_GPUTexture *pictures, std::size_t viewer);
    void copy(SDL_GPUCopyPass *pass, const Place &from, const Place &into) const;
    void release();

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;  // the real SDL's: these copies are not the game's, so no hook of the mod's sees them
    MirrorRota rota_;
    MirrorViewers viewers_;
    const MirrorTwins *twins_ = nullptr;
    ImageSize scene_;
    std::uint32_t side_ = 0;  // pixels, of a picture
    std::array<SDL_GPUTexture *, kMirrorViewers> kept_{};
    bool gaveUp_ = false;
};

}  // namespace dtvr::stereo
