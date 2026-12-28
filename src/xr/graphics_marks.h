// graphics_marks.h - marks of time in the graphics card's work on a frame, for the debug setting: timestamp queries
// in the commands of the game and of the mod on the game's queue, read back some frames later as each part's time
// (src/common/graphics_parts.h); in one frame in ten also without that setting, for the recommendations. Without
// start() nothing is made and every call does nothing.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "common/graphics_parts.h"
#include "common/work_history.h"
#include "xr/openxr_d3d12.h"
#include <wrl/client.h>

namespace dtvr::xr {

class GraphicsMarks {
  public:
    // Without it there are no times, and nothing else changes.
    HRESULT start(ID3D12Device *device, ID3D12CommandQueue *queue);

    // Whether start() succeeded.
    bool started() const {
        return queue_ != nullptr;
    }

    // No frame gets marks while paused, as without start(); the times of those that have them still come. For the
    // performance view, which measures only while it is shown.
    void pause(bool paused);

    // Marks in one frame in ten only (FrameSampler), or in every one.
    void sample(bool sampled) {
        sampled_ = sampled;
    }

    bool sampled() const {
        return sampled_;
    }

    // A frame begins: its marks get a place of their own, when one is free. The place of the oldest frame is free once
    // its times are taken.
    void beginFrame();

    // A mark in commands that are being recorded, of the game or of the mod: the graphics card notes the time when it
    // gets there. One query written into the list; nothing without a list or outside a frame.
    void mark(ID3D12GraphicsCommandList *list, GraphicsMark which);

    // Whether a frame gets marks now.
    bool isOpen() const {
        return open_;
    }

    // Commands of the game are about to go on the queue: before the frame's first ones its first mark, and before the
    // ones after workEnds() the end of the idle gap. In a list of its own each; else nothing.
    void workBegins();

    // At the end of commands of the game that go on the queue before the frame's drawing: the graphics card may have
    // nothing to do from there until the game's next ones, which is no work (GraphicsTimes::idle). One query.
    void workEnds(ID3D12GraphicsCommandList *list);

    // A mark after everything that is on the queue now, in a list of its own. Once in a frame for each mark: a
    // second call for the same one does nothing.
    void markNow(GraphicsMark which);

    // The frame's last mark, after everything on the queue; its marks are then read back.
    void endFrame();

    // The times of a frame the graphics card has finished since the last call.
    std::optional<GraphicsTimes> take();

    // Until the graphics card has passed every mark.
    void wait();

  private:
    static constexpr std::size_t kAhead = 6;  // frames that may be on their way to the graphics card at once

    struct Frame {
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;  // of the lists of its own
        UINT64 done = 0;           // the fence's value once the graphics card has passed every mark
        std::uint64_t set = 0;     // a bit for each mark its commands have
        std::int64_t beganAt = 0;  // the processor's clock when its first mark went to the queue
        bool waiting = false;      // for its times to be read
    };

    bool isSet(GraphicsMark which) const;
    bool record(GraphicsMark which, bool last);
    void recordNow(GraphicsMark which);
    bool fillOnce();
    void matchClocks();
    double queuedMs(std::uint64_t began, std::int64_t beganAt) const;

    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    Microsoft::WRL::ComPtr<ID3D12QueryHeap> marks_;
    Microsoft::WRL::ComPtr<ID3D12Resource> times_;  // for the processor to read
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list_;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    std::array<Frame, kAhead> frames_;
    UINT64 ticksPerSecond_ = 0;  // of the graphics card's clock
    UINT64 last_ = 0;
    std::size_t next_ = 0;    // the frame to mark
    std::size_t oldest_ = 0;  // the next one to read
    std::size_t gaps_ = 0;    // the idle gaps begun in the frame, at most kIdleGaps
    bool gapOpen_ = false;    // the last of them has no end yet
    bool open_ = false;       // a frame's marks are being set
    bool failed_ = false;     // a list could not be recorded: no more times
    bool paused_ = false;
    bool sampled_ = false;
    FrameSampler sampler_;

    // The same moment on the graphics card's clock and on the processor's, to tell how long a frame's first commands
    // waited on the queue: matched again every so many frames, as the two drift apart.
    UINT64 matchedGraphics_ = 0;
    UINT64 matchedProcessor_ = 0;
    std::int64_t processorTicksPerSecond_ = 0;
    std::size_t framesSinceMatch_ = 0;
};

}  // namespace dtvr::xr
