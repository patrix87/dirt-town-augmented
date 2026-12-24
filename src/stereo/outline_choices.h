// outline_choices.h - the player's choices for the game's outlines as the mod's outline shader reads them: a width in
// whole pixels and a strength for each type, the black ink's width on everything else in the game's own constant, the
// rest in two numbers. Pure code, no graphics calls.
#pragma once
#include <cstddef>
#include "common/settings.h"

namespace dtvr::stereo {

// Where the mod writes the choices in the game's view block: the fourth floats of its "toolRing" and "gateRing"
// constants, at bytes 1884 and 1900, which no shader of the game reads (dxc -dumpbin of the 63 shaders of build
// 27535554 that have the block; outline_fs reads the first three of each, the colours of two highlights). Only the
// mod's outline shader looks there, so the mod writes them only when the game got that shader.
constexpr std::size_t kOutlineChoicesAt = 471;
constexpr std::size_t kOutlineStrengthsAt = 475;

// A type of outline in the eye's picture.
struct OutlineWidth {
    double pixels = 0.0;    // whole pixels, at least one, the steps of its ring and of its edges; 0: none of this type
    double strength = 0.0;  // how much of its line is drawn, over 0 to 1: the width asked for, over those pixels
};

// A type of outline, from the game's width for a picture of the same height, in pixels, the eye's picture's scale
// and the player's share, 1 for all of it: the width asked for, on the nearest whole pixels, at least one, and drawn
// as much fainter as it is thinner than those. None at a share of 0.
OutlineWidth outlineWidth(double gameWidth, double pictureScale, double share);

// Each type.
struct OutlineWidths {
    OutlineWidth ink;       // the black ink on everything else; the game's own constant, which its ground shaders draw
                            // their dark rings with
    OutlineWidth sticks;    // the black ink around grade sticks
    OutlineWidth machines;  // on machines
    OutlineWidth nature;    // on the ground and nature
    OutlineWidth white;     // the edge of what the player is about to use
    OutlineWidth colour;    // the game's two coloured highlights
};

// From the game's width, for a picture of the same height, and the player's share for each type.
OutlineWidths outlineWidths(double gameWidth, double pictureScale, const ModeSettings &settings);

// The number the mod's outline shader takes its choices from (outline.hlsl, kChoicesMark and below): a mark that
// says the number is the mod's, 4 bits each for the widths of the white edge, the coloured highlights and the black
// ink around grade sticks, on machines and on the ground and nature, and the bit of machines tagged
// (src/stereo/outline_tags.h): without it the shader does not look for their scaled normals. Whole, under 2^24, so a
// float holds it exactly.
float outlineChoices(const OutlineWidths &widths, bool machinesTagged);

// The number of the strengths, at kOutlineStrengthsAt: 4 bits for each type, the black ink on everything else, the
// white edge, the coloured highlights, the black ink around grade sticks, on machines and on the ground and nature,
// each 16 less sixteenths of its line: 0 is all of it, 15 a sixteenth. Whole, under 2^24.
float outlineStrengths(const OutlineWidths &widths);

}  // namespace dtvr::stereo
