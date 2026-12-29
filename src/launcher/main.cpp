// main.cpp - the launcher (Dirt Town Augmented.exe): checks that everything is there, starts the game with the mod,
// and saves a report when it does not work.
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
#include "common/live_settings.h"
#include "common/performance_advice.h"
#include "common/play_record.h"
#include "common/settings.h"
#include "common/text_file.h"
#include "common/texts.h"
#include "common/upscalers.h"
#include "common/utf8.h"
#include "launcher/game_options.h"
#include "launcher/game_start.h"
#include "launcher/install_place.h"
#include "launcher/language_files.h"
#include "launcher/launcher_view.h"
#include "settings_ui/key_labels.h"
#include "launcher/launcher_window.h"
#include "launcher/release_check.h"
#include "launcher/release_notes.h"
#include "launcher/report.h"
#include "launcher/steam_library.h"
#include "launcher/update_download.h"
#include "launcher/update_file.h"
#include "launcher/update_panel.h"
#include "launcher/vr_runtime.h"
#include "launcher/windows_steam.h"
#include "launcher/windows_system.h"
#include "launcher/windows_web.h"
#include "steam/steam_folder.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, DTVR_VERSION_TEXT, DTVR_INSTALLER_ID, written by CMake

namespace {

using namespace dtvr::launcher;

constexpr const char *kTitle = DTVR_PRODUCT_NAME;
constexpr Uint64 kStatusEveryMs = 1000;  // how often the checklist is brought up to date

// vrChoice: the player's VR software (Settings::vrSoftware). Reads a few registry values and small files: not in every
// drawn frame. OpenXR itself is not asked, as that would start the VR software.
LauncherStatus currentStatus(const std::filesystem::path &modDll, const std::string &vrChoice) {
    LauncherStatus status;
    std::vector<std::filesystem::path> runtimes = registeredRuntimes();
    if (const auto steam = dtvr::steamFolder()) {
        status.game = findSteamGame(*steam, dtvr::kDirtTownAppId);
        if (const auto steamVr = steamVrManifest(*steam)) {
            runtimes.push_back(*steamVr);
        }
    }
    status.steamRunning = steamRunning();
    std::error_code ignored;
    status.modPresent =
        std::filesystem::exists(modDll, ignored) && std::filesystem::exists(modDll.parent_path() / "SDL3.dll", ignored);
    status.vr = vrSoftware(activeRuntimeManifest(), runtimes, vrChoice);
    return status;
}

// Beside the launcher, then shows the folder. Empty on success, otherwise why there is no report.
std::string saveReport(const LauncherStatus &status, const std::filesystem::path &modDll, const dtvr::Texts &texts) {
    const std::filesystem::path folder = modDll.parent_path().parent_path();
    const std::filesystem::path file = folder / "DirtTownAugmented-report.txt";
    const auto manifest = activeRuntimeManifest();
    const std::string text = reportText({.version = DTVR_VERSION_TEXT,
                                         .status = status,
                                         .windows = windowsVersion(),
                                         .graphicsCards = graphicsCards(),
                                         .activeManifest = manifest ? dtvr::utf8(*manifest) : std::string(),
                                         .vrLayers = vrLayers(),
                                         .log = dtvr::readText(modDll.parent_path() / "DirtTownAugmented.log"),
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
    view.tabs.texts =
        loadTexts(languageFolder, dtvr::chosenLanguage(view.tabs.settings.language, windowsLanguage(), codes));
}

// Starts the game, in VR with the player's VR software, or flat on the desktop; false when it did not start
// (view.problem says why).
bool start(LauncherView &view, const std::filesystem::path &modDll, bool flat, std::optional<GameProcess> &game) {
    // The view in a cab does not follow the bucket with the mod; the one from outside does not either then. Not being
    // able to switch them off is no reason not to play.
    if (!view.status.game) {
        return false;
    }
    stopBucketFollowing(gameDataFolder());
    const std::string why =
        startGame(planStart(view.status.game->folder, modDll, flat, manifestForGame(view.status.vr)), game);
    view.problem = why.empty() ? why : view.tabs.texts.of(dtvr::Text::gameDidNotStart, {{.name = "why", .value = why}});
    return why.empty();
}

// Whether a newer release is out, asked at start out of the window's way. Nothing is said when GitHub cannot be
// reached. Before that, on the same thread, what updates installed earlier left in the temporary folder goes.
std::future<std::optional<Release>> askLatestRelease() {
    return std::async(std::launch::async, [] {
        removeOldUpdates();
        const std::optional<std::string> answer = httpsText(kLatestReleaseUrl);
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
    std::optional<UpdateDownload> download;  // of the newer release's installer, once the player asked for it
    Uint64 checked = 0;
    std::optional<dtvr::PlayRecord> played;  // the last VR session that told enough
    dtvr::SteamVrSettings steamVr;           // now
    dtvr::Settings loaded;  // the file as the launcher last read or wrote it: what the player changed is told from it

    // The file into the tabs, as it is now.
    void reload() {
        loaded = dtvr::loadSettings(settingsFile);
        view.tabs.settings = loaded;
    }

    // The last VR session's measurements and SteamVR's settings, as their files are now.
    void readPlayed() {
        played = dtvr::loadPlayRecord(modDll.parent_path() / dtvr::kPlayRecordFile);
        steamVr = played && played->steamVr ? dtvr::readSteamVrSettings() : dtvr::SteamVrSettings{};
    }

    // The recommendations for the settings as the player has them now: some hundreds of additions.
    void advise() {
        const dtvr::Settings &settings = view.tabs.settings;
        const std::optional<dtvr::UpscalerSupport> &support = view.tabs.upscalers;
        view.tabs.advice =
            dtvr::adviceOf(played ? &*played : nullptr, {.setup = dtvr::setupOf(settings, steamVr.renderScale),
                                                         .headsetHz = steamVr.refreshHz,
                                                         .dlss = support && !support->dlss,
                                                         .fsr = support && !support->fsr});
    }

    // Whether the mod is in use, so that its files cannot be replaced: also by a game another launcher started.
    bool modInUse() const {
        return view.gameRunning || isLoaded(modDll);
    }

    // The panel about the newer release, as things are now.
    void showUpdate(UpdatePanel &panel) const {
        panel.installed = isInstalledCopy(installLocation(DTVR_INSTALLER_ID), modDll.parent_path().parent_path());
        panel.gameRunning = modInUse();
        panel.problem.clear();
        panel.open = true;
    }

    // Once a frame: how far the download of an update is, if there is one, and at its end the installer started. False
    // once it is: the launcher is to close then, for its files to be replaced.
    bool followDownload() {
        if (!download || !view.update) {
            return true;
        }
        UpdatePanel &panel = *view.update;
        panel.progress = download->progress();
        if (!download->finished()) {
            return true;
        }
        const DownloadResult result = download->result();
        panel.gameRunning = modInUse();
        if (result == DownloadResult::ready && !panel.gameRunning && download->run()) {
            return false;
        }
        download.reset();  // with the file
        panel.progress.reset();
        panel.cancelling = false;
        // The panel says by itself that the game runs, when that is why.
        panel.problem =
            result == DownloadResult::ready && panel.gameRunning ? std::string() : view.tabs.texts.of(wordsFor(result));
        return true;
    }

    // Once a frame: the checklist, the answers about the latest release and the graphics cards, the game's end.
    void update(LauncherWindow &window) {
        if (SDL_GetTicks() - checked >= kStatusEveryMs) {
            if (game) {
                reload();  // as the game's menu leaves them, read-only here
            }
            view.status = currentStatus(modDll, view.tabs.settings.vrSoftware);
            checked = SDL_GetTicks();
            readPlayed();
            if (view.update && view.update->open) {
                view.update->gameRunning = modInUse();
            }
        }
        if (latest && latest->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            const std::optional<Release> release = latest->get();
            latest.reset();
            if (release && isNewer(release->version, view.version)) {
                view.update.emplace();
                view.update->release = *release;
                view.update->notes = plainNotes(release->notes);
            }
        }
        if (upscalers && upscalers->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            view.tabs.upscalers = upscalers->get();
            upscalers.reset();
        }
        if (game && !game->running()) {
            game.reset();
            view.gameRunning = false;
            reload();  // the game may have changed some (F6, Change View, the eyes)
            readPlayed();
            window.restore();
        }
        advise();
    }

    // What the player asked for about the newer release.
    void actOnUpdate(LauncherAction action, UpdatePanel &panel) {
        const Release &release = panel.release;
        if (action == LauncherAction::ShowUpdate) {
            showUpdate(panel);
        } else if (action == LauncherAction::OpenReleasePage) {
            SDL_OpenURL(releasePage(release.version).c_str());
        } else if (action == LauncherAction::CancelUpdate && download) {
            download->cancel();
            panel.cancelling = true;
        } else if (action == LauncherAction::Update && !download && release.installer) {
            panel.problem.clear();
            download.emplace(release.version, *release.installer);
            panel.progress = 0.0f;
        }
    }

    // What the player asked for. False once the launcher is done: the game started, and it is not to stay open.
    bool act(LauncherAction action, LauncherWindow &window) {
        switch (action) {
            case LauncherAction::ShowUpdate:
            case LauncherAction::Update:
            case LauncherAction::CancelUpdate:
            case LauncherAction::OpenReleasePage:
                if (view.update) {
                    actOnUpdate(action, *view.update);
                }
                break;
            case LauncherAction::SaveSettings: {
                // Only what the player changed here, over the file as it is now: the mod may have written it since,
                // also in a game this launcher did not start. While the game runs, only the launcher's own options
                // can change here: the game's menu has the rest.
                view.tabs.settings =
                    dtvr::launcherChanges(loaded, view.tabs.settings, dtvr::loadSettings(settingsFile));
                chooseTexts(view, modDll.parent_path() / dtvr::kLanguageFolder);  // the player may have chosen another
                const bool saved = dtvr::saveSettings(settingsFile, view.tabs.settings);
                if (saved) {
                    loaded = view.tabs.settings;  // else the change is tried again with the next one
                }
                view.problem = saved ? std::string()
                                     : view.tabs.texts.of(dtvr::Text::couldNotWrite,
                                                          {{.name = "file", .value = dtvr::utf8(settingsFile)}});
                break;
            }
            case LauncherAction::SaveReport:
                view.problem = saveReport(view.status, modDll, view.tabs.texts);
                break;
            case LauncherAction::StartVr:
            case LauncherAction::StartDesktop:
                if (!game && start(view, modDll, action == LauncherAction::StartDesktop, game)) {
                    if (!view.tabs.settings.launcherStaysOpen) {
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

// What is printed on the keys of the player's keyboard, from SDL's keymap.
dtvr::settings_ui::KeyLabels keyLabels() {
    return dtvr::settings_ui::keyLabels([](int code) {
        return SDL_GetKeyName(SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code), SDL_KMOD_NONE, false));
    });
}

// Shows the window until the player closes it or the game has started; with the option, it waits while the game runs
// and comes back when it closes.
void run(LauncherWindow &window, const std::filesystem::path &modDll) {
    const std::filesystem::path settingsFile = modDll.parent_path() / dtvr::kSettingsFile;
    Session session{.modDll = modDll,
                    .settingsFile = settingsFile,
                    .view = {.status = {},
                             .tabs = {},
                             .version = DTVR_VERSION_TEXT,
                             .problem = {},
                             .gameRunning = false,
                             .update = {},
                             .languages = {}},
                    .latest = askLatestRelease(),
                    .upscalers = askUpscalers(modDll.parent_path()),
                    .game = {},
                    .download = {},
                    .checked = SDL_GetTicks(),
                    .played = {},
                    .steamVr = {},
                    .loaded = {}};
    session.reload();
    session.view.status = currentStatus(modDll, session.view.tabs.settings.vrSoftware);
    session.readPlayed();
    session.advise();
    chooseTexts(session.view, modDll.parent_path() / dtvr::kLanguageFolder);
    LauncherAction action = LauncherAction::None;
    session.view.tabs.keyLabels = keyLabels();
    dtvr::KeyChooser chooser;
    const auto pressed = [&session, &chooser](const dtvr::KeyStroke &stroke) {
        if (const std::optional<dtvr::KeyCombo> combo = chooser.stroke(stroke)) {
            session.view.tabs.keyPressed = combo;
        }
    };
    const auto draw = [&] {
        const dtvr::settings_ui::SettingsView &tabs = session.view.tabs;
        const bool chose = tabs.choosingButtons();
        window.readJoysticks(session.view.tabs);
        action = drawLauncher(session.view);
        if (tabs.choosingButtons() != chose) {
            window.readJoysticks(session.view.tabs);  // opened now: the next frame may be a while after the click
        }
    };
    while (window.frame(draw, pressed)) {
        session.view.tabs.keyPressed.reset();
        session.update(window);
        if (!session.act(action, window) || !session.followDownload()) {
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
    run(window, dtvr::pathFromUtf8(folder) / "mod" / "DirtTownAugmented.dll");
    return 0;
}
