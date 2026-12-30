// launcher_preview.cpp - draws the launcher's view into PNG files, without a window: to look at it, and for CI to check
// that it draws. Writes launcher_ready.png (the Comfort tab), launcher_graphics.png, launcher_keys.png (the Controls
// tab, with the game running: read-only), launcher_desktop.png (no VR software installed) and launcher_not_ready.png
// into the current folder, the Camera and the Quality of Life tab (launcher_camera.png, launcher_quality.png), the
// Graphics tab with Advanced open too (launcher_graphics_advanced.png), and given the folder of the language files,
// each tab in each translation (launcher_ready_fr.png, launcher_graphics_fr.png, launcher_keys_fr.png,
// launcher_choosing_fr.png...), to see that it fits; and over it the panel about a newer version (launcher_update.png,
// launcher_update_fr.png..., and launcher_update_zip.png for a copy the player unzipped), or, in
// the version without updates, about the installer (launcher_get_installer.png, launcher_get_installer_fr.png...); and
// the mod's in-game menu, each of its tabs at its layout's size (menu_comfort.png, menu_graphics.png, menu_keys.png,
// menu_camera.png, menu_quality.png, menu_graphics_advanced.png, and menu_comfort_fr.png...), and the performance view
// without and with its legend (performance.png, performance_legend.png, performance_fr.png...). And in English the
// clean pictures that tools/readme_images.py lays out for the README: the launcher (page_launcher.png) and each tab of
// the menu with its advanced settings open, as high as it needs (page_comfort.png, page_camera.png, page_graphics.png,
// page_controls.png, page_quality.png).
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <imgui.h>
#include "dtvr_version.h"  // DTVR_LAST_RELEASE, written by CMake
#include "launcher/language_files.h"
#include "launcher/launcher_view.h"
#include "launcher/release_notes.h"
#include "launcher/update_panel.h"
#include "menu/performance_window.h"
#include "settings_ui/settings_tabs.h"
#include "settings_ui/style.h"

namespace {

using dtvr::launcher::LauncherView;
using dtvr::settings_ui::SettingsTab;

constexpr int kScale = 2;                   // drawn as on a 200 % display, to judge the details
constexpr int kFrames = 3;                  // Dear ImGui settles its layout in the first frames
constexpr float kFrameTime = 1.0f / 60.0f;  // seconds
constexpr int kMonitorHz = 144;             // of the monitor the menu says it is on

struct SurfaceCloser {
    void operator()(SDL_Surface *surface) const {
        SDL_DestroySurface(surface);
    }
};

struct RendererCloser {
    void operator()(SDL_Renderer *renderer) const {
        SDL_DestroyRenderer(renderer);
    }
};

// What is behind the drawing: the middle of a picture of the game, as high as the drawing, or a plain colour.
void drawBehind(SDL_Renderer *renderer, SDL_Surface *surface, SDL_Surface *picture) {
    const ImVec4 &plain = dtvr::settings_ui::kBackground;
    SDL_SetRenderDrawColorFloat(renderer, plain.x, plain.y, plain.z, 1.0f);
    SDL_RenderClear(renderer);
    SDL_FlushRenderer(renderer);
    if (picture != nullptr) {
        const int width = picture->h * surface->w / surface->h;
        const SDL_Rect middle{(picture->w - width) / 2, 0, width, picture->h};
        SDL_BlitSurfaceScaled(picture, &middle, surface, nullptr, SDL_SCALEMODE_LINEAR);
    }
}

// Draws a picture of so many pixels at 100 % into the file, with draw in each frame; without a file, only draws it.
// Whether it could. draw: whether the tab shown fits. overGame: as the in-game menu's glass, over the picture of the
// game the environment names in DTVR_PREVIEW_BEHIND (a PNG file), or over a plain colour; showGame: false for a
// picture that must be the same whatever the environment says.
template <class Draw>
bool saveDrawing(int layoutWidth, int layoutHeight, const char *file, bool overGame, Draw draw, bool showGame = true) {
    const int width = layoutWidth * kScale;
    const int height = layoutHeight * kScale;
    const std::unique_ptr<SDL_Surface, SurfaceCloser> surface(SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32));
    const std::unique_ptr<SDL_Renderer, RendererCloser> renderer(surface ? SDL_CreateSoftwareRenderer(surface.get())
                                                                         : nullptr);
    if (!renderer) {
        return false;
    }
    ImGui::CreateContext();
    ImGuiIO &input = ImGui::GetIO();
    input.IniFilename = nullptr;
    input.DisplaySize = {static_cast<float>(width), static_cast<float>(height)};
    input.DeltaTime = kFrameTime;
    dtvr::settings_ui::applyStyle(static_cast<float>(kScale));
    ImGui_ImplSDLRenderer3_Init(renderer.get());
    if (overGame) {
        dtvr::settings_ui::setGlass();
    }
    const char *const behindFile = overGame && showGame ? SDL_getenv("DTVR_PREVIEW_BEHIND") : nullptr;
    const std::unique_ptr<SDL_Surface, SurfaceCloser> behind(behindFile != nullptr ? SDL_LoadPNG(behindFile) : nullptr);
    bool fits = true;
    for (int i = 0; i < kFrames; i++) {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui::NewFrame();
        fits = draw();
        ImGui::Render();
        drawBehind(renderer.get(), surface.get(), behind.get());
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
        SDL_RenderPresent(renderer.get());
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    if (!fits) {
        return SDL_SetError("a tab or a panel does not fit in the window, or fits where it is to scroll (%s)",
                            file != nullptr ? file : "not ready");
    }
    return file == nullptr || SDL_SavePNG(surface.get(), file);
}

// Draws the view into the file; without a file, only draws it. Not when the tab shown does not fit in the window, or
// the name of the VR software in what the tabs' names leave of their row.
bool savePreview(LauncherView view, const char *file) {
    return saveDrawing(dtvr::launcher::kViewWidth, dtvr::launcher::kViewHeight, file, false, [&view] {
        dtvr::launcher::drawLauncher(view);
        return !view.tabs.tabScrolls && !view.vrSoftwareCut;
    });
}

// Of the window on a monitor 1080 pixels high at a display scale of 125 %, where it is made less tall
// (LauncherWindow::fitToMonitor), pixels at 100 %.
constexpr int kShortHeight = 777;

// The view in that window: the tab scrolls, with the buttons to play under it.
bool saveShort(LauncherView view, const char *file) {
    return saveDrawing(dtvr::launcher::kViewWidth, kShortHeight, file, false, [&view] {
        dtvr::launcher::drawLauncher(view);
        return view.tabs.tabScrolls;
    });
}

// The panel about a newer version, over the Comfort tab, its notes long enough to scroll. installed: by the installer,
// or unzipped by the player.
dtvr::launcher::UpdatePanel usualUpdate(bool installed) {
    constexpr std::uint64_t kInstallerBytes = 32254401;  // 1.0.0's
    constexpr std::string_view kNotes = R"(## Dirt Town Augmented 1.3.0

**Mirrors** are faster now, and the launcher can install a new version by itself.

## New

- **Update button:** the launcher shows what is new, and installs it when you say so. Your settings are kept.
- **Mirrors:** each of them can be turned with its own keys, [as before](https://github.com/), and their picture is sharper:
  - on the left and the right
  - in the middle
- `F2` shows the performance view, with a legend.

## Fixed

- The seat bounced twice when the game was started from the desktop and the headset was put on in the middle of it.
- The horizon stayed tilted after a restart.
- Outlines were missing on the bucket at some distances.
- A key pressed in the menu was sometimes seen by the game too.

## Known issues

- A mirror turned very far may miss some ground at its edge.
- The chain's pointer points at the ground.

Something wrong? Press **Save Bug Report** and open an [issue](https://github.com/).
)";
    return {.release = {.version = "1.3.0",
                        .notes = {},
                        .installer = dtvr::launcher::ExpectedFile{.size = kInstallerBytes, .sha256 = {}}},
            .notes = dtvr::launcher::plainNotes(kNotes),
            .open = true,
            .installed = installed,
            .gameRunning = false,
            .progress = {},
            .cancelling = false,
            .problem = {},
            .fits = true};
}

// Not when something of the panel but its notes does not fit in it.
bool savePanel(LauncherView view, const dtvr::launcher::UpdatePanel &panel, int height, const char *file) {
    view.update = panel;
    return saveDrawing(dtvr::launcher::kViewWidth, height, file, false, [&view] {
        dtvr::launcher::drawLauncher(view);
        return view.update->fits;
    });
}

// The panel in the view's language into the file, and drawn in each of its other states: unzipped by the player, during
// a download, and with the longest of what it may say, also in the least tall window.
bool saveUpdate(const LauncherView &view, const std::string &file) {
    constexpr int kHeight = dtvr::launcher::kViewHeight;
    const dtvr::Texts &texts = view.tabs.texts;
    dtvr::launcher::UpdatePanel byHand = usualUpdate(true);
    byHand.release.installer.reset();
    dtvr::launcher::UpdatePanel downloading = usualUpdate(true);
    downloading.progress = 0.5f;
    dtvr::launcher::UpdatePanel failed = usualUpdate(true);
    failed.problem = texts.of(dtvr::Text::updateNoDownload);
    dtvr::launcher::UpdatePanel inGame = usualUpdate(true);
    inGame.gameRunning = true;
    inGame.problem = texts.of(dtvr::Text::updateNotStarted);
    return savePanel(view, usualUpdate(true), kHeight, file.c_str()) &&
           savePanel(view, usualUpdate(false), kHeight, nullptr) && savePanel(view, byHand, kHeight, nullptr) &&
           savePanel(view, downloading, kHeight, nullptr) && savePanel(view, failed, kShortHeight, nullptr) &&
           savePanel(view, inGame, kHeight, nullptr);
}

// The Nexus Mods version's link and panel about the installer into the file, and in the least tall window. Not when it
// does not fit in it.
bool saveInstallerPanel(LauncherView view, const std::string &file) {
    view.installer = dtvr::launcher::InstallerPanel{.open = true, .fits = true};
    const auto draw = [&view] {
        dtvr::launcher::drawLauncher(view);
        return view.installer->fits;
    };
    return saveDrawing(dtvr::launcher::kViewWidth, dtvr::launcher::kViewHeight, file.c_str(), false, draw) &&
           saveDrawing(dtvr::launcher::kViewWidth, kShortHeight, nullptr, false, draw);
}

// The recommendations after a session at 144 Hz that only 90 Hz fits.
dtvr::Advice usualAdvice() {
    const dtvr::Advice usual{
        .state = dtvr::Advice::State::ready,
        .pace = dtvr::Advice::Pace::full,
        .rateHz = 90,
        .heldPercent = 98,
        .anyRate = false,
        .steamVr = true,
        .tooHighHz = 144,
        .tooHighPercent = 11,
        .targetHz = 144,
        .limit = dtvr::Limit::graphics,
        .suggestions = {dtvr::Suggestion{.remedy = dtvr::Remedy::steamVrScale, .from = 150},
                        dtvr::Suggestion{.remedy = dtvr::Remedy::upscaler, .smoothing = dtvr::Smoothing::dlssQuality}}};
    return usual;
}

// The longest they get.
dtvr::Advice longestAdvice() {
    dtvr::Advice advice = usualAdvice();
    advice.pace = dtvr::Advice::Pace::half;
    advice.anyRate = true;
    advice.limit = dtvr::Limit::both;
    advice.suggestions[1] =
        dtvr::Suggestion{.remedy = dtvr::Remedy::upscaler, .smoothing = dtvr::Smoothing::dlssPerformance};
    return advice;
}

// With Advanced open, and settings in it other than the defaults, which the button under them puts back; the outlines'
// widths differ, which the Outline Width in sight says.
dtvr::Settings withAdvanced(dtvr::Settings settings) {
    dtvr::ModeSettings &inVr = settings.modes[dtvr::PlayMode::vr];
    settings.showAdvanced = true;
    settings.lookUpOnFoot = true;
    settings.improvedMirrors = true;
    inVr.outlineMachines = dtvr::kLeastOutline;
    inVr.outlineWhite = dtvr::kMostOutline;
    return settings;
}

// The line at the foot of the in-game menu, with the key it has unless the player changes it.
std::string menuHint(const dtvr::settings_ui::SettingsView &tabs) {
    return tabs.texts.of(dtvr::Text::menuHint, {{.name = "key", .value = "F3"}});
}

// The mod's in-game menu on these tabs, in a game started with the same settings, each tab into a file named after it
// and the language's code (none for English), Graphics with Advanced open too. Not when a tab does not fit
// in the menu; Graphics with Advanced open may scroll, as it does with a line in it about a smoothing that cannot run.
bool saveMenus(dtvr::settings_ui::SettingsView tabs, const std::string &code) {
    struct Picture {
        SettingsTab tab;
        const char *name;
        bool advanced;
        bool mayScroll;
    };

    constexpr std::array<Picture, 6> kPictures{
        {{.tab = SettingsTab::comfort, .name = "comfort", .advanced = false, .mayScroll = false},
         {.tab = SettingsTab::graphics, .name = "graphics", .advanced = false, .mayScroll = false},
         {.tab = SettingsTab::keybinds, .name = "keys", .advanced = false, .mayScroll = false},
         {.tab = SettingsTab::qualityOfLife, .name = "quality", .advanced = false, .mayScroll = false},
         {.tab = SettingsTab::camera, .name = "camera", .advanced = true, .mayScroll = false},
         {.tab = SettingsTab::graphics, .name = "graphics_advanced", .advanced = true, .mayScroll = true}}};
    const dtvr::Settings closed = tabs.settings;
    tabs.monitorHz = kMonitorHz;
    tabs.started = tabs.settings;
    tabs.choosingKey.reset();
    tabs.playing = dtvr::PlayMode::vr;  // its column marked
    // In a cab with mirrors, the offset and the mirrors moved: the longest the Comfort tab gets.
    constexpr dtvr::Vector3 kOffset{0.05, -0.1, -0.25};
    constexpr dtvr::Vector3 kTurned{-12.0, 4.0, 0.0};
    tabs.place = dtvr::settings_ui::CurrentPlace{.machine = "excavator_small",
                                                 .offset = kOffset,
                                                 .mirrors = {kTurned, kTurned, kTurned},
                                                 .hasMirrors = true,
                                                 .mode = dtvr::PlayMode::vr,
                                                 .resetOffset = false,
                                                 .resetMirrors = false};
    const std::string hint = menuHint(tabs);
    for (const Picture &picture : kPictures) {
        tabs.tab = picture.tab;
        tabs.settings = picture.advanced ? withAdvanced(closed) : closed;
        const std::string file = std::string("menu_") + picture.name + (code.empty() ? "" : "_" + code) + ".png";
        const bool saved = saveDrawing(dtvr::settings_ui::kMenuWidth, dtvr::settings_ui::kMenuHeight, file.c_str(),
                                       true, [&tabs, &hint, &picture] {
                                           dtvr::settings_ui::drawMenuWindow(tabs, hint);
                                           return !tabs.tabScrolls || picture.mayScroll;
                                       });
        if (!saved) {
            return false;
        }
    }
    tabs.settings = closed;
    tabs.tab = SettingsTab::comfort;
    tabs.advice = longestAdvice();
    return saveDrawing(dtvr::settings_ui::kMenuWidth, dtvr::settings_ui::kMenuHeight, nullptr, true, [&tabs, &hint] {
        dtvr::settings_ui::drawMenuWindow(tabs, hint);
        return !tabs.tabScrolls;
    });
}

// Seconds of play at 144 Hz with something of everything the performance view shows: frames in time, close to the limit
// and over it, dropped ones, and a machine that turns.
dtvr::PerformanceStats usualPlay() {
    constexpr double kPeriodMs = 1000.0 / 144.0;
    constexpr int kFrameCount = 700;
    constexpr int kHeavyEvery = 97;      // frames
    constexpr double kTurnStep = 0.004;  // radians
    dtvr::PerformanceStats stats;
    for (int i = 0; i < kFrameCount; i++) {
        const double wave = std::sin(static_cast<double>(i) * 0.05);
        const bool heavy = i % kHeavyEvery == 0;
        const dtvr::FrameSample frame{.intervalMs = heavy ? 2.0 * kPeriodMs : kPeriodMs,
                                      .processorMs = 3.6 + 0.5 * wave + (heavy ? 4.5 : 0.0),
                                      .modMs = 0.4,
                                      .graphicsMs = 5.4 + 0.9 * wave + (heavy ? 2.5 : 0.0),
                                      .graphicsModMs = 0.7,
                                      .budgetMs = kPeriodMs,
                                      .dropped = heavy ? 1 : 0,
                                      .late = false,
                                      .turnStep = kTurnStep * (1.0 + 0.03 * wave)};
        stats.add(frame);
    }
    return stats;
}

// The performance view without and with its legend, over the game. Not when its words do not fit in it.
bool savePerformance(const dtvr::Texts &texts, const std::string &code) {
    const dtvr::PerformanceStats stats = usualPlay();
    const dtvr::menu::PerformanceLines lines = dtvr::menu::performanceLines(stats, texts);
    const std::string end = (code.empty() ? "" : "_" + code) + ".png";
    const auto save = [&](const std::string &file, float height, const dtvr::Texts *legend) {
        return saveDrawing(static_cast<int>(dtvr::menu::kPerformanceWidth), static_cast<int>(height), file.c_str(),
                           true, [&] {
                               dtvr::menu::setPerformanceLook(static_cast<float>(kScale));
                               return dtvr::menu::drawPerformanceWindow(lines, stats, legend);
                           });
    };
    constexpr float kWithLegend = dtvr::menu::kPerformanceHeight + dtvr::menu::kPerformanceLegendHeight;
    return save("performance" + end, dtvr::menu::kPerformanceHeight, nullptr) &&
           save("performance_legend" + end, kWithLegend, &texts);
}

// Whether the tallest tabs fit under the longest checklist too: Graphics as shown, Comfort with the longest
// recommendations, and Controls with a gamepad button being chosen.
bool tallestFit(const LauncherView &notReady, const LauncherView &graphics, const LauncherView &keys,
                const dtvr::Texts &texts) {
    LauncherView tallest = notReady;
    tallest.tabs = graphics.tabs;
    tallest.tabs.texts = texts;
    if (!savePreview(tallest, nullptr)) {
        return false;
    }
    tallest.tabs = notReady.tabs;
    tallest.tabs.texts = texts;
    tallest.tabs.advice = longestAdvice();
    if (!savePreview(tallest, nullptr)) {
        return false;
    }
    tallest.tabs = keys.tabs;
    tallest.tabs.texts = texts;
    tallest.tabs.choosingKey = dtvr::KeyAction::eyesDown;
    tallest.tabs.choosingPad = true;
    return savePreview(tallest, nullptr);
}

// Each tab, the last with a key used twice and again with a gamepad button being chosen, in the language of the file
// named code; and the tallest tabs under the longest checklist. shown: the Graphics tab.
bool saveTranslation(LauncherView ready, const LauncherView &keys, const LauncherView &shown,
                     const LauncherView &notReady, const std::filesystem::path &folder, const std::string &code) {
    ready.tabs.texts = dtvr::launcher::loadTexts(folder, code);
    if (!tallestFit(notReady, shown, keys, ready.tabs.texts)) {
        return false;
    }
    LauncherView desktop = ready;
    desktop.status.vr = {};
    LauncherView graphics = shown;
    graphics.tabs.texts = ready.tabs.texts;
    LauncherView quality = ready;
    quality.tabs.tab = SettingsTab::qualityOfLife;
    LauncherView clash = keys;
    clash.tabs.texts = ready.tabs.texts;
    LauncherView choosing = clash;
    choosing.tabs.choosingKey = dtvr::KeyAction::eyesDown;
    choosing.tabs.choosingPad = true;
    return saveUpdate(ready, "launcher_update_" + code + ".png") &&
           saveInstallerPanel(ready, "launcher_get_installer_" + code + ".png") && saveMenus(graphics.tabs, code) &&
           savePerformance(ready.tabs.texts, code) && savePreview(ready, ("launcher_ready_" + code + ".png").c_str()) &&
           savePreview(desktop, ("launcher_desktop_" + code + ".png").c_str()) &&
           savePreview(graphics, ("launcher_graphics_" + code + ".png").c_str()) &&
           savePreview(quality, ("launcher_quality_" + code + ".png").c_str()) &&
           savePreview(clash, ("launcher_keys_" + code + ".png").c_str()) &&
           savePreview(choosing, ("launcher_choosing_" + code + ".png").c_str());
}

// The Comfort tab, in English, with the horizon level in VR and the game's own cab camera on the desktop, which greys
// the features of the mod's there.
dtvr::settings_ui::SettingsView comfortTab() {
    dtvr::Settings settings;
    settings.modes[dtvr::PlayMode::vr].levelHorizon = true;
    settings.modes[dtvr::PlayMode::desktop].seatCamera = false;
    return {.settings = settings,
            .choosingKey = {},
            .choosingPad = false,
            .padCapture = {},
            .joysticksDown = {},
            .joystickNames = {},
            .keyPressed = {},
            .keyLabels = {},
            .upscalers = {},
            .texts = dtvr::launcher::englishTexts(),
            .tab = SettingsTab::comfort,
            .tabScrolls = false,
            .started = {},
            .place = {},
            .playing = {},
            .monitorHz = 0,
            .advice = usualAdvice()};
}

// Turns the view to the Controls tab while the game runs, with a key used twice and the widest names of buttons.
void showKeys(LauncherView &keys) {
    keys.tabs.tab = SettingsTab::keybinds;
    // The longest of the choices in VR, to see that it fits, and another on the desktop.
    keys.tabs.settings.modes[dtvr::PlayMode::vr].smoothing = dtvr::Smoothing::dlssPerformance;
    keys.tabs.settings.modes[dtvr::PlayMode::desktop].smoothing = dtvr::Smoothing::taa;
    keys.tabs.settings.keys.set(dtvr::KeyAction::eyesUp, dtvr::KeyCombo{.key = dtvr::key::kF5});  // twice, to show it
    keys.tabs.settings.keys.set(dtvr::KeyAction::horizon,
                                dtvr::KeyCombo{.key = dtvr::key::kF6, .modifiers = 1});  // Ctrl
    keys.tabs.settings.keys.set(dtvr::KeyAction::smoothing,
                                dtvr::PadCombo{.held = {dtvr::pad::kView}, .button = {dtvr::pad::kDPadUp}});
    // The widest of two joysticks' buttons, one of them on a joystick that is not connected, and one alone.
    constexpr dtvr::JoystickModel kStick{.vendor = 0x231D, .product = 0x0200};
    constexpr int kLastButton = 127;
    keys.tabs.joystickNames = {{.model = kStick, .name = "VKBsim Gladiator EVO R"}};
    keys.tabs.settings.keys.set(
        dtvr::KeyAction::horizon,
        dtvr::PadCombo{.held = {kLastButton, kStick}, .button = {kLastButton - 1, dtvr::JoystickModel{}}});
    keys.tabs.settings.keys.set(dtvr::KeyAction::menu, dtvr::PadCombo{.button = {4, kStick}});
    keys.status.vr.chosen = 1;  // another than Windows' default
    keys.gameRunning = true;
    keys.update = usualUpdate(true);
    keys.update->open = false;
}

// What the README's pictures show as chosen: the defaults, and what the mod is most played for, so that the pictures
// show it. No recommendations yet: the numbers of a session would be made up.
dtvr::Settings pageSettings() {
    dtvr::Settings settings;
    settings.improvedMirrors = true;
    settings.modes[dtvr::PlayMode::vr].smoothing = dtvr::Smoothing::dlssQuality;
    settings.modes[dtvr::PlayMode::desktop].smoothing = dtvr::Smoothing::dlaa;
    settings.modes[dtvr::PlayMode::vr].sharperShadows = true;
    settings.modes[dtvr::PlayMode::desktop].sharperShadows = true;
    return settings;
}

// The menu's tab into the file, as high as it needs, so that the picture has no empty space and cuts nothing off.
bool savePageMenu(dtvr::settings_ui::SettingsView &tabs, const char *file) {
    // Pixels at 100 %: from less than the shortest tab to more than the longest, in steps too small to be seen as
    // space.
    constexpr int kLeastHeight = 200;
    constexpr int kMostHeight = 1600;
    constexpr int kHeightStep = 10;
    const std::string hint = menuHint(tabs);
    const auto draw = [&tabs, &hint] {
        dtvr::settings_ui::drawMenuWindow(tabs, hint);
        return !tabs.tabScrolls;
    };
    int height = kLeastHeight;
    while (height < kMostHeight && !saveDrawing(dtvr::settings_ui::kMenuWidth, height, nullptr, true, draw, false)) {
        height += kHeightStep;
    }
    return saveDrawing(dtvr::settings_ui::kMenuWidth, height, file, true, draw, false);
}

// The clean pictures for the README, from the view ready to play: the launcher, and each tab of the menu in a game in
// VR with its advanced settings open.
bool savePages(LauncherView view) {
    view.version = DTVR_LAST_RELEASE;  // not a local build's words: the README is of the released mod
    dtvr::settings_ui::SettingsView &tabs = view.tabs;
    tabs.advice = {};
    tabs.upscalers = {};
    tabs.settings = pageSettings();
    if (!savePreview(view, "page_launcher.png")) {
        return false;
    }
    tabs.settings.showAdvanced = true;
    tabs.monitorHz = kMonitorHz;
    tabs.started = tabs.settings;
    tabs.playing = dtvr::PlayMode::vr;
    constexpr std::array<std::pair<SettingsTab, const char *>, 5> kPages{
        {{SettingsTab::comfort, "page_comfort.png"},
         {SettingsTab::camera, "page_camera.png"},
         {SettingsTab::graphics, "page_graphics.png"},
         {SettingsTab::keybinds, "page_controls.png"},
         {SettingsTab::qualityOfLife, "page_quality.png"}}};
    for (const auto &[tab, file] : kPages) {
        tabs.tab = tab;
        if (!savePageMenu(tabs, file)) {
            return false;
        }
    }
    return true;
}

// languageFolder: the language files to draw too, or empty for English only.
bool savePreviews(const std::filesystem::path &languageFolder) {
    const LauncherView ready{
        .status = {.game = dtvr::launcher::SteamGame{.folder = "game", .build = "1"},
                   .steamRunning = true,
                   .modPresent = true,
                   .vr = {.installed = {{.manifest = "steamxr_win64.json", .name = "SteamVR", .label = "SteamVR"},
                                        {.manifest = "virtualdesktop-openxr.json",
                                         .name = "VirtualDesktopXR",
                                         .label = "VirtualDesktopXR"}},
                          .byDefault = 0,
                          .chosen = {}}},
        .tabs = comfortTab(),
        .version = "1.2.3",
        .problem = {},
        .gameRunning = false,
        .update = {},
        .installer = {},
        .languages = {{.code = "en", .name = "English"}},
        .vrSoftwareCut = false};
    const LauncherView notReady{.status = {.game = {}, .steamRunning = false, .modPresent = false, .vr = {}},
                                .tabs = comfortTab(),
                                .version = "1.2.3",
                                .problem = "Dirt Town did not start: could not start dirttown.exe (Windows error 5)",
                                .gameRunning = false,
                                .update = {},
                                .installer = {},
                                .languages = {},
                                .vrSoftwareCut = false};
    LauncherView keys = ready;
    showKeys(keys);
    LauncherView graphics = keys;
    graphics.tabs.tab = SettingsTab::graphics;
    // On a PC without an NVIDIA RTX card: the DLSS chosen greyed, with why under it.
    graphics.tabs.upscalers = dtvr::UpscalerSupport{.dlss = dtvr::Text::smoothNeedsRtx, .fsr = {}};
    LauncherView camera = ready;
    camera.tabs.tab = SettingsTab::camera;
    camera.tabs.settings = withAdvanced(ready.tabs.settings);
    LauncherView quality = ready;
    quality.tabs.tab = SettingsTab::qualityOfLife;
    LauncherView graphicsOpen = graphics;
    graphicsOpen.tabs.settings = withAdvanced(graphics.tabs.settings);
    graphicsOpen.gameRunning = false;  // the player's to change
    LauncherView desktop = ready;
    desktop.status.vr = {};
    if (!savePreview(ready, "launcher_ready.png") || !savePreview(desktop, "launcher_desktop.png") ||
        !savePreview(notReady, "launcher_not_ready.png") || !savePreview(graphics, "launcher_graphics.png") ||
        !savePreview(keys, "launcher_keys.png") || !savePreview(camera, "launcher_camera.png") ||
        !savePreview(quality, "launcher_quality.png") || !savePreview(graphicsOpen, "launcher_graphics_advanced.png") ||
        !saveShort(graphicsOpen, "launcher_short.png") || !saveUpdate(ready, "launcher_update.png") ||
        !saveInstallerPanel(ready, "launcher_get_installer.png") || !savePages(ready) ||
        !savePanel(ready, usualUpdate(false), dtvr::launcher::kViewHeight, "launcher_update_zip.png") ||
        !saveMenus(graphics.tabs, "") || !savePerformance(graphics.tabs.texts, "") ||
        !tallestFit(notReady, graphics, keys, graphics.tabs.texts)) {
        return false;
    }
    if (languageFolder.empty()) {
        return true;
    }
    for (const dtvr::launcher::LanguageFile &language : dtvr::launcher::languageFiles(languageFolder)) {
        if (language.code != dtvr::kEnglish &&
            !saveTranslation(ready, keys, graphics, notReady, languageFolder, language.code)) {
            return false;
        }
    }
    return true;
}

}  // namespace

// argv[1], if given: the folder of the language files.
// NOLINTNEXTLINE(misc-const-correctness): the standard fixes main's parameters as char **
int main(int argc, char **argv) {
    try {
        if (savePreviews(argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path())) {
            std::puts("launcher_preview: ok");
            return 0;
        }
        std::printf("launcher_preview: %s\n", SDL_GetError());
    } catch (const std::exception &error) {
        std::printf("launcher_preview: %s\n", error.what());
    }
    return 1;
}
