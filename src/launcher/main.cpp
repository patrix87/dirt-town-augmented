// main.cpp - the launcher (Dirt Town VR.exe): checks that everything is there and starts the game with the mod.
#include <filesystem>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "common/utf8.h"
#include "launcher/game_start.h"
#include "launcher/launcher_view.h"
#include "launcher/launcher_window.h"
#include "launcher/steam_library.h"
#include "launcher/windows_steam.h"

namespace {

using namespace dtvr::launcher;

constexpr const char *kTitle = "Dirt Town VR";
constexpr Uint64 kStatusEveryMs = 1000;  // how often the checklist is brought up to date

LauncherStatus currentStatus(const std::filesystem::path &modDll) {
    LauncherStatus status;
    if (const auto steam = steamFolder()) {
        status.gameFolder = findSteamGame(*steam, kDirtTownAppId);
    }
    status.steamRunning = steamRunning();
    std::error_code ignored;
    status.modPresent =
        std::filesystem::exists(modDll, ignored) && std::filesystem::exists(modDll.parent_path() / "SDL3.dll", ignored);
    return status;
}

// Shows the window until the player closes it or the game has started.
void run(LauncherWindow &window, const std::filesystem::path &modDll) {
    LauncherView view{.status = currentStatus(modDll), .version = DTVR_VERSION_TEXT, .problem = {}};
    Uint64 checked = SDL_GetTicks();
    bool start = false;
    while (window.frame([&] { start = drawLauncher(view); })) {
        if (SDL_GetTicks() - checked >= kStatusEveryMs) {
            view.status = currentStatus(modDll);
            checked = SDL_GetTicks();
        }
        if (start && view.status.gameFolder) {
            view.problem = startGame(planStart(*view.status.gameFolder, modDll));
            if (view.problem.empty()) {
                return;
            }
        }
    }
}

}  // namespace

int main(int /*argc*/, char ** /*argv*/) {
    LauncherWindow window;
    if (!window.open(kTitle)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, SDL_GetError(), nullptr);
        return 1;
    }
    const char *folder = SDL_GetBasePath();  // the launcher's own folder
    if (folder == nullptr) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, SDL_GetError(), nullptr);
        return 1;
    }
    run(window, dtvr::pathFromUtf8(folder) / "mod" / "DirtTownVR.dll");
    return 0;
}
