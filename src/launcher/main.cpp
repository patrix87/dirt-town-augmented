// main.cpp - the launcher (Dirt Town VR.exe): checks that everything is there, starts the game with the mod, and
// saves a report when it does not work.
#include <filesystem>
#include <fstream>
#include <string>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "common/settings.h"
#include "common/text_file.h"
#include "common/utf8.h"
#include "launcher/game_options.h"
#include "launcher/game_start.h"
#include "launcher/launcher_view.h"
#include "launcher/launcher_window.h"
#include "launcher/report.h"
#include "launcher/steam_library.h"
#include "launcher/vr_runtime.h"
#include "launcher/windows_steam.h"
#include "launcher/windows_system.h"

namespace {

using namespace dtvr::launcher;

constexpr const char *kTitle = "Dirt Town VR";
constexpr Uint64 kStatusEveryMs = 1000;  // how often the checklist is brought up to date

LauncherStatus currentStatus(const std::filesystem::path &modDll) {
    LauncherStatus status;
    if (const auto steam = steamFolder()) {
        status.game = findSteamGame(*steam, kDirtTownAppId);
    }
    status.steamRunning = steamRunning();
    std::error_code ignored;
    status.modPresent =
        std::filesystem::exists(modDll, ignored) && std::filesystem::exists(modDll.parent_path() / "SDL3.dll", ignored);
    if (const auto manifest = activeRuntimeManifest()) {
        status.vrRuntime = runtimeName(*manifest);
    }
    return status;
}

// Beside the launcher, then shows the folder. Empty on success, otherwise why there is no report.
std::string saveReport(const LauncherStatus &status, const std::filesystem::path &modDll) {
    const std::filesystem::path folder = modDll.parent_path().parent_path();
    const std::filesystem::path file = folder / "DirtTownVR-report.txt";
    const auto manifest = activeRuntimeManifest();
    const std::string text = reportText({.version = DTVR_VERSION_TEXT,
                                         .status = status,
                                         .windows = windowsVersion(),
                                         .graphicsCards = graphicsCards(),
                                         .runtimeManifest = manifest ? dtvr::utf8(*manifest) : std::string(),
                                         .vrLayers = vrLayers(),
                                         .log = dtvr::readText(modDll.parent_path() / "DirtTownVR.log"),
                                         .personalFolder = personalFolder()});
    std::ofstream stream(file, std::ios::binary);
    stream << text;
    stream.close();
    if (!stream) {
        return "could not write " + dtvr::utf8(file);
    }
    return SDL_OpenURL(dtvr::utf8(folder).c_str()) ? std::string() : "the report is " + dtvr::utf8(file);
}

// Shows the window until the player closes it or the game has started.
void run(LauncherWindow &window, const std::filesystem::path &modDll) {
    const std::filesystem::path settingsFile = modDll.parent_path() / dtvr::kSettingsFile;
    LauncherView view{.status = currentStatus(modDll),
                      .settings = dtvr::loadSettings(settingsFile),
                      .version = DTVR_VERSION_TEXT,
                      .problem = {}};
    Uint64 checked = SDL_GetTicks();
    LauncherAction action = LauncherAction::None;
    while (window.frame([&] { action = drawLauncher(view); })) {
        if (SDL_GetTicks() - checked >= kStatusEveryMs) {
            view.status = currentStatus(modDll);
            checked = SDL_GetTicks();
        }
        if (action == LauncherAction::SaveSettings) {
            view.settings.eyes = dtvr::loadSettings(settingsFile).eyes;  // the mod may have written them since
            view.problem = dtvr::saveSettings(settingsFile, view.settings)
                               ? std::string()
                               : "could not write " + dtvr::utf8(settingsFile);
        }
        if (action == LauncherAction::SaveReport) {
            view.problem = saveReport(view.status, modDll);
        }
        if (action == LauncherAction::Start && view.status.game) {
            // The view in a cab does not follow the bucket with the mod; the one from outside does not either then.
            // Not being able to switch them off is no reason not to play.
            stopBucketFollowing(gameDataFolder());
            view.problem = startGame(planStart(view.status.game->folder, modDll));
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
