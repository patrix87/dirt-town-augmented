// graphics_timer.cpp - two marks of time around a frame's work, read back some frames later.
#include "xr/graphics_timer.h"
#include <span>
#include <utility>

namespace dtvr::xr {

HRESULT GraphicsTimer::start(ID3D12Device *device, ID3D12CommandQueue *queue) {
    constexpr UINT kMarks = kAhead * 2;
    const D3D12_QUERY_HEAP_DESC marks{.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = kMarks, .NodeMask = 0};
    const D3D12_HEAP_PROPERTIES readback{.Type = D3D12_HEAP_TYPE_READBACK,
                                         .CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
                                         .MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN,
                                         .CreationNodeMask = 0,
                                         .VisibleNodeMask = 0};
    D3D12_RESOURCE_DESC times{};
    times.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    times.Width = kMarks * sizeof(UINT64);
    times.Height = 1;
    times.DepthOrArraySize = 1;
    times.MipLevels = 1;
    times.SampleDesc.Count = 1;
    times.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    HRESULT result = queue->GetTimestampFrequency(&ticksPerSecond_);
    if (SUCCEEDED(result)) {
        result = device->CreateQueryHeap(&marks, IID_PPV_ARGS(&marks_));
    }
    if (SUCCEEDED(result)) {
        result = device->CreateCommittedResource(&readback, D3D12_HEAP_FLAG_NONE, &times,
                                                 D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&times_));
    }
    if (SUCCEEDED(result)) {
        result = device->CreateFence(last_, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_));
    }
    for (Frame &frame : frames_) {
        for (auto &allocator : frame.allocators) {
            if (SUCCEEDED(result)) {
                result = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator));
            }
        }
    }
    if (SUCCEEDED(result)) {
        result = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames_[0].allocators[0].Get(), nullptr,
                                           IID_PPV_ARGS(&list_));
    }
    if (SUCCEEDED(result)) {
        result = list_->Close();
    }
    if (SUCCEEDED(result)) {
        queue_ = queue;  // last: without it nothing is marked
    }
    return result;
}

void GraphicsTimer::begin() {
    // The oldest time has to be read before its place is used again.
    if (queue_ && !begun_ && !frames_.at(next_).waiting) {
        begun_ = mark(0);
    }
}

void GraphicsTimer::end() {
    if (!std::exchange(begun_, false) || !mark(1)) {
        return;
    }
    last_++;
    if (SUCCEEDED(queue_->Signal(fence_.Get(), last_))) {
        frames_.at(next_).done = last_;
        frames_.at(next_).waiting = true;
        next_ = (next_ + 1) % kAhead;
    }
}

bool GraphicsTimer::mark(std::size_t which) {
    ID3D12CommandAllocator *allocator = frames_.at(next_).allocators.at(which).Get();
    if (FAILED(allocator->Reset()) || FAILED(list_->Reset(allocator, nullptr))) {
        queue_.Reset();  // no more times
        return false;
    }
    const auto first = static_cast<UINT>(next_ * 2);
    list_->EndQuery(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, first + static_cast<UINT>(which));
    if (which == 1) {
        list_->ResolveQueryData(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, first, 2, times_.Get(),
                                first * sizeof(UINT64));
    }
    if (FAILED(list_->Close())) {
        queue_.Reset();
        return false;
    }
    const std::array<ID3D12CommandList *, 1> lists{list_.Get()};
    queue_->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());
    return true;
}

std::optional<double> GraphicsTimer::take() {
    Frame &frame = frames_.at(oldest_);
    if (!frame.waiting || fence_->GetCompletedValue() < frame.done) {
        return std::nullopt;
    }
    const std::size_t first = oldest_ * 2;
    const D3D12_RANGE read{.Begin = first * sizeof(UINT64), .End = (first + 2) * sizeof(UINT64)};
    void *bytes = nullptr;
    std::optional<double> time;
    if (SUCCEEDED(times_->Map(0, &read, &bytes)) && bytes != nullptr) {
        constexpr double kMsPerSecond = 1000.0;
        const std::span ticks(static_cast<const UINT64 *>(bytes), kAhead * 2);
        if (ticks[first + 1] >= ticks[first]) {
            time = static_cast<double>(ticks[first + 1] - ticks[first]) * kMsPerSecond /
                   static_cast<double>(ticksPerSecond_);
        }
        const D3D12_RANGE written{.Begin = 0, .End = 0};
        times_->Unmap(0, &written);
    }
    frame.waiting = false;
    oldest_ = (oldest_ + 1) % kAhead;
    return time;
}

void GraphicsTimer::wait() const {
    if (fence_ && fence_->GetCompletedValue() < last_) {
        // Without an event, SetEventOnCompletion itself waits. When it fails, the device is gone.
        static_cast<void>(fence_->SetEventOnCompletion(last_, nullptr));
    }
}

}  // namespace dtvr::xr
