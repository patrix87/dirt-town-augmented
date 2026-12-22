// outline_ring.h - the game's outline shader with the diagonal steps of its ring on whole pixels.
// outline_fs draws an outline at a pixel that finds a marked thing (a grade stick, a picket) at one of 8 places on a
// ring around it: 4 straight across at twice the outline's width, 4 at the diagonals, 0.707 of that across and up. With
// the width at a whole pixel the diagonals fall between pixels, where the texture it reads is filtered between them,
// and a stick a pixel or two wide is not found there: the pixel beside it then has no outline and the one two pixels
// away has, so distant sticks get lines beside them instead of an outline around them, in the flat game too. With the
// diagonals at half of it, every step lands on a pixel, and the pixels next to a thin stick find it. Pure: no graphics
// calls. Runs where the game makes its shaders, once each.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dtvr::stereo {

// The entry point of the game's outline shader, as the game names it when it makes it.
inline constexpr const char *kOutlineShaderEntry = "outline_fs";

// The game's outline_fs.dxil with its ring changed, or nothing when `code` is not that file exactly (another build of
// the game): then the game's own is used as it is.
std::vector<std::uint8_t> outlineRingOnPixels(std::span<const std::uint8_t> code);

}  // namespace dtvr::stereo
