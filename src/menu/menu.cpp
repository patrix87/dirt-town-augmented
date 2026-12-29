// menu.cpp - the menu's Dear ImGui context, its frames, and where it is drawn.
#include "menu/menu.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <system_error>
#include <utility>
#include "common/play_mode.h"
#include "common/upscalers.h"
#include "mod/log.h"
#include "mod/module_paths.h"
#include "mod/monitor_rate.h"
#include "settings_ui/key_capture.h"
#include "settings_ui/key_labels.h"
#include "settings_ui/style.h"
#include "ui/panel_layout.h"

namespace dtvr::menu {
namespace {

constexpr double kShortestFrame = 1.0 / 1000.0;  // seconds, for Dear ImGui's time between frames
constexpr float kScaleStep = 0.01f;  // a change of the layout's scale smaller than this keeps the look as it is
// In the headset the layout is drawn 1.25 times as large as at 100 %: 1125 x 1000 pixels on a panel 1 m wide at 1 m
// (src/ui/panel_layout.cpp), the letters some 1.05 degrees high, as easy to read as the interface's. To tune in the
// headset.
constexpr double kHeadsetScale = 1.25;
// Frames of the menu made after the player's last input, for Dear ImGui to settle (a press, its release, the hover
// after it); then none until the next input: the last picture is drawn again on the window, and kept in the headset.
constexpr int kSettleFrames = 4;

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
    drawing_.start(device, sdl, "menu");
}

void Menu::stop() {
    open_.store(false, std::memory_order_relaxed);
    if (picture_ != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, picture_);
        picture_ = nullptr;
    }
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
    MenuDrawing::prepareContext();
    ImGuiIO &input = ImGui::GetIO();
    // NOLINTBEGIN(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    input.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    input.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    // NOLINTEND(bugprone-signed-bitwise)
    settings_ui::addFont();
    settings_ui::addBoldFont();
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
    wake();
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
    wake();
    view_.settings = taken;
    noteHint();
}

void Menu::showPlace(const std::optional<settings_ui::CurrentPlace> &place) {
    const auto same = [](const settings_ui::CurrentPlace &one, const settings_ui::CurrentPlace &other) {
        const auto sameVector = [](const Vector3 &left, const Vector3 &right) {
            return left.x == right.x && left.y == right.y && left.z == right.z;
        };
        return one.machine == other.machine && one.hasMirrors == other.hasMirrors && one.mode == other.mode &&
               sameVector(one.offset, other.offset) && std::ranges::equal(one.mirrors, other.mirrors, sameVector);
    };
    if (place.has_value() != view_.place.has_value() || (place && !same(*place, *view_.place))) {
        view_.place = place;
        wake();
    }
}

void Menu::showJoysticks(const std::vector<JoystickName> &names) {
    if (view_.joystickNames != names) {
        view_.joystickNames = names;
        wake();
    }
}

void Menu::showAdvice(const Advice &advice) {
    if (view_.advice != advice) {
        view_.advice = advice;
        wake();
    }
}

Menu::Resets Menu::takeResets() {
    if (!view_.place) {
        return {};
    }
    return {.offset = std::exchange(view_.place->resetOffset, false),
            .mirrors = std::exchange(view_.place->resetMirrors, false)};
}

void Menu::cannotRun(Smoothing smoothing) {
    wake();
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
    wake();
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
    if (inHeadset_) {
        return {.width = width_, .height = height_, .left = 0.0, .top = 0.0, .density = 1.0, .cursorShown = false};
    }
    const ui::WindowRect place = ui::windowMenuPlace(windowWidth_, windowHeight_, kAspect);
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
        settings_ui::setGlass();
        scale_ = scale;
    }
    if (width != width_ || height != height_) {
        input_.center(width, height);
        wake();
    }
    width_ = width;
    height_ = height;
}

// The keyboard and the gamepad go through the settings, a joystick only gives the buttons to choose from, but while the
// player chooses a key or buttons for an action: then each is that key or button, and does nothing else.
void Menu::navigate(const ControllersDown &down) {
    ImGuiIO &input = ImGui::GetIO();
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    constexpr ImGuiConfigFlags kNavigation = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    if (choosing()) {
        // NOLINTNEXTLINE(bugprone-signed-bitwise): the same
        input.ConfigFlags &= ~kNavigation;
    } else {
        // NOLINTNEXTLINE(bugprone-signed-bitwise): the same
        input.ConfigFlags |= kNavigation;
    }
    if (input_.feedPad(down.gamepad)) {
        wake();
    }
    if (choosing() && !std::ranges::equal(view_.joysticksDown, down.joysticks)) {
        view_.joysticksDown.assign(down.joysticks.begin(), down.joysticks.end());
        wake();
    }
    if (const int steps = input_.takeTabSteps(); steps != 0 && !choosing()) {
        view_.tab = settings_ui::tabAfter(view_.tab, steps);
    }
}

Menu::Frame Menu::frame(double now, bool inHeadset, const ControllersDown &down) {
    pictureDrawn_ = false;
    fresh_ = false;
    if (!isOpen() || !context_ || (!inHeadset && (windowWidth_ == 0 || windowHeight_ == 0))) {
        return {};  // the window's size is known from the frame after it opens
    }
    ImGui::SetCurrentContext(context_.get());
    inHeadset_ = inHeadset;
    // The headset shows the game in VR only (StereoView::notePlayMode): that mode's column is marked, drawn again when
    // the headset is put on or taken off.
    if (const PlayMode playing = inHeadset ? PlayMode::vr : PlayMode::desktop; view_.playing != playing) {
        view_.playing = playing;
        wake();
    }
    if (const int monitorHz = monitor_rate::hz(); view_.monitorHz != monitorHz) {
        view_.monitorHz = monitorHz;  // the window is on another monitor
        wake();
    }
    if (inHeadset) {
        fitTo(std::round(settings_ui::kMenuWidth * kHeadsetScale),
              std::round(settings_ui::kMenuHeight * kHeadsetScale));
    } else {
        const ui::WindowRect place = ui::windowMenuPlace(windowWidth_, windowHeight_, kAspect);
        fitTo(std::max(place.width, 1.0), std::max(place.height, 1.0));
    }
    navigate(down);
    if (idleFrames_ >= kSettleFrames) {
        return {};  // nothing new: the last frame's picture stands
    }
    idleFrames_++;
    fresh_ = true;
    ImGuiIO &input = ImGui::GetIO();
    input.DisplaySize = {static_cast<float>(width_), static_cast<float>(height_)};
    input.DeltaTime =
        static_cast<float>(lastFrame_ > 0.0 ? std::max(now - lastFrame_, kShortestFrame) : kShortestFrame);
    input.MouseDrawCursor = !pointerArea().cursorShown;
    lastFrame_ = now;
    const bool back = input_.takeBack();
    ImGui::NewFrame();
    const bool wasChoosing = choosing();
    const bool changed = settings_ui::drawMenuWindow(view_, hint_);
    const bool closing = !wasChoosing && !popupWasOpen_ && (settings_ui::escapePressed() || back);
    popupWasOpen_ = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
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
    // In the headset the picture's triangles, sent for it this frame, are drawn again in the same place on the monitor,
    // scaled to it.
    const ui::WindowRect place = ui::windowMenuPlace(windowWidth_, windowHeight_, kAspect);
    drawing_.draw(commands, *data,
                  {.image = image,
                   .format = sdl_.SDL_GetGPUSwapchainTextureFormat(device_, window_),
                   .x = static_cast<float>(place.x),
                   .y = static_cast<float>(place.y),
                   .width = static_cast<float>(place.width),
                   .height = static_cast<float>(place.height),
                   .clear = false},
                  fresh_ && !inHeadset_);
}

void Menu::drawPicture(SDL_GPUCommandBuffer *commands) {
    if (!isOpen() || !inHeadset_ || !context_) {
        return;
    }
    ImGui::SetCurrentContext(context_.get());
    ImDrawData *const data = ImGui::GetDrawData();
    if (data == nullptr) {
        return;
    }
    if (!fresh_ && picture_ != nullptr) {
        pictureDrawn_ = true;  // kept as it is: the headset shows the one it has
        return;
    }
    const auto width = static_cast<Uint32>(width_);
    const auto height = static_cast<Uint32>(height_);
    if (picture_ == nullptr) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        // To be sampled: SDL then leaves it in the ALL_SHADER_RESOURCE state the headset expects, after each use.
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        picture_ = sdl_.SDL_CreateGPUTexture(device_, &info);
        if (picture_ == nullptr) {
            failed_ = true;
            close();
            log::info("menu: no picture for the headset ({}); no menu", sdl_.SDL_GetError());
            return;
        }
        log::info("menu: drawn into a picture of {} x {} pixels for the headset", width, height);
    }
    pictureDrawn_ = drawing_.draw(commands, *data,
                                  {.image = picture_,
                                   .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                   .x = 0.0f,
                                   .y = 0.0f,
                                   .width = static_cast<float>(width),
                                   .height = static_cast<float>(height),
                                   .clear = true},
                                  true);
}

}  // namespace dtvr::menu
