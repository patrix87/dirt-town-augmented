// sdl_hooks.cpp - following the game through its SDL calls: the headset starts with the game's graphics device, gets a
// frame with each of the game's frames, and stops before the device goes.
#include "mod/sdl_hooks.h"
#include "mod/sdl_table.h"
#include <memory>
#include <windows.h>
#include <MinHook.h>
#include <SDL3/SDL.h>
#include "gamedata/driver_seat.h"
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/stereo_view.h"

namespace dtvr {
namespace {

struct HookState {
    int sdlVersion = 0;
    decltype(&SDL_CreateGPUDevice) createDevice = nullptr;
    decltype(&SDL_CreateGPUDeviceWithProperties) createDeviceWithProperties = nullptr;
    decltype(&SDL_DestroyGPUDevice) destroyDevice = nullptr;
    decltype(&SDL_GetGPUDeviceDriver) deviceDriver = nullptr;
    decltype(&SDL_AcquireGPUSwapchainTexture) acquireSwapchain = nullptr;
    decltype(&SDL_WaitAndAcquireGPUSwapchainTexture) waitAndAcquireSwapchain = nullptr;
    decltype(&SDL_SubmitGPUCommandBuffer) submit = nullptr;
    decltype(&SDL_SubmitGPUCommandBufferAndAcquireFence) submitWithFence = nullptr;
    decltype(&SDL_BeginGPURenderPass) beginRenderPass = nullptr;
    decltype(&SDL_PushGPUVertexUniformData) pushVertexData = nullptr;
    decltype(&SDL_PushGPUFragmentUniformData) pushFragmentData = nullptr;
    decltype(&SDL_PushGPUComputeUniformData) pushComputeData = nullptr;
    stereo::SdlGpu gpu;

    SDL_GPUDevice *device = nullptr;  // the device the headset runs on; nullptr: flat
    DWORD thread = 0;                 // the one that created it, and draws
    stereo::StereoView view;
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
    const auto queue = gameQueue(device, hooks.sdlVersion, hooks.deviceDriver(device));
    if (!queue) {
        log::write("the game does not draw with Direct3D 12; it stays flat");
        return;
    }
    if (hooks.view.start(device, queue.Get(), hooks.gpu)) {
        hooks.thread = GetCurrentThreadId();
        hooks.device = device;
    }
}

SDL_GPUDevice *SDLCALL createDevice(SDL_GPUShaderFormat formats, bool debug, const char *name) {
    SDL_GPUDevice *device = state().createDevice(formats, debug, name);
    startHeadset(device);
    return device;
}

SDL_GPUDevice *SDLCALL createDeviceWithProperties(SDL_PropertiesID properties) {
    SDL_GPUDevice *device = state().createDeviceWithProperties(properties);
    startHeadset(device);
    return device;
}

void SDLCALL destroyDevice(SDL_GPUDevice *device) {
    HookState &hooks = state();
    if (device != nullptr && device == hooks.device) {
        hooks.view.stop();
        hooks.device = nullptr;
    }
    hooks.destroyDevice(device);
}

bool SDLCALL acquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                              Uint32 *width, Uint32 *height) {
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->windowRequested(commands);
    }
    return state().acquireSwapchain(commands, window, texture, width, height);
}

bool SDLCALL waitAndAcquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                                     Uint32 *width, Uint32 *height) {
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->windowRequested(commands);
    }
    return state().waitAndAcquireSwapchain(commands, window, texture, width, height);
}

bool SDLCALL submit(SDL_GPUCommandBuffer *commands) {
    const bool result = state().submit(commands);
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->submitted(commands);
    }
    return result;
}

SDL_GPUFence *SDLCALL submitWithFence(SDL_GPUCommandBuffer *commands) {
    SDL_GPUFence *fence = state().submitWithFence(commands);
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->submitted(commands);
    }
    return fence;
}

SDL_GPURenderPass *SDLCALL beginRenderPass(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets,
                                           Uint32 count, const SDL_GPUDepthStencilTargetInfo *depth) {
    if (stereo::StereoView *view = activeView(); view != nullptr) {
        view->passStarted(targets, count);
    }
    return state().beginRenderPass(commands, targets, count, depth);
}

std::span<const std::byte> shaderConstants(const void *data, Uint32 length) {
    const std::span given(static_cast<const std::byte *>(data), length);
    stereo::StereoView *view = data != nullptr ? activeView() : nullptr;
    return view != nullptr ? view->constants(given) : given;
}

void SDLCALL pushVertexData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().pushVertexData(commands, slot, shaderConstants(data, length).data(), length);
}

void SDLCALL pushFragmentData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().pushFragmentData(commands, slot, shaderConstants(data, length).data(), length);
}

void SDLCALL pushComputeData(SDL_GPUCommandBuffer *commands, Uint32 slot, const void *data, Uint32 length) {
    state().pushComputeData(commands, slot, shaderConstants(data, length).data(), length);
}

}  // namespace

void installSdlHooks(void *table, int sdlVersion) {
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK) {
        log::info("no hooks on the game ({}); it stays flat", MH_StatusToString(status));
        return;
    }
    gamedata::holdDriverSeats();
    const SdlTable sdl(table);
    HookState &hooks = state();
    hooks.sdlVersion = sdlVersion;
    hooks.deviceDriver = sdl.original<decltype(&SDL_GetGPUDeviceDriver)>(SdlFunction::SDL_GetGPUDeviceDriver);
    hooks.gpu = {
        .createTexture = sdl.original<decltype(&SDL_CreateGPUTexture)>(SdlFunction::SDL_CreateGPUTexture),
        .releaseTexture = sdl.original<decltype(&SDL_ReleaseGPUTexture)>(SdlFunction::SDL_ReleaseGPUTexture),
        .beginCopyPass = sdl.original<decltype(&SDL_BeginGPUCopyPass)>(SdlFunction::SDL_BeginGPUCopyPass),
        .copyTexture = sdl.original<decltype(&SDL_CopyGPUTextureToTexture)>(SdlFunction::SDL_CopyGPUTextureToTexture),
        .endCopyPass = sdl.original<decltype(&SDL_EndGPUCopyPass)>(SdlFunction::SDL_EndGPUCopyPass),
    };
    hooks.createDevice = sdl.replace(SdlFunction::SDL_CreateGPUDevice, &createDevice);
    hooks.createDeviceWithProperties =
        sdl.replace(SdlFunction::SDL_CreateGPUDeviceWithProperties, &createDeviceWithProperties);
    hooks.destroyDevice = sdl.replace(SdlFunction::SDL_DestroyGPUDevice, &destroyDevice);
    hooks.acquireSwapchain = sdl.replace(SdlFunction::SDL_AcquireGPUSwapchainTexture, &acquireSwapchain);
    hooks.waitAndAcquireSwapchain =
        sdl.replace(SdlFunction::SDL_WaitAndAcquireGPUSwapchainTexture, &waitAndAcquireSwapchain);
    hooks.submit = sdl.replace(SdlFunction::SDL_SubmitGPUCommandBuffer, &submit);
    hooks.submitWithFence = sdl.replace(SdlFunction::SDL_SubmitGPUCommandBufferAndAcquireFence, &submitWithFence);
    hooks.beginRenderPass = sdl.replace(SdlFunction::SDL_BeginGPURenderPass, &beginRenderPass);
    hooks.pushVertexData = sdl.replace(SdlFunction::SDL_PushGPUVertexUniformData, &pushVertexData);
    hooks.pushFragmentData = sdl.replace(SdlFunction::SDL_PushGPUFragmentUniformData, &pushFragmentData);
    hooks.pushComputeData = sdl.replace(SdlFunction::SDL_PushGPUComputeUniformData, &pushComputeData);
}

}  // namespace dtvr
