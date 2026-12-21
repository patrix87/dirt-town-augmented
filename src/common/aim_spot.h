// aim_spot.h - the spot in the world where the tools on foot aim: which tools have one, and how big it is.
// The game draws a round spot where its drill would be set up (docs/game-memory.md, "The drill's spot"); the mod has
// it drawn for the other tools too, where their ray meets the ground or an object, a little smaller.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace dtvr {

// The tool in the player's hand on foot, as the game numbers them: the order of its own list ("none", "sticks",
// "camera", "chain", "drill", "dynamite", "detonator", "anchor", "spray" and "flags"). Checked in its code, build
// 27535554, for two of them: the tool is compared with 4 where the drill is set up and with 8 where the spray can aims.
enum class HandTool : std::uint8_t {
    none = 0,
    sticks = 1,
    camera = 2,
    chain = 3,
    drill = 4,
    dynamite = 5,
    detonator = 6,
    anchor = 7,
    spray = 8,
    flags = 9,
};

// Whether the mod shows a spot for the tool, by the game's number for it: every tool that is used on what the player
// aims at. Not the drill, which has the game's own; not the camera, whose pictures it would be in; not the detonator,
// which fires from anywhere; not a number the mod does not know, of a later game.
constexpr bool aimsWithSpot(std::int32_t tool) {
    constexpr std::array kAimed{HandTool::sticks, HandTool::chain, HandTool::dynamite,
                                HandTool::anchor, HandTool::spray, HandTool::flags};
    return std::ranges::any_of(kAimed, [tool](HandTool aimed) { return tool == static_cast<std::int32_t>(aimed); });
}

// The mod's spot beside the drill's: "a bit smaller", the product owner's headset test of 2026-12-21. The drill's has
// a radius of 0.03 m in build 27535554 (`drill_dot`).
constexpr float kSpotScale = 0.7F;

// The radius the game's renderer reads for the spot, which is one setting of the game's for every spot: made smaller
// for a run of the renderer that draws the mod's spot, and the game's own again for any other.
class SpotSize {
  public:
    // The radius to leave in the game's setting for this run. current: what is there now; smaller: this run draws the
    // mod's spot. A value that is not the one written last is the game's own: it may have read its settings again.
    float forRun(float current, bool smaller) {
        // The very number written before, not one near it.
        const float games = games_ && current == written_ ? *games_ : current;
        if (!smaller) {
            games_.reset();
            return games;
        }
        games_ = games;
        written_ = games * kSpotScale;
        return written_;
    }

  private:
    std::optional<float> games_;  // the game's own radius, while the setting holds the smaller one
    float written_ = 0.0F;
};

}  // namespace dtvr
