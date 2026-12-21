// hidden_area_shaders.h - the compiled shaders that draw the lenses' hidden area: Direct3D 12's DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::stereo {

// Takes three floats for each corner, as MaskVertex (hidden_mesh.h), and puts the corner there. Entry point
// "vertexMain".
std::span<const std::uint8_t> hiddenAreaVertexShader();

// Writes no colour. Entry point "pixelMain".
std::span<const std::uint8_t> hiddenAreaPixelShader();

// Writes black. Entry point "blackMain".
std::span<const std::uint8_t> hiddenAreaBlackShader();

}  // namespace dtvr::stereo
