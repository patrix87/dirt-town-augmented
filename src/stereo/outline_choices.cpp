// outline_choices.cpp - the widths of the game's outlines in the eye's picture, and the player's choices as one number.
#include "stereo/outline_choices.h"
#include <algorithm>
#include <cmath>
#include "stereo/outline_tags.h"

namespace dtvr::stereo {
namespace {

// As outline.hlsl reads them.
constexpr double kChoicesMark = 8388608.0;  // 2^23: more than any constant of the game's there
constexpr double kMostWidth = 15.0;         // pixels: a width has 4 bits
constexpr double kNextWidth = 16.0;         // each width after the last
constexpr double kTagged = 1048576.0;       // 2^20, after five widths: some things tagged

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
    const auto width = [gameWidth, pictureScale](int percent) {
        return outlineWidth(gameWidth, pictureScale, percent / kPercent);
    };
    return {.ink = width(settings.outlineInk),
            .sticks = width(settings.outlineSticks),
            .machines = width(settings.outlineMachines),
            .nature = width(settings.outlineNature),
            .white = width(settings.outlineWhite),
            .colour = width(settings.outlineColour)};
}

float outlineChoices(const OutlineWidths &widths, const Settings &settings) {
    double number = 0.0;
    double place = 1.0;
    for (const double width : {widths.white, widths.colour, widths.sticks, widths.machines, widths.nature}) {
        number += place * std::clamp(width, 0.0, kMostWidth);
        place *= kNextWidth;
    }
    const bool tagged = tags(OutlineTag::machine, settings) || tags(OutlineTag::nature, settings);
    return static_cast<float>(kChoicesMark + number + (tagged ? kTagged : 0.0));
}

}  // namespace dtvr::stereo
