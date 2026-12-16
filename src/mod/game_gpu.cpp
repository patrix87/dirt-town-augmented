// game_gpu.cpp - finding the game's Direct3D 12 queue inside SDL's GPU device.
// SDL has no public way to its queue. The mod ships SDL itself, one build pinned by its hash (CMakeLists.txt), so the
// layout of that build's private structures is known and cannot change under the mod.
#include "mod/game_gpu.h"
#include <cstddef>
#include <string_view>

namespace dtvr {
namespace {

// Measured on SDL's official x64 build of 3.4.0 (2026-12-15); measure again when SDL is changed.
constexpr int kMeasuredSdlVersion = 3004000;
constexpr std::size_t kRendererInDevice = 0x298;  // SDL_GPUDevice::driverData, a D3D12Renderer
constexpr std::size_t kDeviceInRenderer = 0;      // D3D12Renderer::sdlGPUDevice, back to the SDL_GPUDevice
constexpr std::size_t kQueueInRenderer = 0x90;    // D3D12Renderer::commandQueue

void *pointerAt(const void *object, std::size_t offset) {
    return *reinterpret_cast<void *const *>(static_cast<const std::byte *>(object) + offset);
}

}  // namespace

Microsoft::WRL::ComPtr<ID3D12CommandQueue> gameQueue(const SDL_GPUDevice *device, int sdlVersion, const char *driver) {
    if (device == nullptr || driver == nullptr || sdlVersion != kMeasuredSdlVersion ||
        std::string_view(driver) != "direct3d12") {
        return nullptr;
    }
    const void *renderer = pointerAt(device, kRendererInDevice);
    if (renderer == nullptr || pointerAt(renderer, kDeviceInRenderer) != device) {
        return nullptr;
    }
    return static_cast<ID3D12CommandQueue *>(pointerAt(renderer, kQueueInRenderer));
}

}  // namespace dtvr
