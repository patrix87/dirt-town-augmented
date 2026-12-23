// main.cpp - the launcher (Dirt Town VR.exe): checks that everything is there, starts the game with the mod, and
// saves a report when it does not work.
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <future>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "common/settings.h"
#include "common/text_file.h"
#include "common/texts.h"
#include "common/upscalers.h"
#include "common/utf8.h"
#include "launcher/game_options.h"
#include "launcher/game_start.h"
#include "launcher/language_files.h"
#include "launcher/launcher_view.h"
#include "launcher/launcher_window.h"
#include "launcher/release_check.h"
#include "launcher/report.h"
#include "launcher/steam_library.h"
#include "launcher/vr_runtime.h"
#include "launcher/windows_steam.h"
#include "launcher/windows_system.h"
#include "launcher/windows_web.h"
#include "dtvr_version.h"  // DTVR_VERSION_TEXT, written by CMake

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
std::string saveReport(const LauncherStatus &status, const std::filesystem::path &modDll, const dtvr::Texts &texts) {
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
        return texts.of(dtvr::Text::couldNotWrite, {{.name = "file", .value = dtvr::utf8(file)}});
    }
    return SDL_OpenURL(dtvr::utf8(folder).c_str())
               ? std::string()
               : texts.of(dtvr::Text::reportSaved, {{.name = "file", .value = dtvr::utf8(file)}});
}

// The words for the player's choice of language, or Windows' own.
void chooseTexts(LauncherView &view, const std::filesystem::path &languageFolder) {
    view.languages = languageFiles(languageFolder);
    std::vector<std::string> codes;
    codes.reserve(view.languages.size());
    for (const LanguageFile &file : view.languages) {
        codes.push_back(file.code);
    }
    view.texts = loadTexts(languageFolder, dtvr::chosenLanguage(view.settings.language, windowsLanguage(), codes));
}

// Starts the game; false when it did not start (view.problem says why).
bool start(LauncherView &view, const std::filesystem::path &modDll, std::optional<GameProcess> &game, bool flat) {
    // The view in a cab does not follow the bucket with the mod; the one from outside does not either then. Not being
    // able to switch them off is no reason not to play.
    if (!view.status.game) {
        return false;
    }
    stopBucketFollowing(gameDataFolder());
    const std::string why = startGame(planStart(view.status.game->folder, modDll, flat), game);
    view.problem = why.empty() ? why : view.texts.of(dtvr::Text::gameDidNotStart, {{.name = "why", .value = why}});
    return why.empty();
}

// Whether a newer release is out, asked at start out of the window's way. Nothing is said when GitHub cannot be
// reached.
std::future<std::optional<Release>> askLatestRelease() {
    return std::async(std::launch::async, [] {
        const std::optional<std::string> answer = httpsGet(kLatestReleaseHost, kLatestReleasePath);
        return answer ? parseLatestRelease(*answer) : std::nullopt;
    });
}

// Which of NVIDIA's and AMD's smoothing this PC can run, from its graphics cards and the mod's files, asked at start
// out of the window's way: DXGI loads the cards' drivers' parts, tens of milliseconds the first time. No device is
// made, and none of their libraries is loaded: NVIDIA's takes two to three seconds to start, and the mod tells the rest
// in its log.
std::future<dtvr::UpscalerSupport> askUpscalers(const std::filesystem::path &modFolder) {
    return std::async(std::launch::async, [dlss = modFolder / dtvr::kDlssFile,
                                           loader = modFolder / dtvr::kFsrLoaderFile,
                                           upscaler = modFolder / dtvr::kFsrUpscalerFile] {
        std::error_code ignored;
        const bool dlssFiles = std::filesystem::exists(dlss, ignored);
        const bool fsrFiles = std::filesystem::exists(loader, ignored) && std::filesystem::exists(upscaler, ignored);
        return dtvr::upscalerSupport(graphicsAdapters(), dlssFiles, fsrFiles);
    });
}

// What the launcher holds while its window is open.
struct Session {
    std::filesystem::path modDll;
    std::filesystem::path settingsFile;
    LauncherView view;
    std::optional<std::future<std::optional<Release>>> latest;
    std::optional<std::future<dtvr::UpscalerSupport>> upscalers;
    std::optional<GameProcess> game;
    Uint64 checked = 0;

    // Once a frame: the checklist, the answers about the latest release and the graphics cards, the game's end.
    void update(LauncherWindow &window) {
        if (SDL_GetTicks() - checked >= kStatusEveryMs) {
            view.status = currentStatus(modDll);
            checked = SDL_GetTicks();
        }
        if (latest && latest->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const std::optional<Release> release = latest->get();
            latest.reset();
            if (release && isNewer(release->version, view.version)) {
                view.update = release;
            }
        }
        if (upscalers && upscalers->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            view.upscalers = upscalers->get();
            upscalers.reset();
        }
        if (game && !game->running()) {
            game.reset();
            view.gameRunning = false;
            view.settings = dtvr::loadSettings(settingsFile);  // the game may have changed some (F6, F7, the eyes)
            window.restore();
        }
    }

    // What the player asked for. False once the launcher is done: the game started, and it is not to stay open.
    bool act(LauncherAction action, LauncherWindow &window) {
        switch (action) {
            case LauncherAction::OpenUpdate:
                if (view.update) {
                    SDL_OpenURL(view.update->page.c_str());
                }
                break;
            case LauncherAction::SaveSettings: {
                const dtvr::Settings written = dtvr::loadSettings(settingsFile);  // the mod may have written them since
                view.settings.eyes = written.eyes;
                view.settings.mirrors = written.mirrors;
                chooseTexts(view, modDll.parent_path() / dtvr::kLanguageFolder);  // the player may have chosen another
                view.problem = dtvr::saveSettings(settingsFile, view.settings)
                                   ? std::string()
                                   : view.texts.of(dtvr::Text::couldNotWrite,
                                                   {{.name = "file", .value = dtvr::utf8(settingsFile)}});
                break;
            }
            case LauncherAction::SaveReport:
                view.problem = saveReport(view.status, modDll, view.texts);
                break;
            case LauncherAction::Start:
            case LauncherAction::StartFlat:
                if (!game && start(view, modDll, game, action == LauncherAction::StartFlat)) {
                    if (!view.settings.launcherStaysOpen) {
                        return false;
                    }
                    view.gameRunning = true;
                    window.minimize();
                }
                break;
            case LauncherAction::None:
                break;
        }
        return true;
    }
};

// Shows the window until the player closes it or the game has started; with the option, it waits while the game runs
// and comes back when it closes.
// What is printed on the keys of the player's keyboard that move between layouts: letters and signs, and the
// extra key of ISO keyboards. SDL tells it from the layout Windows has now; a key it names as the mod does, or not
// at all, keeps the mod's name.
KeyLabels keyLabels() {
    // SDL's scancodes: the letters, the signs, the ISO key. Not the digits: AZERTY's type signs without Shift.
    constexpr std::array<std::pair<int, int>, 3> kRanges{{{4, 29}, {45, 56}, {100, 100}}};
    KeyLabels labels;
    for (const auto &[first, last] : kRanges) {
        for (int code = first; code <= last; code++) {
            const SDL_Keycode key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code), SDL_KMOD_NONE, false);
            const char *name = SDL_GetKeyName(key);
            if (name != nullptr && name[0] != '\0' && name != dtvr::keyName(code)) {
                labels.emplace(code, name);
            }
        }
    }
    return labels;
}

void run(LauncherWindow &window, const std::filesystem::path &modDll) {
    const std::filesystem::path settingsFile = modDll.parent_path() / dtvr::kSettingsFile;
    Session session{.modDll = modDll,
                    .settingsFile = settingsFile,
                    .view = {.status = currentStatus(modDll),
                             .settings = dtvr::loadSettings(settingsFile),
                             .version = DTVR_VERSION_TEXT,
                             .problem = {},
                             .gameRunning = false,
                             .choosingKey = {},
                             .choosingPad = false,
                             .padCapture = {},
                             .keyPressed = {},
                             .keyLabels = {},
                             .update = {},
                             .upscalers = {},
                             .texts = {},
                             .languages = {}},
                    .latest = askLatestRelease(),
                    .upscalers = askUpscalers(modDll.parent_path()),
                    .game = {},
                    .checked = SDL_GetTicks()};
    chooseTexts(session.view, modDll.parent_path() / dtvr::kLanguageFolder);
    LauncherAction action = LauncherAction::None;
    session.view.keyLabels = keyLabels();
    const auto pressed = [&session](int code, std::uint8_t modifiers) {
        if (const std::optional<dtvr::KeyCombo> combo = dtvr::chosenKey(code, modifiers)) {
            session.view.keyPressed = combo;
        }
    };
    while (window.frame([&] { action = drawLauncher(session.view); }, pressed)) {
        session.view.keyPressed.reset();
        session.update(window);
        if (!session.act(action, window)) {
            return;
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
