// launcher_preview.cpp - draws the launcher's view into PNG files, without a window: to look at it, and for CI to check
// that it draws. Writes launcher_ready.png, launcher_not_ready.png and launcher_keys.png into the current folder, and
// given the folder of the language files, the same in each translation (launcher_ready_fr.png...), to see that it fits.
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include <imgui.h>
#include "launcher/language_files.h"
#include "launcher/launcher_view.h"

namespace {

using dtvr::launcher::LauncherView;

constexpr int kScale = 2;                   // drawn as on a 200 % display, to judge the details
constexpr int kFrames = 3;                  // Dear ImGui settles its layout in the first frames
constexpr float kFrameTime = 1.0f / 60.0f;  // seconds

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

bool savePreview(LauncherView view, const char *file) {
    const int width = dtvr::launcher::kViewWidth * kScale;
    const int height = dtvr::launcher::kViewHeight * kScale;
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
    dtvr::launcher::applyStyle(static_cast<float>(kScale));
    ImGui_ImplSDLRenderer3_Init(renderer.get());
    for (int i = 0; i < kFrames; i++) {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui::NewFrame();
        dtvr::launcher::drawLauncher(view);
        ImGui::Render();
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer.get());
        SDL_RenderPresent(renderer.get());
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui::DestroyContext();
    return SDL_SavePNG(surface.get(), file);
}

// The ready window, a key used twice and a gamepad button being chosen, in the language of the file named code.
bool saveTranslation(LauncherView ready, const LauncherView &keys, const std::filesystem::path &folder,
                     const std::string &code) {
    ready.texts = dtvr::launcher::loadTexts(folder, code);
    LauncherView clash = keys;
    clash.texts = ready.texts;
    LauncherView choosing = clash;
    choosing.choosingKey = dtvr::KeyAction::eyesDown;
    choosing.choosingPad = true;
    return savePreview(ready, ("launcher_ready_" + code + ".png").c_str()) &&
           savePreview(clash, ("launcher_keys_" + code + ".png").c_str()) &&
           savePreview(choosing, ("launcher_choosing_" + code + ".png").c_str());
}

// languageFolder: the language files to draw too, or empty for English only.
bool savePreviews(const std::filesystem::path &languageFolder) {
    const LauncherView ready{.status = {.game = dtvr::launcher::SteamGame{.folder = "game", .build = "1"},
                                        .steamRunning = true,
                                        .modPresent = true,
                                        .vrRuntime = "SteamVR"},
                             .settings = {.levelHorizon = true, .seatTravel = false},
                             .version = "1.2.3",
                             .problem = {},
                             .gameRunning = false,
                             .choosingKey = {},
                             .choosingPad = false,
                             .padCapture = {},
                             .update = {},
                             .texts = dtvr::launcher::englishTexts(),
                             .languages = {{.code = "en", .name = "English"}}};
    const LauncherView notReady{.status = {.game = {}, .steamRunning = false, .modPresent = true, .vrRuntime = {}},
                                .settings = {.levelHorizon = true, .seatTravel = false},
                                .version = "1.2.3",
                                .problem = "Dirt Town did not start: could not start dirttown.exe (Windows error 5)",
                                .gameRunning = false,
                                .choosingKey = {},
                                .choosingPad = false,
                                .padCapture = {},
                                .update = {},
                                .texts = dtvr::launcher::englishTexts(),
                                .languages = {}};
    LauncherView keys = ready;
    keys.settings.smoothing = dtvr::Smoothing::dlssPerformance;  // the longest of the choices, to see that it fits
    keys.settings.keys.set(dtvr::KeyAction::eyesUp, dtvr::KeyCombo{.key = dtvr::key::kF5});  // twice, to show it
    keys.settings.keys.set(dtvr::KeyAction::horizon, dtvr::KeyCombo{.key = dtvr::key::kF6, .modifiers = 1});  // Ctrl
    keys.settings.keys.set(dtvr::KeyAction::recenter,
                           dtvr::PadCombo{.held = dtvr::pad::kView, .button = dtvr::pad::kDPadUp});
    keys.settings.keys.set(dtvr::KeyAction::firstPerson, dtvr::PadCombo{.button = dtvr::pad::kLeftStick});
    keys.gameRunning = true;
    keys.update = dtvr::launcher::Release{.version = "1.3.0", .page = "https://github.com/"};
    if (!savePreview(ready, "launcher_ready.png") || !savePreview(notReady, "launcher_not_ready.png") ||
        !savePreview(keys, "launcher_keys.png")) {
        return false;
    }
    if (languageFolder.empty()) {
        return true;
    }
    for (const dtvr::launcher::LanguageFile &language : dtvr::launcher::languageFiles(languageFolder)) {
        if (language.code != dtvr::kEnglish && !saveTranslation(ready, keys, languageFolder, language.code)) {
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
