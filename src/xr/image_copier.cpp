// image_copier.cpp - one command list, three allocators and a fence.
#include "xr/image_copier.h"

namespace dtvr::xr {
namespace {

D3D12_RESOURCE_BARRIER transition(ID3D12Resource *image, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {.pResource = image,
                          .Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
                          .StateBefore = before,
                          .StateAfter = after};
    return barrier;
}

}  // namespace

HRESULT ImageCopier::start(ID3D12Device *device, ID3D12CommandQueue *queue) {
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

HRESULT ImageCopier::copy(std::span<const ImageCopy> copies) {
    ID3D12CommandAllocator *allocator = allocators_.at(next_).Get();
    if (copies.size() > kMostImages) {
        return E_INVALIDARG;
    }
    HRESULT result = waitFor(done_.at(next_));
    if (SUCCEEDED(result)) {
        result = allocator->Reset();
    }
    if (SUCCEEDED(result)) {
        result = list_->Reset(allocator, nullptr);
    }
    if (FAILED(result)) {
        return result;
    }
    sources_.at(next_) = {};
    for (std::size_t i = 0; i < copies.size(); i++) {
        const ImageCopy &copy = copies[i];
        sources_.at(next_).at(i) = copy.from;
        const std::array before = {
            transition(copy.from, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE),
            transition(copy.into, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST)};
        const std::array after = {
            transition(copy.from, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE),
            transition(copy.into, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET)};
        list_->ResourceBarrier(static_cast<UINT>(before.size()), before.data());
        list_->CopyResource(copy.into, copy.from);
        list_->ResourceBarrier(static_cast<UINT>(after.size()), after.data());
    }
    result = list_->Close();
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

void ImageCopier::wait() const {
    if (fence_) {
        static_cast<void>(waitFor(last_));  // when it fails the device is gone, and nothing is under way
    }
}

HRESULT ImageCopier::waitFor(UINT64 value) const {
    // Without an event, SetEventOnCompletion itself waits.
    return fence_->GetCompletedValue() >= value ? S_OK : fence_->SetEventOnCompletion(value, nullptr);
}

}  // namespace dtvr::xr
