// launcher_window.h - the launcher's window: SDL 3 for the window and input, Dear ImGui for what is in it.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include "common/keys.h"
#include "joysticks/joystick_reader.h"
#include "settings_ui/settings_tabs.h"

struct SDL_Window;
struct SDL_Renderer;

namespace dtvr::launcher {

class LauncherWindow {
  public:
    LauncherWindow() = default;
    LauncherWindow(const LauncherWindow &) = delete;
    LauncherWindow &operator=(const LauncherWindow &) = delete;
    ~LauncherWindow();

    // Opens the window; false when SDL cannot (SDL_GetError says why).
    bool open(const char *title);

    // Waits for input, or a short while without any, then draws one frame with draw(). keyStroke: each key
    // that went down (not repeated) or came up before. False once the player has closed the window.
    bool frame(const std::function<void()> &draw, const std::function<void(const KeyStroke &)> &keyStroke);

    // The joysticks as they are now, into the tabs: their names, and while the player chooses one of their buttons,
    // those that are down.
    void readJoysticks(settings_ui::SettingsView &tabs);

    // Out of the way while the game runs, and back in front when it has closed.
    void minimize();
    void restore();

  private:
    struct Closer {
        void operator()(SDL_Window *window) const;
        void operator()(SDL_Renderer *renderer) const;
    };

    void fitToMonitor();

    std::unique_ptr<SDL_Window, Closer> window_;
    std::unique_ptr<SDL_Renderer, Closer> renderer_;
    JoystickReader joysticks_;
    bool imguiReady_ = false;
};

}  // namespace dtvr::launcher
