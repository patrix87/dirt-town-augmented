// graphics_marks.cpp - one query for each mark of each frame under way, resolved into a buffer the processor reads
// once the graphics card has passed the frame's last mark.
#include "xr/graphics_marks.h"
#include <algorithm>
#include <span>
#include <utility>

namespace dtvr::xr {
namespace {

constexpr UINT kMarksInFrame = static_cast<UINT>(kGraphicsMarks);
constexpr double kMsPerSecond = 1000.0;

UINT queryOf(std::size_t frame, GraphicsMark which) {
    return static_cast<UINT>(frame) * kMarksInFrame + static_cast<UINT>(which);
}

std::uint64_t bitOf(GraphicsMark which) {
    return std::uint64_t{1} << static_cast<unsigned>(which);
}

std::int64_t processorTicks() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

}  // namespace

HRESULT GraphicsMarks::start(ID3D12Device *device, ID3D12CommandQueue *queue) {
    constexpr UINT kMarks = static_cast<UINT>(kAhead) * kMarksInFrame;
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
    LARGE_INTEGER processor{};
    QueryPerformanceFrequency(&processor);
    processorTicksPerSecond_ = processor.QuadPart;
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
        if (SUCCEEDED(result)) {
            result = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&frame.allocator));
        }
    }
    if (SUCCEEDED(result)) {
        result = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames_[0].allocator.Get(), nullptr,
                                           IID_PPV_ARGS(&list_));
    }
    if (SUCCEEDED(result)) {
        queue_ = queue;  // without it nothing is marked
        if (!fillOnce()) {
            queue_.Reset();
            result = E_FAIL;
        }
    }
    return result;
}

// Every query gets a time once, in the list as it was created: a frame reads all of its marks back, also those its
// commands did not have, and a query never written cannot be read.
bool GraphicsMarks::fillOnce() {
    for (UINT query = 0; query < static_cast<UINT>(kAhead) * kMarksInFrame; query++) {
        list_->EndQuery(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, query);
    }
    if (FAILED(list_->Close())) {
        return false;
    }
    const std::array<ID3D12CommandList *, 1> lists{list_.Get()};
    queue_->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());
    wait();  // the first frame takes the allocator the list was made with
    matchClocks();
    return true;
}

void GraphicsMarks::matchClocks() {
    if (FAILED(queue_->GetClockCalibration(&matchedGraphics_, &matchedProcessor_))) {
        matchedGraphics_ = 0;  // no wait on the queue is told
    }
    framesSinceMatch_ = 0;
}

void GraphicsMarks::pause(bool paused) {
    if (paused_ && !paused && queue_) {
        matchClocks();  // the clocks have drifted apart in the pause
    }
    paused_ = paused;
}

void GraphicsMarks::beginFrame() {
    constexpr std::size_t kMatchEvery = 256;  // frames: a few seconds
    // The oldest times have to be read before their place is used again.
    if (!queue_ || failed_ || open_ || paused_ || frames_.at(next_).waiting) {
        return;
    }
    if (sampled_ && !sampler_.next()) {
        return;
    }
    Frame &frame = frames_.at(next_);
    if (FAILED(frame.allocator->Reset())) {
        failed_ = true;  // no more times
        return;
    }
    if (++framesSinceMatch_ >= kMatchEvery) {
        matchClocks();
    }
    frame.set = 0;
    frame.beganAt = 0;
    gaps_ = 0;
    gapOpen_ = false;
    open_ = true;
}

bool GraphicsMarks::isSet(GraphicsMark which) const {
    return (frames_.at(next_).set & bitOf(which)) != 0;
}

void GraphicsMarks::mark(ID3D12GraphicsCommandList *list, GraphicsMark which) {
    if (!open_ || list == nullptr) {
        return;
    }
    list->EndQuery(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, queryOf(next_, which));
    frames_.at(next_).set |= bitOf(which);
}

void GraphicsMarks::markNow(GraphicsMark which) {
    if (!open_ || isSet(which)) {
        return;
    }
    if (which == GraphicsMark::frameBegin) {
        frames_.at(next_).beganAt = processorTicks();
    }
    recordNow(which);
}

void GraphicsMarks::recordNow(GraphicsMark which) {
    if (!record(which, false)) {
        failed_ = true;
        open_ = false;
    }
}

void GraphicsMarks::workBegins() {
    markNow(GraphicsMark::frameBegin);
    if (open_ && gapOpen_) {
        gapOpen_ = false;
        recordNow(idleEndOf(gaps_ - 1));
    }
}

void GraphicsMarks::workEnds(ID3D12GraphicsCommandList *list) {
    if (!open_ || list == nullptr) {
        return;
    }
    gaps_ = std::min(gaps_ + 1, kIdleGaps);  // past the most, the last one anew: the longest is before the drawing
    gapOpen_ = true;
    mark(list, idleBeginOf(gaps_ - 1));
}

void GraphicsMarks::endFrame() {
    if (!open_) {
        return;
    }
    markNow(GraphicsMark::frameBegin);  // a frame without commands of the game
    if (!open_ || !record(GraphicsMark::frameEnd, true)) {
        failed_ = true;
        open_ = false;
        return;
    }
    open_ = false;
    last_++;
    if (SUCCEEDED(queue_->Signal(fence_.Get(), last_))) {
        frames_.at(next_).done = last_;
        frames_.at(next_).waiting = true;
        next_ = (next_ + 1) % kAhead;
    }
}

// One mark in a list of its own, sent to the queue at once. last: the frame's marks are then copied to where the
// processor reads them.
bool GraphicsMarks::record(GraphicsMark which, bool last) {
    Frame &frame = frames_.at(next_);
    if (FAILED(list_->Reset(frame.allocator.Get(), nullptr))) {
        return false;
    }
    list_->EndQuery(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, queryOf(next_, which));
    frame.set |= bitOf(which);
    if (last) {
        const UINT first = queryOf(next_, GraphicsMark::frameBegin);
        list_->ResolveQueryData(marks_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, first, kMarksInFrame, times_.Get(),
                                first * sizeof(UINT64));
    }
    if (FAILED(list_->Close())) {
        return false;
    }
    const std::array<ID3D12CommandList *, 1> lists{list_.Get()};
    queue_->ExecuteCommandLists(static_cast<UINT>(lists.size()), lists.data());
    return true;
}

// How long after the processor sent the frame's first mark the graphics card passed it: both clocks from the moment
// they were last matched.
double GraphicsMarks::queuedMs(std::uint64_t began, std::int64_t beganAt) const {
    if (matchedGraphics_ == 0 || beganAt == 0 || ticksPerSecond_ == 0 || processorTicksPerSecond_ == 0) {
        return 0.0;
    }
    const double graphics =
        static_cast<double>(static_cast<std::int64_t>(began - matchedGraphics_)) / static_cast<double>(ticksPerSecond_);
    const double processor = static_cast<double>(beganAt - static_cast<std::int64_t>(matchedProcessor_)) /
                             static_cast<double>(processorTicksPerSecond_);
    return (graphics - processor) * kMsPerSecond;
}

std::optional<GraphicsTimes> GraphicsMarks::take() {
    Frame &frame = frames_.at(oldest_);
    if (!frame.waiting || fence_->GetCompletedValue() < frame.done) {
        return std::nullopt;
    }
    const std::size_t first = oldest_ * kGraphicsMarks;
    const D3D12_RANGE read{.Begin = first * sizeof(UINT64), .End = (first + kGraphicsMarks) * sizeof(UINT64)};
    void *bytes = nullptr;
    GraphicsTimes times;  // none: a frame whose marks could not be read counts for nothing
    if (SUCCEEDED(times_->Map(0, &read, &bytes)) && bytes != nullptr) {
        const std::span all(static_cast<const UINT64 *>(bytes), kAhead * kGraphicsMarks);
        const std::span<const UINT64, kGraphicsMarks> ticks = all.subspan(first).first<kGraphicsMarks>();
        const double ticksPerMs = static_cast<double>(ticksPerSecond_) / kMsPerSecond;
        if (const std::optional<GraphicsTimes> marked = graphicsTimes(ticks, frame.set, ticksPerMs)) {
            times = *marked;
            times.queued = queuedMs(ticks.front(), frame.beganAt);
        }
        const D3D12_RANGE written{.Begin = 0, .End = 0};
        times_->Unmap(0, &written);
    }
    frame.waiting = false;
    oldest_ = (oldest_ + 1) % kAhead;
    return times;
}

void GraphicsMarks::wait() {
    if (!queue_ || !fence_) {
        return;
    }
    // After the lists of a frame that was begun and not ended, too. Without an event, SetEventOnCompletion itself
    // waits. When it fails, the device is gone.
    last_++;
    if (SUCCEEDED(queue_->Signal(fence_.Get(), last_))) {
        static_cast<void>(fence_->SetEventOnCompletion(last_, nullptr));
    }
}

}  // namespace dtvr::xr
