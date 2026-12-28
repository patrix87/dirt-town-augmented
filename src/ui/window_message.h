// window_message.h - a key's message on the flat game's window, launched flat or with the headset off: the picture the
// headset shows (src/ui/key_message.h), put over everything the game drew, its interface too, in the lower middle of
// the window. Everything runs on the game's render thread.
#pragma once
#include <span>
#include "mod/sdl_table.h"
#include "ui/panel_layout.h"

namespace dtvr::ui {

class WindowMessage {
  public:
    // With SDL's own functions, without any hooks.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // The game got the image of its window, of so many pixels, to be drawn by these commands; image nullptr: none
    // this frame (a minimised window).
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                        Uint32 height);

    // Whether these commands, which the game is about to submit, draw its window this frame.
    bool drawsWindow(const SDL_GPUCommandBuffer *commands) const {
        return commands != nullptr && commands == commands_ && image_ != nullptr && !off_;
    }

    // Puts these pictures of messages (kMessageWidth x kMessageHeight, premultiplied) over the window's image, in those
    // commands, after all the game drew: one pass with one triangle over each message's place. The pipeline is made the
    // first time, and again for another format of window. Nothing is drawn without a picture.
    struct Shown {
        SDL_GPUTexture *picture = nullptr;  // none: no such message now
        WindowRect place;
    };

    void draw(SDL_GPUCommandBuffer *commands, std::span<const Shown> messages);

    // The window's pixels this frame.
    double width() const {
        return width_;
    }

    double height() const {
        return height_;
    }

  private:
    bool prepare(SDL_GPUTextureFormat format);
    bool createPipeline(SDL_GPUTextureFormat format);
    void releasePipeline();
    void turnOff(const char *why);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    SDL_GPUGraphicsPipeline *pipeline_ = nullptr;
    SDL_GPUTextureFormat format_ = SDL_GPU_TEXTUREFORMAT_INVALID;  // the pipeline's
    SDL_GPUSampler *sampler_ = nullptr;
    bool off_ = false;  // logged; no messages on the window

    // This frame.
    SDL_GPUCommandBuffer *commands_ = nullptr;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *image_ = nullptr;
    Uint32 width_ = 0;
    Uint32 height_ = 0;
};

}  // namespace dtvr::ui
