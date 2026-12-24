// outline_choices.cpp - the widths of the game's outlines in the eye's picture, and the player's choices as numbers.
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
constexpr double kSixteenths = 16.0;        // a strength has 4 bits: 16 less that many sixteenths of the line

}  // namespace

OutlineWidth outlineWidth(double gameWidth, double pictureScale, double share) {
    // The game looks for a marked thing (a grade stick, a picket) on a ring around each pixel, at 8 places, and draws
    // the outline where it finds it: 4 straight across at twice the width, 4 at the diagonals, at the width with the
    // mod's ring (outline.hlsl). On whole pixels every place lands on a pixel; between pixels, where the texture it
    // reads is filtered, a thin stick is missed, and gets lines beside it instead of an outline. At 1 pixel the pixels
    // next to any stick find it; at 2 or more, sticks thinner than that are missed by the pixels next to them again.
    // The game's own width is 1.3 pixels for every 1000 of the picture's height (2.91 for 2240), for its narrow view:
    // smaller by as much as things are smaller in the eye's wider one (0.35 on a Valve Index), then the player's share.
    // So the ring stays on whole pixels, the nearest, and a line thinner than that is drawn that much fainter: a line
    // a pixel wide a quarter as strong for a quarter of a pixel, and 3 pixels 0.94 as strong for 2.81. In a headset,
    // where all of it is about a pixel (0.98 at 2160 pixels high on an Index), the player's share is the line's
    // strength, and each percent shows (product owner, 2026-12-23: rounded to whole pixels, 1 % and 100 % were the
    // same line). Rounded down, a line cannot be stronger than all of it: from 1 to 1.5 pixels it is one pixel.
    // Rounding up instead would put a ring of 2 pixels where 1.02 is asked, and lose thin sticks again.
    const double wanted = gameWidth * pictureScale * share;
    if (share <= 0.0 || !(wanted > 0.0)) {
        return {};  // none of this type
    }
    constexpr double kLeast = 1.0;  // pixels; a line cannot be thinner
    const double pixels = std::clamp(std::round(wanted), kLeast, kMostWidth);
    return {.pixels = pixels, .strength = std::min(wanted / pixels, 1.0)};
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
    for (const OutlineWidth &width : {widths.white, widths.colour, widths.sticks, widths.machines, widths.nature}) {
        number += place * std::clamp(width.pixels, 0.0, kMostWidth);
        place *= kNextWidth;
    }
    const bool tagged = tags(OutlineTag::machine, settings) || tags(OutlineTag::nature, settings);
    return static_cast<float>(kChoicesMark + number + (tagged ? kTagged : 0.0));
}

float outlineStrengths(const OutlineWidths &widths) {
    double number = 0.0;
    double place = 1.0;
    for (const OutlineWidth &width :
         {widths.ink, widths.white, widths.colour, widths.sticks, widths.machines, widths.nature}) {
        // A type of no width draws nothing, whatever its strength: all of it, 0.
        const double sixteenths = width.pixels > 0.0 ? std::round(width.strength * kSixteenths) : kSixteenths;
        number += place * std::clamp(kSixteenths - sixteenths, 0.0, kSixteenths - 1.0);
        place *= kSixteenths;
    }
    return static_cast<float>(number);
}

}  // namespace dtvr::stereo
