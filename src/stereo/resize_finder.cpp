// resize_finder.cpp - the search for the game's resize function among what is called just before the renderer.
#include "stereo/resize_finder.h"
#include <algorithm>
#include <cmath>
#include "mod/log.h"
#include "stereo/call_inspector.h"
#include "stereo/game_code.h"

namespace dtvr::stereo {
namespace {

constexpr std::uint32_t kInspectedFrames = 30;
// It is the first in both of the game's builds of 2026-12, before 5 of the 11 places. To watch a function and to stop
// holds the game for some 30 ms each time, as all of its threads are stopped for it.
constexpr std::size_t kMostWatched = 3;

// resize(renderer, width, height, scale): the sizes are 32 bits, so the rest of their registers means nothing.
bool isResize(const Arguments &arguments, std::uint64_t renderer, double aspect) {
    constexpr std::uint32_t kLargest = 16384;  // pixels, of a Direct3D 12 image
    constexpr double kTolerance = 0.02;        // the game rounds the size it draws at
    const auto width = static_cast<std::uint32_t>(arguments[1]);
    const auto height = static_cast<std::uint32_t>(arguments[2]);
    return arguments[0] == renderer && width > 0 && height > 0 && width <= kLargest && height <= kLargest &&
           std::fabs(static_cast<double>(width) / height / aspect - 1.0) < kTolerance;
}

}  // namespace

void ResizeFinder::rendererFound(const void *function) {
    candidates_ = callsBefore(function);
    candidates_.resize(std::min(candidates_.size(), kMostWatched));
}

void ResizeFinder::rendererCalled(const void *renderer, double aspect) {
    if (done_) {
        return;
    }
    called_ = true;
    if (frames_ == 0) {
        renderer_ = reinterpret_cast<std::uint64_t>(renderer);
        aspect_ = aspect;
    }
}

void *ResizeFinder::frameEnded() {
    if (done_ || !called_) {
        return nullptr;
    }
    called_ = false;
    if (frames_ == 0) {
        done_ = !startInspecting(candidates_, [renderer = renderer_, aspect = aspect_](const Arguments &arguments) {
            return isResize(arguments, renderer, aspect);
        });
    }
    frames_++;
    if (frames_ <= kInspectedFrames && !done_) {
        return nullptr;
    }
    const auto found = matchingFunctions(candidates_, frames_);
    stopInspecting();
    done_ = true;
    if (found.empty()) {
        log::write("stereo: the game's resize function was not found; the eyes have the window's resolution");
        return nullptr;
    }
    void *resize = candidates_.at(found.front());
    log::info("stereo: game+0x{:x} sets the size of the scene", gameOffset(resize));
    return resize;
}

}  // namespace dtvr::stereo
