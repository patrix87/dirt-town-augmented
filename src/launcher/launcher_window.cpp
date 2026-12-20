// launcher_window.cpp - opening, drawing and closing the launcher's window.
#include "launcher/launcher_window.h"
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <imgui.h>
#include "launcher/launcher_view.h"

namespace dtvr::launcher {
namespace {

// Without input the window is redrawn this often: enough to follow Steam starting, next to no processor time.
constexpr Sint32 kIdleWaitMs = 250;

// Handles every waiting event; false when one of them closes the window.
bool handleEvents() {
    bool open = true;
    SDL_Event event;
    for (bool more = SDL_WaitEventTimeout(&event, kIdleWaitMs); more; more = SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        open = open && event.type != SDL_EVENT_QUIT;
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
    renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
    if (!renderer_) {
        return false;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // nothing to remember between runs
    applyStyle(scale);
    ImGui_ImplSDL3_InitForSDLRenderer(window_.get(), renderer_.get());
    ImGui_ImplSDLRenderer3_Init(renderer_.get());
    imguiReady_ = true;
    return true;
}

void LauncherWindow::minimize() {
    SDL_MinimizeWindow(window_.get());
}

void LauncherWindow::restore() {
    SDL_RestoreWindow(window_.get());
    SDL_RaiseWindow(window_.get());
}

bool LauncherWindow::frame(const std::function<void()> &draw) {
    if (!handleEvents()) {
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
