// sdl_hooks.cpp - following the game through its SDL calls: the headset starts with the game's graphics device, gets a
// frame with each of the game's frames, and stops before the device goes.
#include "mod/sdl_hooks.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <format>
#include <string>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>
#include <windows.h>
#include <MinHook.h>
#include "common/settings.h"
#include "gamedata/bucket_follow.h"
#include "gamedata/driver_seat.h"
#include "mod/game_clock.h"
#include "mod/game_gpu.h"
#include "mod/graphics_loss.h"
#include "mod/input_hiding.h"
#include "mod/log.h"
#include "mod/missing_texture.h"
#include "mod/module_paths.h"
#include "mod/monitor_rate.h"
#include "mod/record_hooks.h"
#include "stereo/image_redirect.h"
#include "stereo/outline_shaders.h"
#include "common/mod_input.h"
#include "stereo/outline_tags.h"
#include "stereo/stereo_view.h"
#include "ui/interface_hooks.h"
#include "ui/interface_mirror.h"

namespace dtvr {
namespace {

struct HookState {
    int sdlVersion = 0;
    // As the game started with them: what is set once, as it loads (the samplers, the outline tags, the mirrors'
    // width). What the mod runs with in play is StereoView's.
    Settings settings;
    SdlTable realSdl;  // without any hooks but the one that puts an empty texture in the place of a missing one
    SdlTable sdl;      // as it was before these hooks

    SDL_GPUDevice *device = nullptr;  // the device the mod works on, with the headset or flat; nullptr: none
    DWORD thread = 0;                 // the one that created it, and draws
    ui::InterfaceMirror interfaceMirror;
    GraphicsLoss graphicsLoss;
    stereo::StereoView view{interfaceMirror, graphicsLoss};

    // The game's pixel shaders of things whose black ink has a width of its own, by what they draw: the game makes
    // some 135 shaders as it loads, on any thread.
    std::mutex tagLock;
    std::vector<std::pair<const SDL_GPUShader *, stereo::OutlineTag>> taggedShaders;

    // The game took its own outline shader, not the mod's (its outline_fs is not the one the mod knows, or SDL refused
    // the mod's): then the ground's and nature's depth is never negated, which only the mod's shader makes whole.
    std::atomic<bool> gameOutlineShader = false;
    std::atomic<bool> quitLogged = false;  // the log said the game was asked to quit

    // The keyboard as the game sees it while a mirror key is held with Ctrl, Alt or Shift: without that key. On the
    // thread the game reads its keyboard on.
    std::array<bool, SDL_SCANCODE_COUNT> keysSeen{};
    // The keyboard as the game sees it while the mod's settings menu is open: every key up.
    const std::array<bool, SDL_SCANCODE_COUNT> keysUp{};
    std::atomic<bool> menuThreadLogged = false;  // the log says the game polls its events on another thread
};

HookState &state() {
    // Never destroyed: when the game ends without destroying its device, the destructor would call OpenXR while
    // Windows unloads the DLLs.
    static HookState *const instance = std::make_unique<HookState>().release();
    return *instance;
}

// The stereo view, for calls that concern it: on the render thread, with the headset or flat. Other threads load and
// prepare.
stereo::StereoView *activeView() {
    HookState &hooks = state();
    return hooks.device != nullptr && GetCurrentThreadId() == hooks.thread ? &hooks.view : nullptr;
}

// How the game is played now, for the log's line on a missing texture: on the thread that draws.
std::string playedNow() {
    const stereo::StereoView *view = activeView();
    if (view == nullptr) {
        return "not on the thread that draws";
    }
    return std::format("{}, the mod's menu {}", playModeWords(view->playMode()), view->menuOpen() ? "open" : "closed");
}

// Whether the launcher started the game to be played flat (its button said "Play on Desktop"): DTVR_PLAY=flat in the
// game's environment. Read once, at start.
bool playsFlat() {
    constexpr std::string_view kFlat = "flat";
    std::array<char, kFlat.size() + 2> value{};
    const DWORD length = GetEnvironmentVariableA("DTVR_PLAY", value.data(), static_cast<DWORD>(value.size()));
    return length == kFlat.size() && std::string_view(value.data(), length) == kFlat;
}

// Before the game reads its machines, whether their seats bounce: as the player chose for the mode the game started in,
// VR with the headset connected, else the desktop. The game reads them once, as it starts (docs/architecture.md, the
// seat's bounce), so the headset taken off or put on, or connected later, changes nothing.
void chooseSeat(bool headset) {
    gamedata::setDriverSeat(state().settings.modes[headset ? PlayMode::vr : PlayMode::desktop].seatTravel);
}

// For whoever reads a player's log: what the game draws with.
void logGraphicsCard(SDL_GPUDevice *device) {
    const SdlTable &sdl = state().realSdl;
    const SDL_PropertiesID properties = sdl.SDL_GetGPUDeviceProperties(device);
    const char *const name = sdl.SDL_GetStringProperty(properties, SDL_PROP_GPU_DEVICE_NAME_STRING, "of no name");
    const char *const driver =
        sdl.SDL_GetStringProperty(properties, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "of no version");
    log::info("graphics card: {}, driver {}", name, driver);
}

void startHeadset(SDL_GPUDevice *device) {
    HookState &hooks = state();
    if (device == nullptr || hooks.device != nullptr) {
        return;
    }
    const auto queue = gameQueue(device, hooks.sdlVersion, hooks.sdl.SDL_GetGPUDeviceDriver(device));
    if (!queue) {
        log::write("the game does not draw with Direct3D 12; it stays flat");
        chooseSeat(false);
        return;
    }
    logGraphicsCard(device);
    hooks.graphicsLoss.start(queue.Get());
    if (hooks.view.start(device, queue.Get(), hooks.realSdl, hooks.settings, playsFlat())) {
        hooks.thread = GetCurrentThreadId();
        hooks.device = device;
        makeEmptyTexture(device);
    } else {
        hooks.graphicsLoss.stop();  // destroyDevice() would not, as the mod does nothing with this device
    }
    chooseSeat(hooks.view.hasHeadset());
}

// Whether the mouse looks around: not while the game shows a cursor, in a menu.
bool isLook(const SdlTable &sdl, const SDL_MouseMotionEvent &motion) {
    return !sdl.SDL_CursorVisible() || sdl.SDL_GetWindowRelativeMouseMode(sdl.SDL_GetWindowFromID(motion.windowID));
}

// Whether the mirrors' keys turn mirrors now, so that the game must not see them: with the headset or flat, in a cab
// with mirrors in sight (StereoView, on the render thread, tells it through an atomic). One load, nearly always.
bool mirrorKeysTurn(const bool *keys) {
    const HookState &hooks = state();
    return hooks.device != nullptr && keys != nullptr && hooks.view.mirrorKeysTurn();
}

// Whether the game must not see a key now: the key of one of the mirrors' actions, held with its modifiers (the arrows
// with Ctrl, Shift or Alt by default, which alone turn the game's camera), as the player has them now. scancode: that
// key; none: any such key. Twelve combos looked at.
bool mirrorKeyHeld(const ModKeys &modKeys, const bool *keys, std::optional<int> scancode) {
    const std::uint8_t modifiers = mod_input::modifiersDown(keys);
    for (std::size_t i = kFirstMirrorAction; i < kKeyActions; i++) {
        const KeyCombo &combo = modKeys.keys.at(i);
        if ((!scancode || combo.key == *scancode) && mod_input::keyDown(modKeys, combo, keys, modifiers)) {
            return true;
        }
    }
    return false;
}

const bool *SDLCALL getKeyboardState(int *count) {
    HookState &hooks = state();
    int keys = 0;
    const bool *real = hooks.sdl.SDL_GetKeyboardState(&keys);
    if (count != nullptr) {
        *count = keys;
    }
    if (hooks.view.menuOpen()) {
        return hooks.keysUp.data();  // the menu has the keyboard
    }
    if (!mirrorKeysTurn(real)) {
        return real;  // nearly always
    }
    const ModKeys modKeys = hooks.view.modKeys();
    if (!mirrorKeyHeld(modKeys, real, std::nullopt)) {
        return real;
    }
    const std::span<const bool> seen(real,
                                     std::min(static_cast<std::size_t>(std::max(keys, 0)), hooks.keysSeen.size()));
    for (std::size_t code = 0; code < seen.size(); code++) {
        hooks.keysSeen.at(code) = seen[code] && !mirrorKeyHeld(modKeys, real, static_cast<int>(code));
    }
    return hooks.keysSeen.data();
}

// A mirror's key going down with its modifiers, while the mirrors' keys turn mirrors.
bool isMirrorKeyDown(const SDL_Event &event) {
    if (event.type != SDL_EVENT_KEY_DOWN) {
        return false;
    }
    const bool *keys = state().realSdl.SDL_GetKeyboardState(nullptr);
    return mirrorKeysTurn(keys) && mirrorKeyHeld(state().view.modKeys(), keys, static_cast<int>(event.key.scancode));
}

// While the mod's settings menu is open: the player's input goes to it, and the game gets only what lets go and what
// is not the player's (src/common/menu_input.h). Whether the game must not see this event. Closed, one atomic load.
bool menuTakes(const SDL_Event &event) {
    HookState &hooks = state();
    if (!hooks.view.menuOpen()) {
        return false;
    }
    stereo::StereoView *view = activeView();
    if (view == nullptr) {
        if (!hooks.menuThreadLogged.exchange(true)) {
            log::write("menu: the game polls its events on another thread than it draws on: they go to the game");
        }
        return false;
    }
    return view->menuTakes(event);
}

// A joystick coming or going, for the mod's own reading of them: two comparisons for any other event.
void noteJoysticks(const SDL_Event &event) {
    if (event.type == SDL_EVENT_JOYSTICK_ADDED || event.type == SDL_EVENT_JOYSTICK_REMOVED) {
        state().view.controllers().devicesChanged();
    }
}

// A controller's button going down, which the player presses with a held one for one of the mod's actions. The game
// acts on this event too, not only on the button's state (its code, 2026-12-28). Its release always goes to the game,
// and so does a hat's event, which the game uses only where the player chooses its own bindings, and which may be a
// release. SDL sends a gamepad's press as a joystick's too: that one may pass, as the game keeps no gamepad among its
// joysticks and looks the event's up there.
bool isHiddenPress(const SDL_Event &event) {
    if (event.type != SDL_EVENT_JOYSTICK_BUTTON_DOWN && event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        return false;
    }
    stereo::StereoView *view = activeView();
    if (view == nullptr) {
        return false;
    }
    return event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN
               ? view->controllers().hidesPadPress(event.gbutton.which, event.gbutton.button)
               : view->controllers().hidesJoystickPress(event.jbutton.which, event.jbutton.button);
}

bool SDLCALL pollEvent(SDL_Event *event) {
    bool got = state().sdl.SDL_PollEvent(event);
    // A mirror's key going down with its modifiers is left out, and the next event is given in its place; so is what
    // the menu takes, and a controller's button that is a combo's second.
    while (got && event != nullptr && (menuTakes(*event) || isMirrorKeyDown(*event) || isHiddenPress(*event))) {
        got = state().sdl.SDL_PollEvent(event);
    }
    if (got && event != nullptr) {
        noteJoysticks(*event);
    }
    if (got && event != nullptr && event->type == SDL_EVENT_MOUSE_MOTION) {
        if (stereo::StereoView *view = activeView(); view != nullptr && isLook(state().realSdl, event->motion)) {
            view->lookInput().mouseMoved(event->motion.xrel, event->motion.yrel, event->motion.state != 0);
        }
    }
    if (got && event != nullptr) {
        monitor_rate::noteEvent(state().realSdl, *event);
    }
    if (got && event != nullptr && event->type == SDL_EVENT_QUIT && !state().quitLogged.exchange(true)) {
        log::write("game: Windows asks the game to quit (its window closed, or Alt+F4)");
    }
    return got;
}

Sint16 SDLCALL getGamepadAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis) {
    // At rest while the menu is open: it has the gamepad.
    const Sint16 value = state().view.menuOpen() ? Sint16{0} : state().sdl.SDL_GetGamepadAxis(gamepad, axis);
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        const double share = static_cast<double>(value) / SDL_JOYSTICK_AXIS_MAX;
        if (axis == SDL_GAMEPAD_AXIS_RIGHTX) {
            view->lookInput().stickRight(share);
        } else if (axis == SDL_GAMEPAD_AXIS_RIGHTY) {
            view->lookInput().stickDown(share);
        }
    }
    return value;
}

bool SDLCALL getGamepadButton(SDL_Gamepad *gamepad, SDL_GamepadButton button) {
    bool down = state().sdl.SDL_GetGamepadButton(gamepad, button);
    stereo::StereoView *view = activeView();
    if (view != nullptr) {
        down = !view->controllers().hidesPadButton(gamepad, button) &&
               down;  // asked for every button: it notes the gamepad too
    }
    down = down && !state().view.menuOpen();  // up while the menu is open: it has the gamepad
    if (view != nullptr) {
        if (button == SDL_GAMEPAD_BUTTON_DPAD_LEFT || button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
            view->lookInput().sideButton(down);
        } else if (button == SDL_GAMEPAD_BUTTON_DPAD_UP || button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
            view->lookInput().upDownButton(down);
        }
    }
    return down;
}

// For a joystick's button that is down, as the game reads it: whether to tell it the button is up.
bool hidesJoystickButton(const SDL_Joystick *joystick, int button) {
    stereo::StereoView *view = activeView();
    return view != nullptr && view->controllers().hidesJoystickButton(joystick, button);
}

std::uint8_t hatForGame(const SDL_Joystick *joystick, int hat, std::uint8_t value) {
    stereo::StereoView *view = activeView();
    return view != nullptr ? view->controllers().hatForGame(joystick, hat, value) : value;
}

SDL_GPUDevice *SDLCALL createDevice(SDL_GPUShaderFormat formats, bool debug, const char *name) {
    SDL_GPUDevice *device = state().sdl.SDL_CreateGPUDevice(formats, debug, name);
    startHeadset(device);
    return device;
}

SDL_GPUDevice *SDLCALL createDeviceWithProperties(SDL_PropertiesID properties) {
    SDL_GPUDevice *device = state().sdl.SDL_CreateGPUDeviceWithProperties(properties);
    startHeadset(device);
    return device;
}

// On the game's main thread, once, as the game ends normally (quit from its menu, or its window closed): the log's last
// line says so, where a log that ends without it was cut short (product owner, 2026-12-23: every log ended after
// "menu: closed", which looked like a crash).
void SDLCALL quit() {
    log::write("game: the game ends normally (SDL_Quit)");
    state().sdl.SDL_Quit();
}

void SDLCALL destroyDevice(SDL_GPUDevice *device) {
    HookState &hooks = state();
    if (device != nullptr && device == hooks.device) {
        log::write("game: the game releases its graphics device");
        hooks.view.stop();
        releaseEmptyTexture(device);
        hooks.graphicsLoss.stop();
        hooks.device = nullptr;
    }
    hooks.sdl.SDL_DestroyGPUDevice(device);
}

// How the window shows its pictures: on the mod's device without ever waiting for the monitor, mailbox where the
// graphics card has it, else immediate, which may tear. The graphics card would wait on the queue the headset's
// pictures go through too: 4.2 ms of each frame in the place of 0.2, on a monitor of 240 Hz in the fake game. On
// another device, or a card with neither, as the game asks. On any thread that claims the window.
SDL_GPUPresentMode presentMode(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUPresentMode asked) {
    const HookState &hooks = state();
    if (hooks.device == nullptr || device != hooks.device) {
        return asked;
    }
    for (const SDL_GPUPresentMode mode : {SDL_GPU_PRESENTMODE_MAILBOX, SDL_GPU_PRESENTMODE_IMMEDIATE}) {
        if (hooks.realSdl.SDL_WindowSupportsGPUPresentMode(device, window, mode)) {
            return mode;
        }
    }
    return asked;
}

// The refresh rate of the window's monitor, Hz, for the log; 0: not known.
std::string monitorText(float rate) {
    return rate > 0.0f ? std::format("on a monitor of {:.2f} Hz", rate)
                       : std::string("on a monitor whose refresh rate SDL does not know");
}

bool SDLCALL setSwapchain(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition composition,
                          SDL_GPUPresentMode wanted) {
    const SDL_GPUPresentMode given = presentMode(device, window, wanted);
    log::info("window: the game wants present mode {}, it gets {}", static_cast<int>(wanted), static_cast<int>(given));
    return state().sdl.SDL_SetGPUSwapchainParameters(device, window, composition, given);
}

bool SDLCALL claimWindow(SDL_GPUDevice *device, SDL_Window *window) {
    if (!state().sdl.SDL_ClaimWindowForGPUDevice(device, window)) {
        return false;
    }
    const float rate = monitor_rate::follow(state().realSdl, window);
    // SDL starts a window waiting for the monitor; the game may ask for another mode later (setSwapchain).
    constexpr SDL_GPUPresentMode kFirst = SDL_GPU_PRESENTMODE_VSYNC;
    const SDL_GPUPresentMode mode = presentMode(device, window, kFirst);
    if (mode != kFirst &&
        !state().sdl.SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
        log::info("window: present mode {} refused ({}); it keeps {}", static_cast<int>(mode),
                  state().realSdl.SDL_GetError(), static_cast<int>(kFirst));
        return true;
    }
    log::info("window: present mode {}, {}", static_cast<int>(mode), monitorText(rate));
    return true;
}

// Gets the game its next window image: tells the view before, how long it took and what it got.
template <class Function>
bool windowImage(Function get, SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                 Uint32 *width, Uint32 *height) {
    stereo::StereoView *view = activeView();
    if (view == nullptr) {
        return get(commands, window, texture, width, height);
    }
    view->windowRequested(commands);
    const Uint64 before = state().realSdl.SDL_GetTicksNS();
    Uint32 imageWidth = 0;
    Uint32 imageHeight = 0;
    const bool result = get(commands, window, texture, &imageWidth, &imageHeight);
    if (!result) {
        state().graphicsLoss.look();
    }
    view->windowWaited(static_cast<double>(state().realSdl.SDL_GetTicksNS() - before) / SDL_NS_PER_MS);
    view->windowAcquired(commands, window, result && texture != nullptr ? *texture : nullptr, imageWidth, imageHeight);
    if (width != nullptr) {
        *width = imageWidth;
    }
    if (height != nullptr) {
        *height = imageHeight;
    }
    return result;
}

bool SDLCALL acquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                              Uint32 *width, Uint32 *height) {
    return windowImage(state().sdl.SDL_AcquireGPUSwapchainTexture, commands, window, texture, width, height);
}

bool SDLCALL waitAndAcquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                                     Uint32 *width, Uint32 *height) {
    return windowImage(state().sdl.SDL_WaitAndAcquireGPUSwapchainTexture, commands, window, texture, width, height);
}

bool SDLCALL submit(SDL_GPUCommandBuffer *commands) {
    stereo::StereoView *view = activeView();
    if (view != nullptr) {
        view->submitting(commands);
    }
    const bool result = state().sdl.SDL_SubmitGPUCommandBuffer(commands);
    if (!result) {
        state().graphicsLoss.look();  // before the game or the mod goes on with a device that may be gone
    }
    if (view != nullptr) {
        view->submitted(commands);
    }
    return result;
}

SDL_GPUFence *SDLCALL submitWithFence(SDL_GPUCommandBuffer *commands) {
    stereo::StereoView *view = activeView();
    if (view != nullptr) {
        view->submitting(commands);
    }
    SDL_GPUFence *fence = state().sdl.SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence == nullptr) {
        state().graphicsLoss.look();
    }
    if (view != nullptr) {
        view->submitted(commands);
    }
    return fence;
}

// With the debug setting only: the game waits for the graphics card to end commands it sent, as its world's step does
// for the loose dirt and the ground before it reads them back. How long goes to the table of frames, for the render
// thread's waits: two readings of the clock for each, a few in a frame.
bool SDLCALL waitForFences(SDL_GPUDevice *device, bool all, SDL_GPUFence *const *fences, Uint32 count) {
    stereo::StereoView *view = activeView();
    if (view == nullptr) {
        return state().sdl.SDL_WaitForGPUFences(device, all, fences, count);
    }
    const Uint64 before = state().realSdl.SDL_GetTicksNS();
    const bool result = state().sdl.SDL_WaitForGPUFences(device, all, fences, count);
    view->fencesWaited(static_cast<double>(state().realSdl.SDL_GetTicksNS() - before) / SDL_NS_PER_MS);
    return result;
}

SDL_GPURenderPass *SDLCALL beginRenderPass(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets,
                                           Uint32 count, const SDL_GPUDepthStencilTargetInfo *depth) {
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->passStarted(commands, targets, count, depth);
    }
    SDL_GPURenderPass *pass = state().sdl.SDL_BeginGPURenderPass(commands, targets, count, depth);
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->passBegun(pass, targets, count, depth);
    }
    return pass;
}

void SDLCALL blit(SDL_GPUCommandBuffer *commands, const SDL_GPUBlitInfo *info) {
    stereo::StereoView *view = info != nullptr ? activeView() : nullptr;
    if (view == nullptr) {
        state().sdl.SDL_BlitGPUTexture(commands, info);
        return;
    }
    if (stereo::RunCensus *const census = view->census(); census != nullptr) {
        census->blitted(info->source.texture, info->destination.texture);
    }
    if (stereo::PassReplay *const replay = view->replay(); replay != nullptr) {
        replay->blitted(info->source.texture, info->destination.texture);
    }
    SDL_GPUBlitInfo shown = *info;
    // With the debug setting, the monitor's picture is between two marks of time.
    const stereo::StereoView::WindowCopy copy = view->windowBlit(commands, shown);
    if (copy == stereo::StereoView::WindowCopy::none) {
        return;  // the monitor shows nothing of the eyes: no copy
    }
    const bool ofEye = copy == stereo::StereoView::WindowCopy::eye;
    if (ofEye) {
        view->mark(commands, GraphicsMark::beforeWindow);
    }
    state().sdl.SDL_BlitGPUTexture(commands, &shown);
    if (ofEye) {
        view->mark(commands, GraphicsMark::window);
    }
}

// Any thread, once for each sampler the game makes: with the setting, the samplers of its textures filter at 16
// times anisotropy, as a picture seen at a slant (the ground ahead) stays sharp; and when the game started with DLSS,
// which has it draw fewer pixels than are shown, they read the textures as fine as the picture shown needs them (a
// mip bias below 0, StereoView::textureBias). Not those that compare depth (the shadows') or are not filtered with
// mipmaps (the picture's own passes). Nothing in a frame.
SDL_GPUSampler *SDLCALL createSampler(SDL_GPUDevice *device, const SDL_GPUSamplerCreateInfo *info) {
    constexpr float kAnisotropy = 16.0f;  // the most Direct3D 12 allows
    const bool ofTextures = info != nullptr && !info->enable_compare && info->min_filter == SDL_GPU_FILTER_LINEAR &&
                            info->mipmap_mode == SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    const float bias = ofTextures ? state().view.textureBias() : 0.0f;
    const bool sharpens =
        ofTextures && state().settings.anisotropic && (!info->enable_anisotropy || info->max_anisotropy < kAnisotropy);
    if (!ofTextures || (!sharpens && bias == 0.0f)) {
        return state().sdl.SDL_CreateGPUSampler(device, info);
    }
    SDL_GPUSamplerCreateInfo changed = *info;
    if (sharpens) {
        changed.enable_anisotropy = true;
        changed.max_anisotropy = kAnisotropy;
    }
    changed.mip_lod_bias += bias;
    if (static std::atomic<bool> told = false; bias != 0.0f && !told.exchange(true)) {
        log::info("the first of the game's texture samplers gets {:.2f} added to its mip bias, for DLSS", bias);
    }
    return state().sdl.SDL_CreateGPUSampler(device, &changed);
}

// Any thread, once for each shader the game makes: with a headset, the game gets the mod's copy of its outline shader
// in the place of its own (src/stereo/outline_shaders.h): the steps of its ring on whole pixels, so distant grade
// sticks get an outline and not lines beside them, and each type of outline as the player chose. The game's own when
// it is not the file the copy was written from: every outline then has the ink's width. Nothing in a frame, and the
// same pass on the graphics card.
// Any thread: a pixel shader of machines, or of the ground and nature, whose black ink has a width of its own. Always
// noted, whatever the widths, so that each slider covers its own type alone, also when the player changes them in
// play (product owner, 2026-12-23).
void noteTaggedShader(const SDL_GPUShaderCreateInfo &info, const SDL_GPUShader *shader) {
    if (shader == nullptr || state().device == nullptr || info.stage != SDL_GPU_SHADERSTAGE_FRAGMENT ||
        info.entrypoint == nullptr) {
        return;
    }
    const stereo::OutlineTag tag = stereo::outlineTagOf(info.entrypoint);
    if (tag != stereo::OutlineTag::none) {
        const std::scoped_lock lock(state().tagLock);
        state().taggedShaders.emplace_back(shader, tag);
    }
}

SDL_GPUShader *SDLCALL createShader(SDL_GPUDevice *device, const SDL_GPUShaderCreateInfo *info) {
    if (info != nullptr &&
        (info->entrypoint == nullptr || std::string_view(info->entrypoint) != stereo::kOutlineShaderEntry)) {
        SDL_GPUShader *const shader = state().sdl.SDL_CreateGPUShader(device, info);
        noteTaggedShader(*info, shader);
        return shader;
    }
    const bool isOutline = info != nullptr && state().device != nullptr && info->code != nullptr &&
                           info->format == SDL_GPU_SHADERFORMAT_DXIL && info->stage == SDL_GPU_SHADERSTAGE_FRAGMENT &&
                           info->entrypoint != nullptr &&
                           std::string_view(info->entrypoint) == stereo::kOutlineShaderEntry;
    if (!isOutline) {
        return state().sdl.SDL_CreateGPUShader(device, info);
    }
    if (!stereo::isGameOutlineShader(std::span(info->code, info->code_size))) {
        log::info("outlines: the game's outline shader is not the one the mod knows; it is used as it is, with the "
                  "ink's width for every outline");
        state().view.outlineShaderMade(false);
        state().gameOutlineShader.store(true);
        return state().sdl.SDL_CreateGPUShader(device, info);
    }
    const std::span<const std::uint8_t> code = stereo::outlineShader();
    SDL_GPUShaderCreateInfo own = *info;  // the same entry point, textures, samplers and constants
    own.code = code.data();
    own.code_size = code.size();
    SDL_GPUShader *const shader = state().sdl.SDL_CreateGPUShader(device, &own);  // SDL keeps a copy of the code
    if (shader == nullptr) {
        log::info("outlines: SDL refused the mod's outline shader ({}); the game's is used, with the ink's width for "
                  "every outline",
                  state().sdl.SDL_GetError());
        state().view.outlineShaderMade(false);
        state().gameOutlineShader.store(true);
        return state().sdl.SDL_CreateGPUShader(device, info);
    }
    state().view.outlineShaderMade(true);
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        const ModeSettings &settings = state().settings.modes[mode];
        log::info("outlines: the game draws them with the mod's shader, on whole pixels, fainter below one; {} at "
                  "the start: the black ink {} % on everything else, {} % around grade sticks, {} % on machines, {} % "
                  "on the ground and nature; the white edge {} %; the coloured highlights {} %",
                  playModeWords(mode), settings.outlineInk, settings.outlineSticks, settings.outlineMachines,
                  settings.outlineNature, settings.outlineWhite, settings.outlineColour);
    }
    return shader;
}

// A shader the game is done with: its tag is forgotten, so that a shader made later at the same address is not taken
// for it (review of 2026-12-23). The game releases its shaders as it loads.
void SDLCALL releaseShader(SDL_GPUDevice *device, SDL_GPUShader *shader) {
    {
        const std::scoped_lock lock(state().tagLock);
        std::erase_if(state().taggedShaders, [shader](const auto &tagged) { return tagged.first == shader; });
    }
    state().sdl.SDL_ReleaseGPUShader(device, shader);
}

// The tag of a pipeline's pixel shader, when the black ink on what it draws has a width of its own. Any thread.
stereo::OutlineTag shaderTagOf(const SDL_GPUShader *shader) {
    const std::scoped_lock lock(state().tagLock);
    for (const auto &[tagged, tag] : state().taggedShaders) {
        if (tagged == shader) {
            return tag;
        }
    }
    return stereo::OutlineTag::none;
}

// Whether the normals image keeps what a tag writes into it: a negative depth for the ground and nature, a scaled
// normal for machines, which only a signed float format with an alpha does (review of 2026-12-23). Its format is logged
// once.
bool keepsTags(SDL_GPUTextureFormat format) {
    static std::atomic<bool> logged = false;
    const bool floats =
        format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT || format == SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    if (!logged.exchange(true)) {
        log::info("outlines: the image of normals and depth has the format {}{}", static_cast<int>(format),
                  floats ? "" : ", which cannot keep a negative depth: the black ink's widths by type are left out");
    }
    return floats;
}

// The pipeline of a tagged pixel shader marks what it draws in the normals image: a machine's normal scaled by the
// blend constant, the ground's and nature's depth negated (src/stereo/outline_tags.h); the mod's outline shader then
// draws the black ink on it at its tag's width. Only where the game does not blend its normals already. Made as the
// game loads; on the graphics card a blend where the game wrote.
SDL_GPUGraphicsPipeline *tagPipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo &info,
                                     stereo::OutlineTag tag) {
    constexpr std::size_t kMostTargets = 8;  // SDL's
    const std::uint32_t count = info.target_info.num_color_targets;
    if (count <= stereo::kNormalsTarget || count > kMostTargets) {
        log::info("outlines: a pipeline of {} cannot be tagged ({} pictures)",
                  tag == stereo::OutlineTag::machine ? "machines" : "the ground and nature", count);
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    if (!keepsTags(info.target_info.color_target_descriptions[stereo::kNormalsTarget].format)) {
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    // The game's own outline shader would read a negated depth as it is (review of 2026-12-23). The game may make its
    // pipelines before its outline shader: then nothing tells yet, and they are tagged.
    if (tag == stereo::OutlineTag::nature && state().gameOutlineShader.load()) {
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    if (info.target_info.color_target_descriptions[stereo::kNormalsTarget].blend_state.enable_blend) {
        log::info("outlines: a pipeline of {} cannot be tagged (it blends its normals)",
                  tag == stereo::OutlineTag::machine ? "machines" : "the ground and nature");
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    std::array<SDL_GPUColorTargetDescription, kMostTargets> targets{};
    std::copy_n(info.target_info.color_target_descriptions, count, targets.begin());
    SDL_GPUColorTargetBlendState &blend = targets.at(stereo::kNormalsTarget).blend_state;
    const bool machine = tag == stereo::OutlineTag::machine;
    blend.enable_blend = true;
    blend.src_color_blendfactor = machine ? SDL_GPU_BLENDFACTOR_CONSTANT_COLOR : SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;  // the depth: as it is, or 0 less it for nature
    blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    blend.alpha_blend_op = machine ? SDL_GPU_BLENDOP_ADD : SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    SDL_GPUGraphicsPipelineCreateInfo tagged = info;
    tagged.target_info.color_target_descriptions = targets.data();
    SDL_GPUGraphicsPipeline *const pipeline = state().sdl.SDL_CreateGPUGraphicsPipeline(device, &tagged);
    if (pipeline == nullptr) {
        log::info("outlines: SDL refused a tagged pipeline ({}); the game's is used", state().sdl.SDL_GetError());
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, &info);
    }
    if (machine) {
        state().view.machinesTagged();
    }
    return pipeline;
}

// Any thread: the game may prepare its pipelines while it loads.
SDL_GPUGraphicsPipeline *SDLCALL createPipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *info) {
    if (info == nullptr) {
        return state().sdl.SDL_CreateGPUGraphicsPipeline(device, info);
    }
    state().view.pipelineCreated(*info);
    const stereo::OutlineTag tag = shaderTagOf(info->fragment_shader);
    if (tag != stereo::OutlineTag::none) {
        return tagPipeline(device, *info, tag);
    }
    return state().sdl.SDL_CreateGPUGraphicsPipeline(device, info);
}

// On any thread: the view must not take a new texture at the same address for the one it knew.
void SDLCALL releaseTexture(SDL_GPUDevice *device, SDL_GPUTexture *texture) {
    state().view.textureReleased(texture);
    state().sdl.SDL_ReleaseGPUTexture(device, texture);
}

// Whether to leave out what the game draws now: it is only asked where the seat is, or it draws the driver.
bool leavesOut() {
    stereo::StereoView *view = activeView();
    return view != nullptr && view->drawCall();
}

// While One Run draws both eyes from one run of the renderer: what plays the eye's passes again; else nullptr.
stereo::PassReplay *replayed() {
    stereo::StereoView *view = activeView();
    return view != nullptr ? view->replay() : nullptr;
}

// With the debug setting, while the renderer runs: the census of the run, which counts a draw; else nullptr.
stereo::RunCensus *countedDraw() {
    stereo::StereoView *view = activeView();
    stereo::RunCensus *const census = view != nullptr ? view->census() : nullptr;
    if (census != nullptr) {
        census->drawn();
    }
    return census;
}

using SdlTime = stereo::RunCensus::SdlTime;

void SDLCALL draw(SDL_GPURenderPass *pass, Uint32 vertices, Uint32 instances, Uint32 firstVertex,
                  Uint32 firstInstance) {
    if (!leavesOut()) {
        if (stereo::PassReplay *const replay = replayed(); replay != nullptr) {
            replay->draw(vertices, instances, firstVertex, firstInstance);
        }
        const SdlTime time(countedDraw());
        state().sdl.SDL_DrawGPUPrimitives(pass, vertices, instances, firstVertex, firstInstance);
    }
}

void SDLCALL drawIndexed(SDL_GPURenderPass *pass, Uint32 indices, Uint32 instances, Uint32 firstIndex,
                         Sint32 vertexOffset, Uint32 firstInstance) {
    if (!leavesOut()) {
        if (stereo::PassReplay *const replay = replayed(); replay != nullptr) {
            replay->drawIndexed(indices, instances, firstIndex, vertexOffset, firstInstance);
        }
        const SdlTime time(countedDraw());
        state().sdl.SDL_DrawGPUIndexedPrimitives(pass, indices, instances, firstIndex, vertexOffset, firstInstance);
    }
}

void SDLCALL drawIndirect(SDL_GPURenderPass *pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count) {
    if (!leavesOut()) {
        if (stereo::PassReplay *const replay = replayed(); replay != nullptr) {
            replay->drawIndirect(buffer, offset, count, false);
        }
        const SdlTime time(countedDraw());
        state().sdl.SDL_DrawGPUPrimitivesIndirect(pass, buffer, offset, count);
    }
}

void SDLCALL drawIndexedIndirect(SDL_GPURenderPass *pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count) {
    if (!leavesOut()) {
        if (stereo::PassReplay *const replay = replayed(); replay != nullptr) {
            replay->drawIndirect(buffer, offset, count, true);
        }
        const SdlTime time(countedDraw());
        state().sdl.SDL_DrawGPUIndexedPrimitivesIndirect(pass, buffer, offset, count);
    }
}

std::span<const std::byte> shaderConstants(const void *data, Uint32 length, bool forPixels = false) {
    const std::span given(static_cast<const std::byte *>(data), length);
    stereo::StereoView *view = data != nullptr ? activeView() : nullptr;
    return view != nullptr ? view->constants(given, forPixels) : given;
}

// With the debug setting, while the renderer runs: the census of the run, which counts the constants; else nullptr.
stereo::RunCensus *countedPush(stereo::RunCensus::Stage stage, Uint32 slot, Uint32 length) {
    stereo::StereoView *view = activeView();
    stereo::RunCensus *const census = view != nullptr ? view->census() : nullptr;
    if (census != nullptr) {
        census->pushed(stage, slot, length);
    }
    return census;
}

void SDLCALL pushVertexData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    if (stereo::StereoView *view = slot == 0 ? activeView() : nullptr; view != nullptr) {
        view->objectStarts();
    }
    const std::span<const std::byte> given = shaderConstants(data, length);
    if (stereo::PassReplay *const replay = replayed(); replay != nullptr && data != nullptr) {
        replay->pushed(stereo::PassReplay::Stage::vertex, slot, std::span(static_cast<const std::byte *>(data), length),
                       given);
    }
    const SdlTime time(countedPush(stereo::RunCensus::Stage::vertex, slot, length));
    state().sdl.SDL_PushGPUVertexUniformData(commands, slot, given.data(), length);
}

void SDLCALL pushFragmentData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    const std::span<const std::byte> given = shaderConstants(data, length, true);
    if (stereo::PassReplay *const replay = replayed(); replay != nullptr && data != nullptr) {
        replay->pushed(stereo::PassReplay::Stage::fragment, slot,
                       std::span(static_cast<const std::byte *>(data), length), given);
    }
    const SdlTime time(countedPush(stereo::RunCensus::Stage::fragment, slot, length));
    state().sdl.SDL_PushGPUFragmentUniformData(commands, slot, given.data(), length);
}

void SDLCALL pushComputeData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    std::span given(static_cast<const std::byte *>(data), length);
    if (stereo::StereoView *const view = data != nullptr ? activeView() : nullptr; view != nullptr) {
        given = view->computeConstants(given);
    }
    const SdlTime time(countedPush(stereo::RunCensus::Stage::compute, slot, length));
    state().sdl.SDL_PushGPUComputeUniformData(commands, slot, given.data(), length);
}

}  // namespace

void installSdlHooks(SdlTable &game, int sdlVersion) {
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK) {
        log::info("no hooks on the game ({}); it stays flat", MH_StatusToString(status));
        return;
    }
    HookState &hooks = state();
    hooks.settings = loadSettings(modFolder() / kSettingsFile);
    const ModeSettings &inVr = hooks.settings.modes[PlayMode::vr];
    const ModeSettings &onDesktop = hooks.settings.modes[PlayMode::desktop];
    log::info("settings: level horizon {} in VR, {} on the desktop; smoothing {} in VR, {} on the desktop; the "
              "driver's seat bounces {} in VR, {} on the desktop; resolution {} %",
              inVr.levelHorizon ? "on" : "off", onDesktop.levelHorizon ? "on" : "off",
              settings_text::smoothingText(inVr.smoothing), settings_text::smoothingText(onDesktop.smoothing),
              inVr.seatTravel ? "on" : "off", onDesktop.seatTravel ? "on" : "off", hooks.settings.resolution);
    gamedata::leaveBucketAlone();
    if (!hooks.settings.improvedMirrors) {
        log::info("mirrors: as the game makes them (improved mirrors off)");
    }
    if (const bool flat = playsFlat(); mayHoldSeat(hooks.settings, flat)) {
        gamedata::hookDriverSeat((flat ? onDesktop : inVr).seatTravel);
    }
    hooks.sdlVersion = sdlVersion;
    // Below all others, the copies of the table the mod draws with included: it repeats the game's binds with those,
    // and plays them again for the other eye.
    installMissingTextureGuard(game, &playedNow);
    hooks.realSdl = game;
    ui::installInterfaceHooks(game, hooks.interfaceMirror);
    // Below the hooks of this file, which so see the textures the game names.
    stereo::installImageRedirect(game);
    installInputHiding(game, {.menuOpen = [] { return state().view.menuOpen(); },
                              .hidesButton = &hidesJoystickButton,
                              .hatForGame = &hatForGame});
    hooks.sdl = game;
    game_clock::prepare(game);  // its hooks go in only with the Steady Game Clock setting, in the headset
    game.SDL_PollEvent = &pollEvent;
    game.SDL_GetKeyboardState = &getKeyboardState;
    game.SDL_GetGamepadAxis = &getGamepadAxis;
    game.SDL_GetGamepadButton = &getGamepadButton;
    game.SDL_CreateGPUDevice = &createDevice;
    game.SDL_CreateGPUDeviceWithProperties = &createDeviceWithProperties;
    game.SDL_DestroyGPUDevice = &destroyDevice;
    game.SDL_Quit = &quit;
    game.SDL_ClaimWindowForGPUDevice = &claimWindow;
    game.SDL_SetGPUSwapchainParameters = &setSwapchain;
    game.SDL_AcquireGPUSwapchainTexture = &acquireSwapchain;
    game.SDL_WaitAndAcquireGPUSwapchainTexture = &waitAndAcquireSwapchain;
    game.SDL_SubmitGPUCommandBuffer = &submit;
    game.SDL_SubmitGPUCommandBufferAndAcquireFence = &submitWithFence;
    if (hooks.settings.debug) {
        game.SDL_WaitForGPUFences = &waitForFences;  // only timed, for the table of frames
    }
    game.SDL_BeginGPURenderPass = &beginRenderPass;
    game.SDL_BlitGPUTexture = &blit;
    game.SDL_ReleaseGPUTexture = &releaseTexture;
    game.SDL_CreateGPUGraphicsPipeline = &createPipeline;
    game.SDL_CreateGPUSampler = &createSampler;
    game.SDL_CreateGPUShader = &createShader;
    game.SDL_ReleaseGPUShader = &releaseShader;
    game.SDL_DrawGPUPrimitives = &draw;
    game.SDL_DrawGPUIndexedPrimitives = &drawIndexed;
    game.SDL_DrawGPUPrimitivesIndirect = &drawIndirect;
    game.SDL_DrawGPUIndexedPrimitivesIndirect = &drawIndexedIndirect;
    game.SDL_PushGPUVertexUniformData = &pushVertexData;
    game.SDL_PushGPUFragmentUniformData = &pushFragmentData;
    game.SDL_PushGPUComputeUniformData = &pushComputeData;
    // Above every other hook: the census of a run with the debug setting.
    prepareRecordHooks(game, &activeView);
    if (hooks.settings.debug) {
        installRecordHooks();
    }
}

}  // namespace dtvr
