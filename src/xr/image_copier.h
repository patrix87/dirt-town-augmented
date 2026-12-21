// image_copier.h - copying whole images on the game's Direct3D 12 queue, after the work already on it.
#pragma once
#include <array>
#include <cstddef>
#include <span>
#include "xr/openxr_d3d12.h"
#include <wrl/client.h>

namespace dtvr::xr {

struct ImageCopy {
    ID3D12Resource *from = nullptr;  // in the ALL_SHADER_RESOURCE state, before and after
    ID3D12Resource *into = nullptr;  // in the RENDER_TARGET state, before and after
};

class ImageCopier {
  public:
    static constexpr std::size_t kMostImages = 5;  // in one call of copy: two eyes and three panels

    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue);
    // Keeps the images copied from until the graphics card is done with them: their owner may release them at once.
    HRESULT copy(std::span<const ImageCopy> copies);

    // Until the graphics card has made every copy.
    void wait() const;

  private:
    static constexpr std::size_t kAhead = 3;  // copies that may be on their way to the graphics card at once

    HRESULT waitFor(UINT64 value) const;

    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    std::array<Microsoft::WRL::ComPtr<ID3D12CommandAllocator>, kAhead> allocators_;
    std::array<std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, kMostImages>, kAhead> sources_;
    std::array<UINT64, kAhead> done_{};  // the fence's value once the allocator's last copy is made
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list_;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    UINT64 last_ = 0;
    std::size_t next_ = 0;
};

}  // namespace dtvr::xr
