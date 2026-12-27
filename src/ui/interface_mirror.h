// interface_mirror.h - the game's interface (menus, dialogs, HUD) as a picture of its own for the headset.
// The game draws its interface last, with Dear ImGui, straight onto the image of its window. Every call of that is
// repeated here at once, into commands of our own that draw on a transparent picture of the same size and format. So
// the monitor keeps its interface, and nothing of the game's has to be recorded or understood. Everything runs on the
// game's render thread, from its SDL calls (src/ui/interface_hooks.cpp).
#pragma once
#include <array>
#include <cstddef>
#include <span>
#include "common/eye_view.h"
#include "mod/hook_clock.h"
#include "mod/sdl_table.h"
#include "xr/headset.h"

namespace dtvr::ui {

class InterfaceMirror {
  public:
    // With SDL's own functions, without any hooks.
    // Once, as a headset first connects; until then nothing is repeated.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Whether the headset takes no pictures with blue first (B8G8R8A8), as the game's window has them: the panel's
    // picture is then copied into one with red first, one pass more over it in each frame it is drawn in. The game's
    // interface is drawn with pipelines made for the window's format, so it cannot be drawn in another one.
    void redFirst(bool wanted) {
        redFirst_ = wanted;
    }

    // With the debug setting, or while the performance view is shown: the graphics card's time for the interface on
    // the monitor and for its panel is marked in the game's commands and the mirror's own, and the processor's time of
    // the repeating is counted by `clock`. nullptr for both: no longer.
    void measure(xr::GraphicsMarks *marks, HookClock *clock) {
        marks_ = marks;
        clock_ = clock;
    }

    // What counts the time of the repeating; nullptr when nothing is measured.
    HookClock *clock() const {
        return clock_ != nullptr && onRenderThread() ? clock_ : nullptr;
    }

    // A new frame of the game; whether the headset wants a picture of it.
    void beginFrame(bool wanted);

    // The game got the image of its window, to be drawn by these commands.
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image);

    // The game began and ends drawing; gamePass is what it draws with.
    void passStarted(SDL_GPURenderPass *gamePass, std::span<const SDL_GPUColorTargetInfo> targets, bool depth);
    void passEnded(const SDL_GPURenderPass *gamePass);

    // Where to repeat what the game does in a pass or with commands; nullptr when it is not its interface.
    SDL_GPURenderPass *copyOf(const SDL_GPURenderPass *gamePass) const;
    SDL_GPUCommandBuffer *copyOf(const SDL_GPUCommandBuffer *gameCommands) const;

    // The game has submitted these commands.
    void submitted(const SDL_GPUCommandBuffer *gameCommands);

    static constexpr std::size_t kPanels = 2;  // the interface, and the cursor or none

    // This frame's interface and cursor in the room, once submitted; none when the game drew no interface. Valid until
    // the next frame.
    std::span<const xr::PanelImage> panels(const TrackingOrigin &origin);

  private:
    bool onRenderThread() const;
    void dropFrame();
    bool prepare(const SDL_GPUTextureCreateInfo &window);
    bool preparePicture(const SDL_GPUTextureCreateInfo &window);
    bool prepareCursor();
    void copyRedFirst();

    SDL_GPUDevice *device_ = nullptr;  // nullptr: no headset, nothing is repeated
    SDL_ThreadID thread_ = 0;
    SdlTable sdl_;
    xr::GraphicsMarks *marks_ = nullptr;  // while measuring
    HookClock *clock_ = nullptr;

    SDL_GPUTexture *picture_ = nullptr;
    SDL_GPUTextureCreateInfo pictureInfo_{};
    SDL_GPUTexture *copy_ = nullptr;  // of picture_, with red first; nullptr when the headset takes that one
    bool redFirst_ = false;
    SDL_GPUTexture *cursor_ = nullptr;
    bool failed_ = false;       // logged; the headset gets no interface
    bool cursorShown_ = false;  // once at least, and logged

    // This frame.
    bool wanted_ = false;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *windowImage_ = nullptr;
    SDL_GPUCommandBuffer *gameCommands_ = nullptr;
    SDL_GPUCommandBuffer *commands_ = nullptr;  // ours, from the interface's first pass until they are submitted
    SDL_GPURenderPass *gamePass_ = nullptr;
    SDL_GPURenderPass *pass_ = nullptr;
    bool submitted_ = false;
    std::array<xr::PanelImage, kPanels> panels_{};
};

}  // namespace dtvr::ui
