// menu_shaders.h - the compiled shaders that draw the mod's settings menu: Direct3D 12's DXIL code.
#pragma once
#include <cstdint>
#include <span>

namespace dtvr::menu {

// Dear ImGui's vertices (place, place in the texture, colour) to the viewport, by the constants of a transform in
// slot 0. Entry point "vertexMain".
std::span<const std::uint8_t> menuVertexShader();

// The colour times one texture. Entry point "pixelMain".
std::span<const std::uint8_t> menuPixelShader();

}  // namespace dtvr::menu
