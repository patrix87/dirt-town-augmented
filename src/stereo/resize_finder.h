// resize_finder.h - finding the game's function that sets the size its scene is drawn at.
// The function that calls the renderer calls it just before, every frame, with the same renderer and the size of the
// window. So the functions called there are watched for a moment, and the one given the renderer and a size is it.
#pragma once
#include <cstdint>
#include <vector>

namespace dtvr::stereo {

class ResizeFinder {
  public:
    // The game has called its renderer, from this address, for this image shape (width over height).
    void rendererCalled(const void *from, const void *renderer, double aspect);

    // Between two frames. The function's address, once, when it has been found; nullptr otherwise.
    void *frameEnded();

  private:
    std::vector<void *> candidates_;
    std::uint64_t renderer_ = 0;
    double aspect_ = 1.0;
    std::uint32_t frames_ = 0;
    bool called_ = false;  // in this frame
    bool done_ = false;    // found or given up
};

}  // namespace dtvr::stereo
