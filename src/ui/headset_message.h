// headset_message.h - a short message in the headset when a key of the mod changes something, such as "First person:
// on": a small panel fixed to the head for two seconds. Everything runs on the game's render thread.
#pragma once
#include <string>
#include <string_view>
#include "mod/sdl_table.h"
#include "xr/headset.h"

namespace dtvr::ui {

class HeadsetMessage {
  public:
    // With SDL's own functions, without any hooks.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Shows this text from now on, in place of any other. Its picture is drawn and sent to the graphics card here,
    // once; the frames only show it. now: seconds.
    void show(std::string_view text, double now);

    // This frame's panel; one without an image when no message is shown. now: seconds.
    xr::PanelImage panel(double now);

  private:
    bool upload(std::string_view text);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    SDL_GPUTexture *picture_ = nullptr;
    double until_ = 0.0;   // seconds
    bool fresh_ = false;   // a new picture, not on the headset yet
    bool failed_ = false;  // logged; no messages
};

}  // namespace dtvr::ui
