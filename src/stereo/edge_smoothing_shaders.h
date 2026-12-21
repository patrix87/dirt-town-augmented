// edge_smoothing_shaders.h - the compiled shaders that smooth the edges of an eye's picture: Direct3D 12's DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::stereo {

// One triangle over the whole picture, with no vertex buffer. Entry point "vertexMain".
std::span<const std::uint8_t> smoothingVertexShader();

// SMAA's three passes, each a pixel shader: the edges of a picture (entry point "edgesMain", one texture), how much
// of each edge pixel the edge covers ("weightsMain", three textures), and the picture with its edges mixed
// ("blendMain", two textures).
std::span<const std::uint8_t> smoothingEdgesShader();
std::span<const std::uint8_t> smoothingWeightsShader();
std::span<const std::uint8_t> smoothingBlendShader();

// In the place of the third pass: the picture dimmed, with what the first two passes found in colours over it
// ("edgesViewMain", three textures: the picture, the edges and the weights).
std::span<const std::uint8_t> smoothingEdgesViewShader();

}  // namespace dtvr::stereo
