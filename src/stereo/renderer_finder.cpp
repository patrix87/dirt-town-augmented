// renderer_finder.cpp - the search for the game's scene renderer on the call stack of its view upload.
#include "stereo/renderer_finder.h"
#include <algorithm>
#include <span>
#include <windows.h>
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

constexpr std::uint32_t kInspectedFrames = 60;
constexpr std::uint32_t kMostAttempts = 5;
constexpr std::uint32_t kMostCallsPerFrame = 4;  // once, or twice with a preview; what runs per object is called more
constexpr std::uint32_t kLeastWithCamera = 95;   // percent of the calls

// The start of the game function this address is in; nullptr when it is not in the game's executable.
void *gameFunctionAt(const void *address) {
    DWORD64 imageBase = 0;
    const RUNTIME_FUNCTION *entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &imageBase, nullptr);
    // NOLINTNEXTLINE(performance-no-int-to-ptr): Windows gives the module's address as a number
    auto *image = reinterpret_cast<std::byte *>(imageBase);
    if (entry == nullptr || image != reinterpret_cast<std::byte *>(GetModuleHandleW(nullptr))) {
        return nullptr;
    }
    return image + entry->BeginAddress;
}

std::ptrdiff_t gameOffset(const void *function) {
    return static_cast<const std::byte *>(function) - reinterpret_cast<const std::byte *>(GetModuleHandleW(nullptr));
}

}  // namespace

void RendererFinder::viewUploaded() {
    uploadSeen_ = true;
    if (step_ != Step::waiting || candidateCount_ != 0) {
        return;
    }
    constexpr DWORD kMostCallers = 32;
    std::array<void *, kMostCallers> callers{};
    const USHORT count = CaptureStackBackTrace(0, kMostCallers, callers.data(), nullptr);
    for (const void *caller : std::span<const void *const>(callers).first(count)) {
        void *function = gameFunctionAt(caller);
        const auto known = std::span(candidates_).first(candidateCount_);
        if (function != nullptr && candidateCount_ < candidates_.size() &&
            std::ranges::find(known, function) == known.end()) {
            candidates_.at(candidateCount_) = function;
            candidateCount_++;
        }
    }
}

void *RendererFinder::frameEnded() {
    const bool uploaded = uploadSeen_;
    uploadSeen_ = false;
    if (!uploaded || step_ == Step::done) {
        return nullptr;
    }
    if (step_ == Step::waiting) {
        frames_ = 0;
        step_ = startInspecting(std::span(candidates_).first(candidateCount_)) ? Step::inspecting : Step::done;
        return nullptr;
    }
    frames_++;
    if (frames_ < kInspectedFrames) {
        return nullptr;
    }
    void *renderer = choose();
    stopInspecting();
    attempts_++;
    if (renderer == nullptr && attempts_ < kMostAttempts) {
        candidateCount_ = 0;  // look again: this may have been a view of something else
        step_ = Step::waiting;
        return nullptr;
    }
    step_ = Step::done;
    if (renderer == nullptr) {
        log::write("stereo: the game's renderer was not found; no picture in the headset");
    }
    return renderer;
}

void *RendererFinder::choose() {
    constexpr std::uint32_t kPercent = 100;
    for (std::size_t i = 0; i < candidateCount_; i++) {
        const CallCount seen = inspected(i);
        log::info("stereo: game+0x{:x}: {} calls in {} frames, {} with the camera", gameOffset(candidates_.at(i)),
                  seen.calls, frames_, seen.withCamera);
    }
    // The outermost one: a function the renderer calls can have the camera's address in that register by accident, left
    // there from the renderer's own call.
    for (std::size_t i = candidateCount_; i > 0; i--) {
        const CallCount seen = inspected(i - 1);
        if (seen.calls != 0 && seen.calls <= frames_ * kMostCallsPerFrame &&
            seen.withCamera * kPercent >= seen.calls * kLeastWithCamera) {
            void *renderer = candidates_.at(i - 1);
            log::info("stereo: game+0x{:x} is the game's renderer", gameOffset(renderer));
            return renderer;
        }
    }
    return nullptr;
}

}  // namespace dtvr::stereo
