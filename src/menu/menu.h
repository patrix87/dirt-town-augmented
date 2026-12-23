// menu.h - the mod's settings menu in the running game: the launcher's own tabs (src/settings_ui), drawn by the mod
// with a Dear ImGui context of its own, a copy apart from the game's. Its key opens and closes it; while it is open it
// has the player's input, and what it changes the mod takes at once (StereoView::applySettings). Flat it is drawn over
// the game's window. Closed it costs one atomic load in each of the game's input hooks, and nothing is made before it
// first opens. Everything runs on the game's render thread but isOpen().
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <imgui.h>
#include "common/settings.h"
#include "common/texts.h"
#include "menu/menu_drawing.h"
#include "menu/menu_input.h"
#include "mod/sdl_table.h"
#include "settings_ui/settings_tabs.h"

namespace dtvr::menu {

class Menu {
  public:
    // With SDL's own functions, without any hooks. Nothing is made.
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Whether it is open. From any thread: the input hooks ask it first.
    bool isOpen() const {
        return open_.load(std::memory_order_relaxed);
    }

    // Whether the player is choosing an action's key or buttons: the menu's key is one to choose then.
    bool choosing() const {
        return view_.choosingKey.has_value();
    }

    // Opens it on the settings the player wants, in a game started with those, in the player's language. The first
    // time it makes its context and reads Windows' font: some tens of milliseconds, once. Whether it opened.
    bool open(const Settings &wanted, const Settings &started, const Texts &texts);
    void close();

    // The settings as the mod took them, which the menu shows from now on: a smoothing that cannot run is the one
    // before it.
    void show(const Settings &taken);

    // A smoothing that did not start here: greyed from now on, with why.
    void cannotRun(Smoothing smoothing);

    // An event of the game, while it is open: given to the menu. Whether the game must not see it.
    bool takes(const SDL_Event &event);

    // The game got the image of its window, to be drawn by these commands; image nullptr: none.
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                        Uint32 height);

    // This frame's menu, while it is open, between the game's frames. now: seconds.
    struct Frame {
        bool changed = false;  // the player changed a setting: settings() has it
        bool closing = false;  // Escape: the player closes it
    };

    Frame frame(double now);

    // What the player wants now.
    const Settings &settings() const {
        return view_.settings;
    }

    // Flat: over everything the game drew into its window this frame, in the commands that draw it.
    void drawOnWindow(SDL_GPUCommandBuffer *commands);

  private:
    struct ContextEnd {
        void operator()(ImGuiContext *context) const;
    };

    bool makeContext();
    PointerArea pointerArea() const;
    void fitTo(double width, double height);
    void noteHint();

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    std::atomic<bool> open_ = false;
    bool failed_ = false;  // logged; the menu does not open
    std::unique_ptr<ImGuiContext, ContextEnd> context_;
    settings_ui::SettingsView view_;
    std::string hint_;  // under the tabs, with the menu's key in it
    MenuDrawing drawing_;
    MenuInput input_;
    double lastFrame_ = 0.0;  // seconds
    float scale_ = 0.0f;      // of the layout, as last set
    double width_ = 0.0;      // of the menu, pixels
    double height_ = 0.0;

    // This frame's window.
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_Window *window_ = nullptr;
    SDL_GPUTexture *windowImage_ = nullptr;
    Uint32 windowWidth_ = 0;
    Uint32 windowHeight_ = 0;
};

}  // namespace dtvr::menu
