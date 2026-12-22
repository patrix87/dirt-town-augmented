// sdl_hooks.cpp - following the game through its SDL calls: the headset starts with the game's graphics device, gets a
// frame with each of the game's frames, and stops before the device goes.
#include "mod/sdl_hooks.h"
#include <atomic>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string_view>
#include <windows.h>
#include <MinHook.h>
#include "common/settings.h"
#include "gamedata/bucket_follow.h"
#include "gamedata/driver_seat.h"
#include "gamedata/flat_mirrors.h"
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "mod/module_paths.h"
#include "stereo/image_redirect.h"
#include "stereo/outline_shaders.h"
#include "stereo/stereo_view.h"
#include "ui/interface_hooks.h"
#include "ui/interface_mirror.h"

namespace dtvr {
namespace {

struct HookState {
    int sdlVersion = 0;
    Settings settings;  // as the player left them
    SdlTable realSdl;   // without any hooks
    SdlTable sdl;       // as it was before these hooks

    SDL_GPUDevice *device = nullptr;  // the device the headset runs on; nullptr: flat
    DWORD thread = 0;                 // the one that created it, and draws
    ui::InterfaceMirror interfaceMirror;
    stereo::StereoView view{interfaceMirror};
};

HookState &state() {
    // Never destroyed: when the game ends without destroying its device, the destructor would call OpenXR while
    // Windows unloads the DLLs.
    static HookState *const instance = std::make_unique<HookState>().release();
    return *instance;
}

// The stereo view, for calls that concern it: with a headset, on the render thread. Other threads load and prepare.
stereo::StereoView *activeView() {
    HookState &hooks = state();
    return hooks.device != nullptr && GetCurrentThreadId() == hooks.thread ? &hooks.view : nullptr;
}

void startHeadset(SDL_GPUDevice *device) {
    HookState &hooks = state();
    if (device == nullptr || hooks.device != nullptr) {
        return;
    }
    const auto queue = gameQueue(device, hooks.sdlVersion, hooks.sdl.SDL_GetGPUDeviceDriver(device));
    if (!queue) {
        log::write("the game does not draw with Direct3D 12; it stays flat");
        return;
    }
    if (hooks.view.start(device, queue.Get(), hooks.realSdl, hooks.settings)) {
        hooks.interfaceMirror.start(device, hooks.realSdl);
        hooks.thread = GetCurrentThreadId();
        hooks.device = device;
    }
}

// Whether the mouse looks around: not while the game shows a cursor, in a menu.
bool isLook(const SdlTable &sdl, const SDL_MouseMotionEvent &motion) {
    return !sdl.SDL_CursorVisible() || sdl.SDL_GetWindowRelativeMouseMode(sdl.SDL_GetWindowFromID(motion.windowID));
}

bool SDLCALL pollEvent(SDL_Event *event) {
    const bool got = state().sdl.SDL_PollEvent(event);
    if (got && event != nullptr && event->type == SDL_EVENT_MOUSE_MOTION) {
        if (stereo::StereoView *view = activeView(); view != nullptr && isLook(state().realSdl, event->motion)) {
            view->lookInput().mouseMoved(event->motion.xrel, event->motion.yrel, event->motion.state != 0);
        }
    }
    return got;
}

Sint16 SDLCALL getGamepadAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis) {
    const Sint16 value = state().sdl.SDL_GetGamepadAxis(gamepad, axis);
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
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        down = !view->hidesButton(gamepad, button) && down;  // asked for every button: it notes the gamepad too
        if (button == SDL_GAMEPAD_BUTTON_DPAD_LEFT || button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
            view->lookInput().sideButton(down);
        } else if (button == SDL_GAMEPAD_BUTTON_DPAD_UP || button == SDL_GAMEPAD_BUTTON_DPAD_DOWN) {
            view->lookInput().upDownButton(down);
        } else if (button == SDL_GAMEPAD_BUTTON_LEFT_STICK) {
            view->lookInput().leftStickIn(down);
        }
    }
    return down;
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

void SDLCALL destroyDevice(SDL_GPUDevice *device) {
    HookState &hooks = state();
    if (device != nullptr && device == hooks.device) {
        hooks.view.stop();
        hooks.interfaceMirror.stop();
        hooks.device = nullptr;
    }
    hooks.sdl.SDL_DestroyGPUDevice(device);
}

// How the window shows its images: with a headset, without waiting for the monitor. That would hold up the graphics
// card, and the headset's pictures with it.
SDL_GPUPresentMode presentMode(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUPresentMode wanted) {
    const HookState &hooks = state();
    if (hooks.device == nullptr || device != hooks.device) {
        return wanted;
    }
    for (const SDL_GPUPresentMode mode : {SDL_GPU_PRESENTMODE_MAILBOX, SDL_GPU_PRESENTMODE_IMMEDIATE}) {
        if (hooks.realSdl.SDL_WindowSupportsGPUPresentMode(device, window, mode)) {
            return mode;
        }
    }
    return wanted;
}

bool SDLCALL setSwapchain(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition composition,
                          SDL_GPUPresentMode wanted) {
    const SDL_GPUPresentMode mode = presentMode(device, window, wanted);
    log::info("window: the game wants present mode {}, it gets {}", static_cast<int>(wanted), static_cast<int>(mode));
    return state().sdl.SDL_SetGPUSwapchainParameters(device, window, composition, mode);
}

bool SDLCALL claimWindow(SDL_GPUDevice *device, SDL_Window *window) {
    if (!state().sdl.SDL_ClaimWindowForGPUDevice(device, window)) {
        return false;
    }
    // SDL starts a window in this mode; the game may choose another one later.
    const SDL_GPUPresentMode mode = presentMode(device, window, SDL_GPU_PRESENTMODE_VSYNC);
    if (mode != SDL_GPU_PRESENTMODE_VSYNC &&
        !state().sdl.SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
        log::info("window: it waits for the monitor: {}", state().realSdl.SDL_GetError());
    }
    return true;
}

// Gets the game its next window image: tells the view before, and how long it took.
template <class Function>
bool windowImage(Function get, SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                 Uint32 *width, Uint32 *height) {
    stereo::StereoView *view = activeView();
    if (view == nullptr) {
        return get(commands, window, texture, width, height);
    }
    view->windowRequested(commands);
    const Uint64 before = state().realSdl.SDL_GetTicksNS();
    const bool result = get(commands, window, texture, width, height);
    view->windowWaited(static_cast<double>(state().realSdl.SDL_GetTicksNS() - before) / SDL_NS_PER_MS);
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
        view->submitting();
    }
    const bool result = state().sdl.SDL_SubmitGPUCommandBuffer(commands);
    if (view != nullptr) {
        view->submitted(commands);
    }
    return result;
}

SDL_GPUFence *SDLCALL submitWithFence(SDL_GPUCommandBuffer *commands) {
    stereo::StereoView *view = activeView();
    if (view != nullptr) {
        view->submitting();
    }
    SDL_GPUFence *fence = state().sdl.SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (view != nullptr) {
        view->submitted(commands);
    }
    return fence;
}

SDL_GPURenderPass *SDLCALL beginRenderPass(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets,
                                           Uint32 count, const SDL_GPUDepthStencilTargetInfo *depth) {
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->passStarted(targets, count, depth);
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
    SDL_GPUBlitInfo shown = *info;
    // With the debug setting, the monitor's picture is between two marks of time.
    const bool ofEye = view->windowBlit(shown);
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
SDL_GPUShader *SDLCALL createShader(SDL_GPUDevice *device, const SDL_GPUShaderCreateInfo *info) {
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
        return state().sdl.SDL_CreateGPUShader(device, info);
    }
    state().view.outlineShaderMade(true);
    const Settings &settings = state().settings;
    const auto told = [](const OutlineType &outline) {
        return outline.realSize
                   ? std::format("{} mm of real size, {}", outline.millimetres,
                                 settings_text::outlinePlaceText(outline.place))
                   : std::format("{} %, {}", outline.percent, settings_text::outlinePlaceText(outline.place));
    };
    log::info("outlines: the game draws them with the mod's shader, on whole pixels: the black ink {}; the white "
              "edge {}; the coloured highlights {}",
              told(settings.outlineInk), told(settings.outlineWhite), told(settings.outlineColour));
    return shader;
}

// Any thread: the game may prepare its pipelines while it loads.
SDL_GPUGraphicsPipeline *SDLCALL createPipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *info) {
    if (info != nullptr) {
        state().view.pipelineCreated(*info);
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

void SDLCALL draw(SDL_GPURenderPass *pass, Uint32 vertices, Uint32 instances, Uint32 firstVertex,
                  Uint32 firstInstance) {
    if (!leavesOut()) {
        state().sdl.SDL_DrawGPUPrimitives(pass, vertices, instances, firstVertex, firstInstance);
    }
}

void SDLCALL drawIndexed(SDL_GPURenderPass *pass, Uint32 indices, Uint32 instances, Uint32 firstIndex,
                         Sint32 vertexOffset, Uint32 firstInstance) {
    if (!leavesOut()) {
        state().sdl.SDL_DrawGPUIndexedPrimitives(pass, indices, instances, firstIndex, vertexOffset, firstInstance);
    }
}

void SDLCALL drawIndirect(SDL_GPURenderPass *pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count) {
    if (!leavesOut()) {
        state().sdl.SDL_DrawGPUPrimitivesIndirect(pass, buffer, offset, count);
    }
}

void SDLCALL drawIndexedIndirect(SDL_GPURenderPass *pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count) {
    if (!leavesOut()) {
        state().sdl.SDL_DrawGPUIndexedPrimitivesIndirect(pass, buffer, offset, count);
    }
}

std::span<const std::byte> shaderConstants(const void *data, Uint32 length, bool forPixels = false) {
    const std::span given(static_cast<const std::byte *>(data), length);
    stereo::StereoView *view = data != nullptr ? activeView() : nullptr;
    return view != nullptr ? view->constants(given, forPixels) : given;
}

void SDLCALL pushVertexData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    if (stereo::StereoView *view = slot == 0 ? activeView() : nullptr; view != nullptr) {
        view->objectStarts();
    }
    state().sdl.SDL_PushGPUVertexUniformData(commands, slot, shaderConstants(data, length).data(), length);
}

void SDLCALL pushFragmentData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().sdl.SDL_PushGPUFragmentUniformData(commands, slot, shaderConstants(data, length, true).data(), length);
}

void SDLCALL pushComputeData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().sdl.SDL_PushGPUComputeUniformData(commands, slot, shaderConstants(data, length).data(), length);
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
    log::info("settings: level horizon {}, the driver's seat bounces {}, resolution {} %, smoothing {}",
              hooks.settings.levelHorizon ? "on" : "off", hooks.settings.seatTravel ? "on" : "off",
              hooks.settings.resolution, settings_text::smoothingText(hooks.settings.smoothing));
    gamedata::leaveBucketAlone();
    gamedata::flattenMirrors();
    if (!hooks.settings.seatTravel) {
        gamedata::holdDriverSeat();
    }
    hooks.sdlVersion = sdlVersion;
    hooks.realSdl = game;
    ui::installInterfaceHooks(game, hooks.interfaceMirror);
    // Below the hooks of this file, which so see the textures the game names.
    stereo::installImageRedirect(game);
    hooks.sdl = game;
    game.SDL_PollEvent = &pollEvent;
    game.SDL_GetGamepadAxis = &getGamepadAxis;
    game.SDL_GetGamepadButton = &getGamepadButton;
    game.SDL_CreateGPUDevice = &createDevice;
    game.SDL_CreateGPUDeviceWithProperties = &createDeviceWithProperties;
    game.SDL_DestroyGPUDevice = &destroyDevice;
    game.SDL_ClaimWindowForGPUDevice = &claimWindow;
    game.SDL_SetGPUSwapchainParameters = &setSwapchain;
    game.SDL_AcquireGPUSwapchainTexture = &acquireSwapchain;
    game.SDL_WaitAndAcquireGPUSwapchainTexture = &waitAndAcquireSwapchain;
    game.SDL_SubmitGPUCommandBuffer = &submit;
    game.SDL_SubmitGPUCommandBufferAndAcquireFence = &submitWithFence;
    game.SDL_BeginGPURenderPass = &beginRenderPass;
    game.SDL_BlitGPUTexture = &blit;
    game.SDL_ReleaseGPUTexture = &releaseTexture;
    game.SDL_CreateGPUGraphicsPipeline = &createPipeline;
    game.SDL_CreateGPUSampler = &createSampler;
    game.SDL_CreateGPUShader = &createShader;
    game.SDL_DrawGPUPrimitives = &draw;
    game.SDL_DrawGPUIndexedPrimitives = &drawIndexed;
    game.SDL_DrawGPUPrimitivesIndirect = &drawIndirect;
    game.SDL_DrawGPUIndexedPrimitivesIndirect = &drawIndexedIndirect;
    game.SDL_PushGPUVertexUniformData = &pushVertexData;
    game.SDL_PushGPUFragmentUniformData = &pushFragmentData;
    game.SDL_PushGPUComputeUniformData = &pushComputeData;
}

}  // namespace dtvr
