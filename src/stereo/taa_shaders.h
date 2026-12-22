// taa_shaders.h - the compiled shader of the mod's own smoothing over frames: Direct3D 12's DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::stereo {

// A compute shader: reads this frame's picture and depth, the last frame's depth and the last result, and writes the
// smoothed picture, with the constants of TaaConstants (taa.h). Entry point "taaMain", in groups of 8 x 8 pixels.
std::span<const std::uint8_t> taaShader();

}  // namespace dtvr::stereo
