// key_message.h - a short message when a key of the mod changes something, such as "First Person: On", for two
// seconds: in the headset a small panel fixed to the head, flat the same picture on the window (window_message.h).
// Everything runs on the game's render thread.
#pragma once
#include <string>
#include <string_view>
#include "mod/sdl_table.h"
#include "xr/headset.h"

namespace dtvr::ui {

class KeyMessage {
  public:
    // With SDL's own functions, without any hooks.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Shows this text from now on, in place of any other. Its picture is drawn and sent to the graphics card here,
    // once; the frames only show it. now: seconds.
    void show(std::string_view text, double now);

    // This frame's panel; one without an image when no message is shown. now: seconds.
    xr::PanelImage panel(double now);

    // This frame's picture, for the flat game's window; nullptr when no message is shown. now: seconds.
    SDL_GPUTexture *picture(double now) const {
        return now < until_ ? picture_ : nullptr;
    }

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
