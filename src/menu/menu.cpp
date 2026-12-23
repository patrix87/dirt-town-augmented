// menu.cpp - the menu's Dear ImGui context, its frames, and where it is drawn.
#include "menu/menu.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <system_error>
#include <utility>
#include "common/upscalers.h"
#include "mod/log.h"
#include "mod/module_paths.h"
#include "settings_ui/key_capture.h"
#include "settings_ui/key_labels.h"
#include "settings_ui/style.h"
#include "ui/panel_layout.h"

namespace dtvr::menu {
namespace {

// Dear ImGui asks for textures no larger: the atlas of the letters at the sizes drawn is some 1024 x 1024.
constexpr int kLargestTexture = 8192;            // pixels; Direct3D 12 takes 16384
constexpr double kShortestFrame = 1.0 / 1000.0;  // seconds, for Dear ImGui's time between frames
constexpr float kScaleStep = 0.01f;  // a change of the layout's scale smaller than this keeps the look as it is

// The files of NVIDIA's DLSS and of AMD's FSR beside the mod: a choice without them is greyed, with why.
UpscalerSupport filesBesideTheMod() {
    std::error_code ignored;
    const std::filesystem::path folder = modFolder();
    const bool dlss = std::filesystem::exists(folder / kDlssFile, ignored);
    const bool fsr = std::filesystem::exists(folder / kFsrLoaderFile, ignored) &&
                     std::filesystem::exists(folder / kFsrUpscalerFile, ignored);
    return {.dlss = dlss ? std::nullopt : std::optional(Text::smoothFilesMissing),
            .fsr = fsr ? std::nullopt : std::optional(Text::smoothFilesMissing)};
}

}  // namespace

void Menu::ContextEnd::operator()(ImGuiContext *context) const {
    ImGui::DestroyContext(context);
}

void Menu::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
    drawing_.start(device, sdl);
}

void Menu::stop() {
    open_.store(false, std::memory_order_relaxed);
    if (context_) {
        ImGui::SetCurrentContext(context_.get());
        drawing_.stop();
        context_.reset();
    }
    device_ = nullptr;
    windowImage_ = nullptr;
}

// Its own Dear ImGui context, which never touches the game's: the mod links a copy of Dear ImGui of its own. No file
// of its own (imgui.ini), the mouse's cursor left to the game, keyboard navigation, and the letters' atlas made as
// Dear ImGui asks (MenuDrawing).
bool Menu::makeContext() {
    if (context_) {
        return true;
    }
    context_.reset(ImGui::CreateContext());
    if (!context_) {
        return false;
    }
    ImGui::SetCurrentContext(context_.get());
    ImGuiIO &input = ImGui::GetIO();
    input.IniFilename = nullptr;
    input.LogFilename = nullptr;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    input.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NoMouseCursorChange;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): the same
    input.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    input.BackendRendererName = "dirt-town-vr";
    ImGui::GetPlatformIO().Renderer_TextureMaxWidth = kLargestTexture;
    ImGui::GetPlatformIO().Renderer_TextureMaxHeight = kLargestTexture;
    settings_ui::addFont();
    view_.upscalers = filesBesideTheMod();
    view_.keyLabels = settings_ui::keyLabels([this](int code) {
        return sdl_.SDL_GetKeyName(sdl_.SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code), SDL_KMOD_NONE, false));
    });
    log::write("menu: its Dear ImGui context is made, apart from the game's");
    return true;
}

bool Menu::open(const Settings &wanted, const Settings &started, const Texts &texts) {
    if (device_ == nullptr || failed_ || isOpen()) {
        return isOpen();
    }
    if (!makeContext()) {
        failed_ = true;
        log::write("menu: Dear ImGui's context could not be made; no menu");
        return false;
    }
    view_.settings = wanted;
    view_.started = started;
    view_.texts = texts;
    view_.choosingKey.reset();
    view_.keyPressed.reset();
    noteHint();
    scale_ = 0.0f;  // the look set again for the size of this frame
    lastFrame_ = 0.0;
    open_.store(true, std::memory_order_relaxed);
    log::write("menu: open");
    return true;
}

void Menu::close() {
    open_.store(false, std::memory_order_relaxed);
    view_.choosingKey.reset();
    log::write("menu: closed");
}

void Menu::show(const Settings &taken) {
    view_.settings = taken;
    noteHint();
}

void Menu::cannotRun(Smoothing smoothing) {
    UpscalerSupport support = view_.upscalers.value_or(UpscalerSupport{});
    if (smoothing == Smoothing::dlaa || isDlss(smoothing)) {
        support.dlss = support.dlss.value_or(Text::smoothNeedsRtx);
    } else if (isFsr(smoothing)) {
        support.fsr = support.fsr.value_or(Text::smoothNeedsCard);
    }
    view_.upscalers = support;
}

// The line under the tabs, with the menu's key as the player has it: made when it opens or the key changes, not in
// every frame.
void Menu::noteHint() {
    hint_ = view_.texts.of(Text::menuHint, {{.name = "key", .value = settings_ui::keyText(view_, KeyAction::menu)}});
}

bool Menu::takes(const SDL_Event &event) {
    const menu_input::Input input = inputOf(event);
    if (input == menu_input::Input::other || !context_) {
        return false;
    }
    ImGui::SetCurrentContext(context_.get());
    input_.feed(event, pointerArea(), view_.keyPressed);
    return !menu_input::gameKeeps(input);
}

void Menu::windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                          Uint32 height) {
    windowCommands_ = commands;
    window_ = window;
    windowImage_ = width != 0 && height != 0 ? image : nullptr;
    windowWidth_ = width;
    windowHeight_ = height;
}

// Flat, the menu's place on the window; the mouse points with Windows' cursor where the game shows it.
PointerArea Menu::pointerArea() const {
    const ui::WindowRect place = ui::windowMenuPlace(
        windowWidth_, windowHeight_, static_cast<double>(settings_ui::kMenuWidth) / settings_ui::kMenuHeight);
    const float density = window_ != nullptr ? sdl_.SDL_GetWindowPixelDensity(window_) : 0.0f;
    const bool cursorShown =
        window_ != nullptr && sdl_.SDL_CursorVisible() && !sdl_.SDL_GetWindowRelativeMouseMode(window_);
    return {.width = width_,
            .height = height_,
            .left = place.x,
            .top = place.y,
            .density = density > 0.0f ? density : 1.0f,
            .cursorShown = cursorShown};
}

// The menu's picture of so many pixels: its layout scaled to it, the letters drawn at their size, and the pointer in
// its middle when the size changes.
void Menu::fitTo(double width, double height) {
    const auto scale = static_cast<float>(height / settings_ui::kMenuHeight);
    if (std::abs(scale - scale_) >= kScaleStep) {
        settings_ui::setLook(scale);
        scale_ = scale;
    }
    if (width != width_ || height != height_) {
        input_.center(width, height);
    }
    width_ = width;
    height_ = height;
}

Menu::Frame Menu::frame(double now) {
    if (!isOpen() || !context_ || windowWidth_ == 0 || windowHeight_ == 0) {
        return {};  // the window's size is known from the frame after it opens
    }
    ImGui::SetCurrentContext(context_.get());
    const ui::WindowRect place = ui::windowMenuPlace(
        windowWidth_, windowHeight_, static_cast<double>(settings_ui::kMenuWidth) / settings_ui::kMenuHeight);
    fitTo(std::max(place.width, 1.0), std::max(place.height, 1.0));
    ImGuiIO &input = ImGui::GetIO();
    input.DisplaySize = {static_cast<float>(width_), static_cast<float>(height_)};
    input.DeltaTime =
        static_cast<float>(lastFrame_ > 0.0 ? std::max(now - lastFrame_, kShortestFrame) : kShortestFrame);
    input.MouseDrawCursor = !pointerArea().cursorShown;
    lastFrame_ = now;
    ImGui::NewFrame();
    const bool wasChoosing = choosing();
    const bool changed = settings_ui::drawMenuWindow(view_, hint_);
    const bool closing = !wasChoosing && settings_ui::escapePressed();
    ImGui::Render();
    view_.keyPressed.reset();
    if (changed) {
        noteHint();
    }
    return {.changed = changed, .closing = closing};
}

void Menu::drawOnWindow(SDL_GPUCommandBuffer *commands) {
    SDL_GPUTexture *const image = std::exchange(windowImage_, nullptr);  // once a frame
    if (!isOpen() || image == nullptr || commands != windowCommands_ || !context_) {
        return;
    }
    ImGui::SetCurrentContext(context_.get());
    ImDrawData *const data = ImGui::GetDrawData();
    if (data == nullptr) {
        return;
    }
    const ui::WindowRect place = ui::windowMenuPlace(
        windowWidth_, windowHeight_, static_cast<double>(settings_ui::kMenuWidth) / settings_ui::kMenuHeight);
    drawing_.draw(commands, *data,
                  {.image = image,
                   .format = sdl_.SDL_GetGPUSwapchainTextureFormat(device_, window_),
                   .x = static_cast<float>(place.x),
                   .y = static_cast<float>(place.y),
                   .width = static_cast<float>(place.width),
                   .height = static_cast<float>(place.height),
                   .clear = false});
}

}  // namespace dtvr::menu
