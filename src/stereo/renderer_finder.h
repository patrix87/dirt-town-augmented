// renderer_finder.h - finding the game's scene renderer while the game runs.
// No addresses and no fingerprints of the game's code, which change with every game update: the renderer is the
// function that, on the way to uploading the view to the graphics card, is given the camera. The functions on that way
// are watched for a second, and the outermost one that gets a camera as its fourth argument once or twice a frame is
// it.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include "stereo/call_inspector.h"

namespace dtvr::stereo {

class RendererFinder {
  public:
    // From inside the game's upload of its view block.
    void viewUploaded();

    // Between two frames. The renderer's address, once, when it has been found; nullptr otherwise.
    void *frameEnded();

  private:
    enum class Step : std::uint8_t {
        waiting,     // for a view upload, to see who is calling
        inspecting,  // the candidates
        done         // found or given up
    };

    void *choose();

    Step step_ = Step::waiting;
    std::array<void *, kMostInspected> candidates_{};  // the functions calling the upload, nearest first
    std::size_t candidateCount_ = 0;
    std::uint32_t frames_ = 0;  // inspected, with a view upload
    bool uploadSeen_ = false;   // in this frame
    std::uint32_t attempts_ = 0;
};

}  // namespace dtvr::stereo
