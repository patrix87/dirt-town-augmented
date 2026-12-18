// graphics_timer.h - how long the graphics card works on a frame: from just before the game's first commands of a frame
// to just after the mod's last ones, on the same queue.
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include "xr/openxr_d3d12.h"
#include <wrl/client.h>

namespace dtvr::xr {

class GraphicsTimer {
  public:
    // Without it there are no times, and nothing else changes.
    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue);

    // Before the frame's first commands go to the queue, and after its last ones. A begin after the first one in a
    // frame does nothing.
    void begin();
    void end();

    // The time of a frame the graphics card has finished since the last call, in milliseconds.
    std::optional<double> take();

    // Until the graphics card has passed every mark.
    void wait() const;

  private:
    static constexpr std::size_t kAhead = 6;  // frames that may be on their way to the graphics card at once

    struct Frame {
        std::array<Microsoft::WRL::ComPtr<ID3D12CommandAllocator>, 2> allocators;  // before and after
        UINT64 done = 0;       // the fence's value once the graphics card has passed both marks
        bool waiting = false;  // for its time to be read
    };

    bool mark(std::size_t which);

    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    Microsoft::WRL::ComPtr<ID3D12QueryHeap> marks_;
    Microsoft::WRL::ComPtr<ID3D12Resource> times_;  // for the processor to read
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list_;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    std::array<Frame, kAhead> frames_;
    UINT64 ticksPerSecond_ = 0;
    UINT64 last_ = 0;
    std::size_t next_ = 0;    // the frame to mark
    std::size_t oldest_ = 0;  // the next one to read
    bool begun_ = false;
};

}  // namespace dtvr::xr
