// performance_view.h - the performance view: the refresh rate against the frames a second, the late and dropped
// frames, the processor's and the graphics card's times and a graph of the last seconds (performance_window.h), for the
// product owner's tests and for players. Its key or the menu's switch shows and hides it. In the headset it is drawn
// into a picture of its own, for a small panel fixed to the head low in the left of the view, and the same picture
// onto the monitor; flat in the top left corner of the game's window. It has a Dear ImGui context of its own, apart
// from the game's and from the menu's, and the menu's renderer (MenuDrawing). Hidden it draws nothing and nothing is
// made before it is first shown. Everything runs on the game's render thread.
#pragma once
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
    // in the headset, after drawPicture, the same triangles in the window's corner, for the monitor.
    void drawOnWindow(SDL_GPUCommandBuffer *commands);

    // The picture for the headset's panel, as drawn in this frame, of premultiplied colours; nullptr when it is not
    // drawn there.
    SDL_GPUTexture *picture() const {
        return pictureDrawn_ ? picture_ : nullptr;
    }

    // Its width over its height.
    static constexpr double kAspect = static_cast<double>(kPerformanceWidth) / kPerformanceHeight;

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
    bool failed_ = false;                // logged; it does not show
    bool inHeadset_ = false;             // this frame's view is for the headset
    bool made_ = false;                  // this frame's draw data is made
    SDL_GPUTexture *picture_ = nullptr;  // the headset's, made the first time it is drawn there
    bool pictureDrawn_ = false;          // in this frame

    // This frame's window.
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *windowImage_ = nullptr;
    Uint32 windowWidth_ = 0;
    Uint32 windowHeight_ = 0;
};

}  // namespace dtvr::menu
