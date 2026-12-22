// outline_choices.cpp - the widths of the game's outlines in the eye's picture, and the player's choices as one number.
#include "stereo/outline_choices.h"
#include <algorithm>
#include <cmath>

namespace dtvr::stereo {
namespace {

// As outline.hlsl reads them.
constexpr double kChoicesMark = 65536.0;    // more than any constant of the game's there
constexpr double kMostWidth = 15.0;         // pixels: a width has 4 bits
constexpr double kColourWidthTimes = 16.0;  // the coloured highlights' width, after the white edge's
constexpr double kChoiceBitsTimes = 256.0;  // the bits, after the two widths
constexpr unsigned kInkOnEdge = 1;
constexpr unsigned kWhiteOnEdge = 2;
constexpr unsigned kColourOnEdge = 4;
constexpr unsigned kInkThins = 8;
constexpr unsigned kWhiteThins = 16;
constexpr unsigned kColourThins = 32;

unsigned bitsOf(const OutlineType &outline, unsigned onEdge, unsigned thins) {
    return (outline.place == OutlinePlace::onEdge ? onEdge : 0U) | (outline.thinsFar ? thins : 0U);
}

}  // namespace

double outlineWidth(double gameWidth, double pictureScale, double share) {
    // The game looks for a marked thing (a grade stick, a picket) on a ring around each pixel, at 8 places, and draws
    // the outline where it finds it: 4 straight across at twice the width, 4 at the diagonals, at the width with the
    // mod's ring (outline.hlsl). On whole pixels every place lands on a pixel; between pixels, where the texture it
    // reads is filtered, a thin stick is missed, and gets lines beside it instead of an outline. At 1 pixel the pixels
    // next to any stick find it; at 2 or more, sticks thinner than that are missed by the pixels next to them again.
    // The game's own width is 1.3 pixels for every 1000 of the picture's height (2.91 for 2240), for its narrow view:
    // smaller by as much as things are smaller in the eye's wider one (0.35 on a Valve Index), then the player's share.
    if (share <= 0.0) {
        return 0.0;  // none of this type
    }
    constexpr double kLeast = 1.0;  // pixels; a line cannot be thinner
    return std::max(std::round(gameWidth * pictureScale * share), kLeast);
}

OutlineWidths outlineWidths(double gameWidth, double pictureScale, const Settings &settings) {
    constexpr double kPercent = 100.0;
    return {.ink = outlineWidth(gameWidth, pictureScale, settings.outlineInk.percent / kPercent),
            .white = outlineWidth(gameWidth, pictureScale, settings.outlineWhite.percent / kPercent),
            .colour = outlineWidth(gameWidth, pictureScale, settings.outlineColour.percent / kPercent)};
}

float outlineChoices(const OutlineWidths &widths, const Settings &settings) {
    const unsigned bits = bitsOf(settings.outlineInk, kInkOnEdge, kInkThins) |
                          bitsOf(settings.outlineWhite, kWhiteOnEdge, kWhiteThins) |
                          bitsOf(settings.outlineColour, kColourOnEdge, kColourThins);
    return static_cast<float>(kChoicesMark + std::clamp(widths.white, 0.0, kMostWidth) +
                              kColourWidthTimes * std::clamp(widths.colour, 0.0, kMostWidth) + kChoiceBitsTimes * bits);
}

}  // namespace dtvr::stereo
