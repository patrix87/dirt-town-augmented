// aim_mark.h - where the tools aim, in first person on foot with "tools aim where you look": a small dot seen by the
// dominant eye only, straight ahead of the head, as the tools aim from that eye along where the head looks. Seen by one
// eye, as a red dot sight is, it is right at every distance. The game's own crosshair is on the interface's panel,
// which hangs still in the room. Everything runs on the game's render thread.
#pragma once
#include "mod/sdl_table.h"
#include "xr/headset.h"

namespace dtvr::ui {

class AimMark {
  public:
    // With SDL's own functions, without any hooks.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // This frame's panel; one without an image when shown is false. eyeAside: the dominant eye's place from the middle
    // of the head, metres, to the right positive; rightEye: which eye sees it.
    xr::PanelImage panel(bool shown, double eyeAside, bool rightEye);

  private:
    bool upload();

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    SDL_GPUTexture *picture_ = nullptr;
    bool fresh_ = false;   // not on the headset yet
    bool failed_ = false;  // logged; no mark
};

}  // namespace dtvr::ui
