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
    // The camera, which AMD's FSR works the depth into distance with (NVIDIA's DLSS does without): the near plane, the
    // far one (0: none, the depth goes on to infinity), metres, and the angle the view spans upright, radians.
    double nearPlane = 0.0;
    double farPlane = 0.0;
    double fovUpright = 0.0;
    double frameMs = 0.0;  // since the eye's last picture, milliseconds
};

}  // namespace dtvr::stereo
