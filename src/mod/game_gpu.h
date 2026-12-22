// game_gpu.h - the Direct3D 12 objects behind the game's SDL_GPU device and textures.
#pragma once
#include <SDL3/SDL_gpu.h>
#include <d3d12.h>
#include <wrl/client.h>

namespace dtvr {

// The queue the game draws with; null when the device is not a Direct3D 12 device of the SDL build the mod ships.
Microsoft::WRL::ComPtr<ID3D12CommandQueue> gameQueue(const SDL_GPUDevice *device, int sdlVersion, const char *driver);

// How the game created the texture. Only for devices gameQueue() has accepted, as the next one.
const SDL_GPUTextureCreateInfo &textureInfo(const SDL_GPUTexture *texture);

// Whether it can be shown on a screen, or in the headset: 8 bits per colour.
bool isPicture(const SDL_GPUTextureCreateInfo &info);

// The Direct3D 12 resource of a texture.
ID3D12Resource *textureResource(const SDL_GPUTexture *texture);

// The Direct3D 12 command list SDL records a command buffer of this device into, from when the buffer is acquired
// until it is submitted: only for the debug setting's marks of time, which change nothing of the list's state. nullptr
// when the buffer is not laid out as the mod knows it.
ID3D12GraphicsCommandList *commandList(const SDL_GPUCommandBuffer *commands, const SDL_GPUDevice *device);

}  // namespace dtvr
