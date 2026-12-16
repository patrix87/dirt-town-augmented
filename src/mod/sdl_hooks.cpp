// sdl_hooks.cpp - following the game through its SDL calls: the headset starts with the game's graphics device, gets a
// frame with each of the game's frames, and stops before the device goes. All of it on the game's render thread.
#include "mod/sdl_hooks.h"
#include "mod/sdl_table.h"
#include <memory>
#include <SDL3/SDL.h>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "xr/headset.h"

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
    SDL_GPUDevice *device = nullptr;  // the device the headset runs on
    xr::Headset headset;
};

HookState &state() {
    // Never destroyed: when the game ends without destroying its device, the destructor would call OpenXR while
    // Windows unloads the DLLs.
    static HookState *const instance = std::make_unique<HookState>().release();
    return *instance;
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
    if (hooks.headset.start(queue.Get())) {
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
        hooks.headset.stop();
        hooks.device = nullptr;
    }
    hooks.destroyDevice(device);
}

bool SDLCALL acquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                              Uint32 *width, Uint32 *height) {
    state().headset.frame();
    return state().acquireSwapchain(commands, window, texture, width, height);
}

bool SDLCALL waitAndAcquireSwapchain(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture **texture,
                                     Uint32 *width, Uint32 *height) {
    state().headset.frame();
    return state().waitAndAcquireSwapchain(commands, window, texture, width, height);
}

}  // namespace

void installSdlHooks(void *table, int sdlVersion) {
    const SdlTable sdl(table);
    HookState &hooks = state();
    hooks.sdlVersion = sdlVersion;
    hooks.createDevice = sdl.replace(SdlFunction::SDL_CreateGPUDevice, &createDevice);
    hooks.createDeviceWithProperties =
        sdl.replace(SdlFunction::SDL_CreateGPUDeviceWithProperties, &createDeviceWithProperties);
    hooks.destroyDevice = sdl.replace(SdlFunction::SDL_DestroyGPUDevice, &destroyDevice);
    hooks.acquireSwapchain = sdl.replace(SdlFunction::SDL_AcquireGPUSwapchainTexture, &acquireSwapchain);
    hooks.waitAndAcquireSwapchain =
        sdl.replace(SdlFunction::SDL_WaitAndAcquireGPUSwapchainTexture, &waitAndAcquireSwapchain);
    hooks.deviceDriver = sdl.original<decltype(&SDL_GetGPUDeviceDriver)>(SdlFunction::SDL_GetGPUDeviceDriver);
}

}  // namespace dtvr
