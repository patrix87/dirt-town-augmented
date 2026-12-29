// launcher_window.cpp - opening, drawing and closing the launcher's window.
#include "launcher/launcher_window.h"
#include <cstdint>
#include <functional>
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <imgui.h>
#include "common/keys.h"
#include "launcher/launcher_view.h"
#include "settings_ui/style.h"

namespace dtvr::launcher {
namespace {

// Without input the window is redrawn this often: enough to follow Steam starting, next to no processor time.
constexpr Sint32 kIdleWaitMs = 250;

// The mod's modifier bits of SDL's, either side.
std::uint8_t modifiersOf(SDL_Keymod held) {
    unsigned bits = 0U;
    bits |= (held & SDL_KMOD_CTRL) != 0 ? modifier::kCtrl : 0U;
    bits |= (held & SDL_KMOD_SHIFT) != 0 ? modifier::kShift : 0U;
    bits |= (held & SDL_KMOD_ALT) != 0 ? modifier::kAlt : 0U;
    return static_cast<std::uint8_t>(bits);
}

// SDL's functions to read the joysticks with. Not constexpr: their addresses in SDL's DLL are known once it is loaded.
const JoystickCalls kJoystickCalls{.SDL_GetJoysticks = &SDL_GetJoysticks,
                                   .SDL_free = &SDL_free,
                                   .SDL_IsGamepad = &SDL_IsGamepad,
                                   .SDL_GetJoystickVendorForID = &SDL_GetJoystickVendorForID,
                                   .SDL_GetJoystickProductForID = &SDL_GetJoystickProductForID,
                                   .SDL_GetJoystickNameForID = &SDL_GetJoystickNameForID,
                                   .SDL_OpenJoystick = &SDL_OpenJoystick,
                                   .SDL_CloseJoystick = &SDL_CloseJoystick,
                                   .SDL_GetNumJoystickButtons = &SDL_GetNumJoystickButtons,
                                   .SDL_GetNumJoystickHats = &SDL_GetNumJoystickHats,
                                   .SDL_GetJoystickButton = &SDL_GetJoystickButton,
                                   .SDL_GetJoystickHat = &SDL_GetJoystickHat,
                                   .SDL_GetTicksNS = &SDL_GetTicksNS};

// Handles every waiting event; false when one of them closes the window.
bool handleEvents(JoystickReader &joysticks, const std::function<void(const KeyStroke &)> &keyStroke) {
    bool open = true;
    SDL_Event event;
    for (bool more = SDL_WaitEventTimeout(&event, kIdleWaitMs); more; more = SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        open = open && event.type != SDL_EVENT_QUIT;
        if (event.type == SDL_EVENT_JOYSTICK_ADDED || event.type == SDL_EVENT_JOYSTICK_REMOVED) {
            joysticks.devicesChanged();
        }
        if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) || event.type == SDL_EVENT_KEY_UP) {
            keyStroke({.key = static_cast<int>(event.key.scancode),
                       .down = event.key.down,
                       .modifiers = modifiersOf(event.key.mod)});
        }
    }
    return open;
}

}  // namespace

void LauncherWindow::Closer::operator()(SDL_Window *window) const {
    SDL_DestroyWindow(window);
}

void LauncherWindow::Closer::operator()(SDL_Renderer *renderer) const {
    SDL_DestroyRenderer(renderer);
}

LauncherWindow::~LauncherWindow() {
    if (imguiReady_) {
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }
    joysticks_.stop();
    renderer_.reset();
    window_.reset();
    SDL_Quit();
}

bool LauncherWindow::open(const char *title) {
    // The icon in the launcher's exe (src/launcher/launcher.rc) for its window and taskbar button too.
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return false;
    }
    const float reported = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    const float scale = reported > 0.0f ? reported : 1.0f;  // 0: SDL cannot tell
    window_.reset(SDL_CreateWindow(title, static_cast<int>(static_cast<float>(kViewWidth) * scale),
                                   static_cast<int>(static_cast<float>(kViewHeight) * scale), 0));
    if (!window_) {
        return false;
    }
    fitToMonitor();
    renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
    if (!renderer_) {
        return false;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // nothing to remember between runs
    settings_ui::applyStyle(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window_.get(), renderer_.get());
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);  // not the first gamepad only
    ImGui_ImplSDLRenderer3_Init(renderer_.get());
    imguiReady_ = true;
    joysticks_.start(kJoystickCalls);
    return true;
}

// No taller than its monitor's room without the taskbar: at 125 % on a monitor 1080 pixels high it would go beyond it,
// with the button to play below the edge. The tab then scrolls (src/launcher/launcher_view.cpp).
void LauncherWindow::fitToMonitor() {
    SDL_Rect room{};
    int above = 0;
    int below = 0;
    int width = 0;
    int height = 0;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window_.get()), &room) ||
        !SDL_GetWindowBordersSize(window_.get(), &above, nullptr, &below, nullptr) ||
        !SDL_GetWindowSize(window_.get(), &width, &height)) {
        return;  // SDL cannot tell: as it is
    }
    const int fitting = fittingHeight(height, room.h, above + below);
    if (fitting < height) {
        SDL_SetWindowSize(window_.get(), width, fitting);
        SDL_SetWindowPosition(window_.get(), SDL_WINDOWPOS_CENTERED, room.y + above);
    }
}

// They are open only while the player chooses, as an open one wakes the window with each tremble of its axes.
void LauncherWindow::readJoysticks(settings_ui::SettingsView &tabs) {
    const JoystickUse use = tabs.choosingButtons() ? JoystickUse::choosing : JoystickUse::shown;
    if (joysticks_.read(use)) {
        tabs.joystickNames = joysticks_.names();
    }
    tabs.joysticksDown.assign(joysticks_.down().begin(), joysticks_.down().end());
}

void LauncherWindow::minimize() {
    SDL_MinimizeWindow(window_.get());
}

void LauncherWindow::restore() {
    SDL_RestoreWindow(window_.get());
    SDL_RaiseWindow(window_.get());
}

bool LauncherWindow::frame(const std::function<void()> &draw, const std::function<void(const KeyStroke &)> &keyStroke) {
    if (!handleEvents(joysticks_, keyStroke)) {
        return false;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    draw();
    ImGui::Render();
    SDL_RenderClear(renderer_.get());
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer_.get());
    SDL_RenderPresent(renderer_.get());
    return true;
}

}  // namespace dtvr::launcher
