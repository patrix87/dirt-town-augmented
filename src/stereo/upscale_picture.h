// upscale_picture.h - what a smoothing over frames by a vendor's library (NVIDIA's DLSS, AMD's FSR) makes one eye's
// smoothed picture of. The picture, the depth and the motion are of the size drawn.
#pragma once
#include <d3d12.h>
#include "stereo/enlarging.h"
#include "stereo/eye_motion.h"

namespace dtvr::stereo {

struct UpscalePicture {
    ID3D12Resource *picture = nullptr;   // 8 bits a colour, sRGB values; NON_PIXEL_SHADER_RESOURCE state
    ID3D12Resource *depth = nullptr;     // the game's, reversed: 1 is nearest; the same state
    ID3D12Resource *motion = nullptr;    // MotionPass's image, in pixels of the size drawn; the same state
    ID3D12Resource *smoothed = nullptr;  // written, of the size shown; in the UNORDERED_ACCESS state, and made for it
    UpscaleMode mode = UpscaleMode::native;
    PictureSize drawn;
    PictureSize shown;   // the same as drawn with UpscaleMode::native
    PixelShift shift;    // of this frame's picture, in pixels of the size drawn
    bool fresh = false;  // the pictures before are of no use: after a jump of the camera, or a frame left out
};

}  // namespace dtvr::stereo
