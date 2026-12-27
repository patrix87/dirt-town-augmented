// monitor_rate.cpp - the refresh rate of the monitor the game's window is on, from SDL.
#include "mod/monitor_rate.h"
#include <atomic>
#include <cmath>
#include "mod/log.h"

namespace dtvr::monitor_rate {
namespace {

struct Followed {
    std::atomic<SDL_WindowID> window = 0;  // the game's; 0: none yet
    std::atomic<int> hz = 0;               // 0: not known
};

Followed &followed() {
    static Followed instance;
    return instance;
}

float read(const SdlTable &sdl, SDL_Window *window) {
    const SDL_DisplayMode *const mode = sdl.SDL_GetCurrentDisplayMode(sdl.SDL_GetDisplayForWindow(window));
    const float rate = mode != nullptr ? mode->refresh_rate : 0.0f;
    followed().hz.store(static_cast<int>(std::lround(rate)), std::memory_order_relaxed);
    return rate;
}

}  // namespace

float follow(const SdlTable &sdl, SDL_Window *window) {
    followed().window.store(sdl.SDL_GetWindowID(window), std::memory_order_relaxed);
    return read(sdl, window);
}

void noteEvent(const SdlTable &sdl, const SDL_Event &event) {
    const bool moved = event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED;
    if (!moved && event.type != SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) {
        return;  // nearly always
    }
    const SDL_WindowID windowId = followed().window.load(std::memory_order_relaxed);
    SDL_Window *const window =
        windowId != 0 && (!moved || event.window.windowID == windowId) ? sdl.SDL_GetWindowFromID(windowId) : nullptr;
    if (window == nullptr) {
        return;
    }
    const int before = hz();
    const float rate = read(sdl, window);
    if (hz() != before) {
        log::info("window: now on a monitor of {:.2f} Hz", rate);
    }
}

int hz() {
    return followed().hz.load(std::memory_order_relaxed);
}

}  // namespace dtvr::monitor_rate
