// queue_commands.cpp - a list is recorded with the allocator whose last list the graphics card has run.
#include "xr/queue_commands.h"

namespace dtvr::xr {

D3D12_RESOURCE_BARRIER transition(ID3D12Resource *image, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {.pResource = image,
                          .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                          .StateBefore = before,
                          .StateAfter = after};
    return barrier;
}

HRESULT QueueCommands::start(ID3D12Device *device, ID3D12CommandQueue *queue) {
    queue_ = queue;
    HRESULT result = device->CreateFence(last_, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_));
    for (auto &allocator : allocators_) {
        if (SUCCEEDED(result)) {
            result = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator));
        }
    }
    if (SUCCEEDED(result)) {
        result = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators_[0].Get(), nullptr,
                                           IID_PPV_ARGS(&list_));
    }
    return SUCCEEDED(result) ? list_->Close() : result;
}

ID3D12GraphicsCommandList *QueueCommands::begin(HRESULT &result) {
    if (!list_) {
        result = E_NOT_VALID_STATE;
        return nullptr;
    }
    ID3D12CommandAllocator *allocator = allocators_.at(next_).Get();
    result = waitFor(done_.at(next_));
    if (SUCCEEDED(result)) {
        result = allocator->Reset();
    }
    if (SUCCEEDED(result)) {
        result = list_->Reset(allocator, nullptr);
    }
    if (FAILED(result)) {
        return nullptr;
    }
    kept_.at(next_) = {};
    keeping_ = 0;
    return list_.Get();
}

bool QueueCommands::keep(ID3D12Resource *resource) {
    if (keeping_ >= kMostKept) {
        return false;
    }
    kept_.at(next_).at(keeping_++) = resource;
    return true;
}

HRESULT QueueCommands::submit(ID3D12Fence *after, UINT64 value) {
    HRESULT result = list_->Close();
    if (SUCCEEDED(result) && after != nullptr) {
        result = queue_->Wait(after, value);
    }
    if (FAILED(result)) {
        return result;
    }
    const std::array<ID3D12CommandList *, 1> lists{list_.Get()};
    queue_->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());
    last_++;
    done_.at(next_) = last_;
    next_ = (next_ + 1) % kAhead;
    return queue_->Signal(fence_.Get(), last_);
}

void QueueCommands::wait() const {
    if (fence_) {
        static_cast<void>(waitFor(last_));  // when it fails the device is gone, and nothing is under way
    }
}

HRESULT QueueCommands::waitFor(UINT64 value) const {
    // Without an event, SetEventOnCompletion itself waits.
    return fence_->GetCompletedValue() >= value ? S_OK : fence_->SetEventOnCompletion(value, nullptr);
}

}  // namespace dtvr::xr
