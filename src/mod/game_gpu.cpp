// game_gpu.cpp - finding Direct3D 12 objects inside SDL's GPU objects.
// SDL has no public way to them. The mod ships SDL itself, one build pinned by its hash (CMakeLists.txt), so the
// layout of that build's private structures is known and cannot change under the mod.
#include "mod/game_gpu.h"
#include <cstddef>
#include <string_view>

namespace dtvr {
namespace {

// Measured on SDL's official x64 build of 3.4.0 (2026-12-15), and the same in 3.4.16: its sources change none of these
// structures before the fields read here (2026-12-21). Check again when SDL is changed.
constexpr int kMeasuredSdlVersion = 3004016;
constexpr std::size_t kRendererInDevice = 0x298;  // SDL_GPUDevice::driverData, a D3D12Renderer
constexpr std::size_t kDeviceInRenderer = 0;      // D3D12Renderer::sdlGPUDevice, back to the SDL_GPUDevice
constexpr std::size_t kQueueInRenderer = 0x90;    // D3D12Renderer::commandQueue

// An SDL_GPUTexture is a D3D12TextureContainer, which begins with the texture's SDL_GPUTextureCreateInfo.
constexpr std::size_t kActiveInContainer = 0x28;  // D3D12TextureContainer::activeTexture
constexpr std::size_t kResourceInTexture = 0x20;  // D3D12Texture::resource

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

const SDL_GPUTextureCreateInfo &textureInfo(const SDL_GPUTexture *texture) {
    return *reinterpret_cast<const SDL_GPUTextureCreateInfo *>(texture);
}

ID3D12Resource *textureResource(const SDL_GPUTexture *texture) {
    return static_cast<ID3D12Resource *>(pointerAt(pointerAt(texture, kActiveInContainer), kResourceInTexture));
}

// What the game shows on a screen has 8 bits per colour; what it works with before that has more.
bool isPicture(const SDL_GPUTextureCreateInfo &info) {
    return info.sample_count == SDL_GPU_SAMPLECOUNT_1 && (info.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB);
}

}  // namespace dtvr
