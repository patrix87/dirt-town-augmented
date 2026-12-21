// motion_pass_shaders.h - the compiled shader that works out each pixel's motion: Direct3D 12's DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::stereo {

// A compute shader: reads a depth image, writes an image of two floats for each pixel, with the constants of
// MotionConstants (motion_pass.h). Entry point "motionMain", in groups of 8 x 8 pixels.
std::span<const std::uint8_t> motionShader();

}  // namespace dtvr::stereo
