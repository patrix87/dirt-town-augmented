// window_message_shaders.h - the compiled shaders that put a key's message on the flat game's window: Direct3D 12's
// DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::ui {

// One triangle over the viewport, with the place in the picture for each pixel, and no vertex buffer. Entry point
// "vertexMain".
std::span<const std::uint8_t> messageVertexShader();

// The picture, premultiplied, at that place: one texture. Entry point "pixelMain".
std::span<const std::uint8_t> messagePixelShader();

}  // namespace dtvr::ui
