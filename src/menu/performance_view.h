// performance_view.h - the performance view: the refresh rate against the frames a second, the late and dropped
// frames, the processor's and the graphics card's times and a graph of the last seconds (performance_window.h), for the
// product owner's tests and for players. Its key shows it, then a legend of it under it, then hides both; the menu's
// switch shows it without the legend, and hides it. In the headset it is drawn into a picture of its own, for a small
// panel fixed to the head at the top of the view, and the same picture onto the monitor; flat at the top of the game's
// window, in the middle. It has a Dear ImGui context of its own, apart from the game's and from the menu's, and the
// menu's renderer (MenuDrawing). Hidden it draws nothing and nothing is made before it is first shown. Everything runs
// on the game's render thread.
#pragma once
#include <array>
#include <memory>
#include <imgui.h>
#include "common/performance_stats.h"
#include "common/texts.h"
#include "menu/menu_drawing.h"
#include "menu/performance_window.h"
#include "mod/sdl_table.h"

namespace dtvr::menu {

class PerformanceView {
  public:
    // With SDL's own functions, without any hooks. Nothing is made.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    bool shown() const {
        return shown_;
    }

    // Shown from now on, in the player's language. The first time its context is made and Windows' font read: some
    // tens of milliseconds, once. Whether it shows.
    bool show(const Texts &texts);
    void hide();

    // The legend of what it shows under it from now on, until it is hidden: the view grows downwards, the rest of it
    // stays as it is and where it is.
    void showLegend();

    bool showsLegend() const {
        return legend_;
    }

    // How many times as high as without the legend it is now.
    double growth() const {
        return legend_ ? kPerformanceGrowth : 1.0;
    }

    // The game got the image of its window, to be drawn by these commands; image nullptr: none.
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                        Uint32 height);

    // The refresh rate of the monitor the game's window is on, Hz; 0 when it is not known.
    double monitorHz() const;

    // This frame's view of these numbers, made between the game's frames: its words a few times a second, its graphs
    // in every frame. inHeadset: drawn into its own picture for a panel; else onto the window. nowMs: the
    // processor's clock.
    void frame(const PerformanceStats &stats, bool inHeadset, double nowMs);

    // In the headset: into its own picture, in these commands, which the game submits before the frame goes to the
    // headset. The picture is made the first time.
    void drawPicture(SDL_GPUCommandBuffer *commands);

    // Over everything the game drew into its window this frame, in the commands that draw it: flat, the view itself;
    // in the headset, after drawPicture, the same triangles at the window's top, for the monitor.
    void drawOnWindow(SDL_GPUCommandBuffer *commands);

    // The picture for the headset's panel, as drawn in this frame, of premultiplied colours; nullptr when it is not
    // drawn there.
    SDL_GPUTexture *picture() const {
        return pictureDrawn_ ? pictures_.at(legend_ ? 1 : 0) : nullptr;
    }

  private:
    struct ContextEnd {
        void operator()(ImGuiContext *context) const;
    };

    bool makeContext();
    void fitTo(double height);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    std::unique_ptr<ImGuiContext, ContextEnd> context_;
    MenuDrawing drawing_;
    Texts texts_;
    PerformanceLines lines_;
    double linesAt_ = 0.0;  // when its words were last made, ms of the processor's clock
    double lastFrame_ = 0.0;
    float scale_ = 0.0f;  // of the layout, as last set
    double width_ = 0.0;  // of the view, pixels
    double height_ = 0.0;
    bool shown_ = false;
    bool legend_ = false;     // under it
    bool failed_ = false;     // logged; it does not show
    bool inHeadset_ = false;  // this frame's view is for the headset
    bool made_ = false;       // this frame's draw data is made
    // The headset's, without and with the legend, each made the first time it is drawn there and kept: a frame on its
    // way to the headset may still read the other.
    std::array<SDL_GPUTexture *, 2> pictures_{};
    bool pictureDrawn_ = false;  // in this frame

    // This frame's window.
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *windowImage_ = nullptr;
    Uint32 windowWidth_ = 0;
    Uint32 windowHeight_ = 0;
};

}  // namespace dtvr::menu
