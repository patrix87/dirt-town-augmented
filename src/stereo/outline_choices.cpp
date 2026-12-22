// outline_choices.cpp - the widths of the game's outlines in the eye's picture, and the player's choices as one number.
#include "stereo/outline_choices.h"
#include <algorithm>
#include <cmath>

namespace dtvr::stereo {
namespace {

// As outline.hlsl reads them: five bits for each of three numbers, then the bits of the choices.
constexpr double kChoicesMark = 4194304.0;  // 2^22: more than any constant of the game's there, and than the rest
constexpr double kMostValue = 31.0;         // five bits: pixels, at most 15, or millimetres, at most 30
constexpr double kColourTimes = 32.0;       // the coloured highlights' width, after the white edge's
constexpr double kInkMmTimes = 1024.0;      // the ink's millimetres, after the two widths
constexpr double kChoiceBitsTimes = 32768.0;
constexpr unsigned kInkOnEdge = 1;
constexpr unsigned kWhiteOnEdge = 2;
constexpr unsigned kColourOnEdge = 4;
constexpr unsigned kInkReal = 8;
constexpr unsigned kWhiteReal = 16;
constexpr unsigned kColourReal = 32;

unsigned bitsOf(const OutlineType &outline, unsigned onEdge, unsigned real) {
    return (outline.place == OutlinePlace::onEdge ? onEdge : 0U) | (outline.realSize ? real : 0U);
}

// What the shader gets for a type: its width in pixels, or its millimetres when it is of real size.
double valueOf(const OutlineType &outline, double pixels) {
    return std::clamp(outline.realSize ? static_cast<double>(outline.millimetres) : pixels, 0.0, kMostValue);
}

// The player's share of the game's width: all of it for a type of real size, whose pixels only the game's ground
// shaders read, for the ink, or none at 0 millimetres.
double shareOf(const OutlineType &outline) {
    constexpr double kPercent = 100.0;
    if (outline.realSize) {
        return outline.millimetres > 0 ? 1.0 : 0.0;
    }
    return outline.percent / kPercent;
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
    return {.ink = outlineWidth(gameWidth, pictureScale, shareOf(settings.outlineInk)),
            .white = outlineWidth(gameWidth, pictureScale, shareOf(settings.outlineWhite)),
            .colour = outlineWidth(gameWidth, pictureScale, shareOf(settings.outlineColour))};
}

float outlineChoices(const OutlineWidths &widths, const Settings &settings) {
    constexpr double kMostWidth = 15.0;  // pixels, as before real sizes: the game's ring reaches twice as far
    const unsigned bits = bitsOf(settings.outlineInk, kInkOnEdge, kInkReal) |
                          bitsOf(settings.outlineWhite, kWhiteOnEdge, kWhiteReal) |
                          bitsOf(settings.outlineColour, kColourOnEdge, kColourReal);
    const double inkMm = settings.outlineInk.realSize ? valueOf(settings.outlineInk, 0.0) : 0.0;
    return static_cast<float>(kChoicesMark + valueOf(settings.outlineWhite, std::min(widths.white, kMostWidth)) +
                              kColourTimes * valueOf(settings.outlineColour, std::min(widths.colour, kMostWidth)) +
                              kInkMmTimes * inkMm + kChoiceBitsTimes * bits);
}

}  // namespace dtvr::stereo
