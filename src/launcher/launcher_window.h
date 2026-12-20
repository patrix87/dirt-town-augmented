// launcher_window.h - the launcher's window: SDL 3 for the window and input, Dear ImGui for what is in it.
#pragma once
#include <functional>
#include <memory>

#include "launcher/windows_icon.h"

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

    // Waits for input, or a short while without any, then draws one frame with draw(). False once the player has
    // closed the window.
    bool frame(const std::function<void()> &draw);

    // The icon of the window and its taskbar button, instead of the launcher's own from its exe.
    void setIcon(const IconImage &icon);

    // Out of the way while the game runs, and back in front when it has closed.
    void minimize();
    void restore();

  private:
    struct Closer {
        void operator()(SDL_Window *window) const;
        void operator()(SDL_Renderer *renderer) const;
    };

    std::unique_ptr<SDL_Window, Closer> window_;
    std::unique_ptr<SDL_Renderer, Closer> renderer_;
    bool imguiReady_ = false;
};

}  // namespace dtvr::launcher
