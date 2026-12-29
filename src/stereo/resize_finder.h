// resize_finder.h - finding the game's function that sets the size its scene is drawn at.
// The game calls its renderer from many places, one for each of its screens, and at most of them it calls this function
// just before, with the same renderer and the size of the window. So what is called just before the renderer, anywhere
// in the game's program, is watched for a moment, and the one given the renderer and a size is it. The places are read
// from the program, as the screen the player is on may be one that sets the size elsewhere: a map does.
#pragma once
#include <cstdint>
#include <vector>

namespace dtvr::stereo {

class ResizeFinder {
  public:
    // The game's renderer function has been found, before its first call is told.
    void rendererFound(const void *function);

    // The game has called it, with this renderer, for this image shape (width over height).
    void rendererCalled(const void *renderer, double aspect);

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
