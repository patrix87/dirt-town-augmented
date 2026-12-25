// outline_shaders.h - the compiled code of the mod's copy of the game's outline shader.
// The game's outline_fs draws the edge of a marked thing (a grade stick, what the player is about to use) on the
// pixels around it, which it finds on a ring of 8 places, 4 of them between pixels at the diagonals: a stick a pixel
// or two wide is missed there, and distant sticks get lines beside them, in the flat game too. The mod's copy
// (outline.hlsl) has the diagonals on pixels, and draws each type of outline as the player chooses: as wide, around
// things as in the game or on their own edge, thinner far away or not. It reads those choices in the game's view
// block, where the mod writes them (outline_choices.h). Pure: no graphics calls.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace dtvr::stereo {

// The entry point of the game's outline shader, as the game names it when it makes it, and of the mod's.
inline constexpr const char *kOutlineShaderEntry = "outline_fs";

// Whether `code` is the game's shaders/outline_fs.dxil that the mod's copy was written from and checked against
// (build 27535554), by its size and the checksum it starts with. Another build's shader may read other constants, so
// the game then keeps its own.
bool isGameOutlineShader(std::span<const std::uint8_t> code);

// A pixel shader for Direct3D 12 with the game's inputs, constants, textures and samplers, entry point
// kOutlineShaderEntry.
std::span<const std::uint8_t> outlineShader();

}  // namespace dtvr::stereo
