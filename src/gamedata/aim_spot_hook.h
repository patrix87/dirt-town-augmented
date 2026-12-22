// aim_spot_hook.h - a spot in the world where the tools on foot aim, drawn by the game as its drill's spot is.
// The game's renderer asks one function for the drill's spot and draws it, in the scene, for each eye. A hook on that
// function gives it the point the game's own aim meets when the drill's has none: with the player's sight as the aim
// (src/gamedata/aim_hook.h), a tool in the hand that is aimed, and something within reach. The spot is the game's
// own, in the game's own picture, a little smaller than the drill's.
#pragma once
#include <cstddef>
#include <cstdint>

namespace dtvr::gamedata {

// Once, before the game plays: finds the function in the game's code and hooks it. False when it is not found, or
// cannot be hooked, with the reason in the log: only the drill then has a spot, as in the game.
bool hookAimSpot();

// What the hook did since the last call of this, for the log. On the render thread.
struct AimSpotNotes {
    std::size_t calls = 0;     // of the game's function: once for each run of its renderer that may draw a spot
    std::size_t games = 0;     // of them, the game's own spot: the drill's
    std::size_t spots = 0;     // of them, given the point the aim meets
    std::int32_t tool = 0;     // at the last call: the tool in the hand (HandTool in src/common/aim_spot.h)
    bool aimed = false;        // and whether the aim met something within reach
    bool otherThread = false;  // the last call came on another thread than this one
};

AimSpotNotes takeAimSpotNotes();

}  // namespace dtvr::gamedata
