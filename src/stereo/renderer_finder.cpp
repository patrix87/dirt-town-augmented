// renderer_finder.cpp - the search for the game's scene renderer on the call stack of its view upload.
#include "stereo/renderer_finder.h"
#include <algorithm>
#include <span>
#include <windows.h>
#include "mod/log.h"
#include "stereo/game_camera.h"
#include "stereo/game_code.h"

namespace dtvr::stereo {
namespace {

constexpr std::uint32_t kInspectedFrames = 60;
constexpr std::uint32_t kMostAttempts = 5;

// Whether the fourth argument is the address of a camera. It can be anything, so the memory is read with a function
// that fails instead of crashing.
bool hasCamera(const Arguments &arguments) {
    const std::uint64_t value = arguments[3];
    GameCamera camera;
    SIZE_T copied = 0;
    return value % sizeof(void *) == 0 &&
           // NOLINTNEXTLINE(performance-no-int-to-ptr): an argument register of unknown type
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(value), &camera, kGameCameraBytes,
                             &copied) != 0 &&
           copied == kGameCameraBytes && plausible(camera);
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
        step_ =
            startInspecting(std::span(candidates_).first(candidateCount_), hasCamera) ? Step::inspecting : Step::done;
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
    const std::vector<std::size_t> found = matchingFunctions(std::span(candidates_).first(candidateCount_), frames_);
    if (found.empty()) {
        return nullptr;
    }
    // The outermost one: a function the renderer calls can have the camera's address in that register by accident, left
    // there from the renderer's own call.
    void *renderer = candidates_.at(found.back());
    log::info("stereo: game+0x{:x} is the game's renderer", gameOffset(renderer));
    return renderer;
}

}  // namespace dtvr::stereo
