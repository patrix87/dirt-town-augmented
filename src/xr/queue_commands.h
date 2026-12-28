// queue_commands.h - commands of the mod's own on a Direct3D 12 queue, the game's or the headset's, which the graphics
// card runs after the work already on it: one command list, three allocators and a fence.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <d3d12.h>
#include <wrl/client.h>

namespace dtvr::xr {

class QueueCommands {
  public:
    static constexpr std::size_t kMostKept = 8;  // resources one list can keep: two eyes of three images, and two more
    static constexpr std::size_t kAhead = 3;     // lists that may be on their way to the graphics card at once

    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue);

    // A list to record commands into, until submit(). Waits for the graphics card when it is three lists behind.
    // nullptr with the error in `result` when there is none.
    ID3D12GraphicsCommandList *begin(HRESULT &result);

    // Keeps a resource the list being recorded uses until the graphics card has run it: its owner may release it at
    // once. Up to kMostKept of them; false for one more, which is not kept.
    bool keep(ID3D12Resource *resource);

    // Sends the list to the queue. after: the queue first waits, on the graphics card, until that fence, which work
    // on another queue signals, has reached `value`.
    HRESULT submit(ID3D12Fence *after = nullptr, UINT64 value = 0);

    // Which of the kAhead lists is being recorded, after begin(): the graphics card has run the one before it in
    // this place.
    std::size_t place() const {
        return next_;
    }

    // The fence, and the value it has once the graphics card has run the list sent last.
    ID3D12Fence *fence() const {
        return fence_.Get();
    }

    UINT64 last() const {
        return last_;
    }

    // Until the graphics card has run every list.
    void wait() const;

  private:
    HRESULT waitFor(UINT64 value) const;

    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    std::array<Microsoft::WRL::ComPtr<ID3D12CommandAllocator>, kAhead> allocators_;
    std::array<std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, kMostKept>, kAhead> kept_;
    std::array<UINT64, kAhead> done_{};  // the fence's value once the allocator's last list has run
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list_;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    UINT64 last_ = 0;
    std::size_t next_ = 0;
    std::size_t keeping_ = 0;  // resources kept for the list being recorded
};

// A change of the state a whole image is in.
D3D12_RESOURCE_BARRIER transition(ID3D12Resource *image, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);

}  // namespace dtvr::xr
