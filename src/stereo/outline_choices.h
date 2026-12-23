// outline_choices.h - the player's choices for the game's outlines as the mod's outline shader reads them: a width in
// whole pixels for each type, and one number for all but the black ink's on everything else, which is the game's own
// constant. Pure code, no graphics calls.
#pragma once
#include <cstddef>
#include "common/settings.h"

namespace dtvr::stereo {

// Where the mod writes the choices in the game's view block: the fourth float of its "toolRing" constant, at byte
// 1884, which no shader of the game reads (dxc -dumpbin of the 63 shaders of build 27535554 that have the block;
// outline_fs reads the first three, the colour of one highlight). Only the mod's outline shader looks there, so the
// mod writes it only when the game got that shader.
constexpr std::size_t kOutlineChoicesAt = 471;

// The width of a type of outline in the eye's picture, from the game's for a picture of the same height, both in
// pixels: whole pixels, at least one, and none at a share of 0. share: the player's, 1 for all of it.
double outlineWidth(double gameWidth, double pictureScale, double share);

// The width of each type, in whole pixels.
struct OutlineWidths {
    double ink = 0.0;  // the black ink on everything else; the game's own constant, which its ground shaders draw their
                       // dark rings with
    double sticks = 0.0;    // the black ink around grade sticks
    double machines = 0.0;  // on machines
    double nature = 0.0;    // on the ground and nature
    double white = 0.0;     // the edge of what the player is about to use
    double colour = 0.0;    // the game's two coloured highlights
};

// From the game's width, for a picture of the same height, and the player's share for each type.
OutlineWidths outlineWidths(double gameWidth, double pictureScale, const Settings &settings);

// The number the mod's outline shader takes its choices from (outline.hlsl, kChoicesMark and below): a mark that
// says the number is the mod's, 4 bits each for the widths of the white edge, the coloured highlights and the black
// ink around grade sticks, on machines and on the ground and nature, and a bit for things tagged
// (src/stereo/outline_tags.h). Whole, under 2^24, so a float holds it exactly.
float outlineChoices(const OutlineWidths &widths, const Settings &settings);

}  // namespace dtvr::stereo
