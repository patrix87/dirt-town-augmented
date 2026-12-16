// game_gpu.h - the Direct3D 12 queue behind the game's SDL_GPU device.
#pragma once
#include <d3d12.h>
#include <wrl/client.h>

struct SDL_GPUDevice;

namespace dtvr {

// The queue the game draws with; null when the device is not a Direct3D 12 device of the SDL build the mod ships.
Microsoft::WRL::ComPtr<ID3D12CommandQueue> gameQueue(const SDL_GPUDevice *device, int sdlVersion, const char *driver);

}  // namespace dtvr
