// aim_hook.h - the game's tools on foot aimed along the player's line of sight.
// The game aims from its camera, which is behind the walker, along its middle; in first person the player sees from
// the walker's eyes. A hook on the function the game sets that ray with gives it the player's sight instead
// (src/common/aim_ray.h), so the tools hit what the player looks at. The game works out what the ray meets inside that
// function, so nothing else of the game is touched.
#pragma once
#include <cstddef>
#include "common/aim_ray.h"

namespace dtvr::gamedata {

// Once, before the game plays: finds the function in the game's code and hooks it. False when it is not found, or not
// once, or cannot be hooked, with the reason in the log: the game then aims as it always does.
bool hookAim();

// On the render thread, in each frame the player's sight is to be the aim: the sight as the game's camera sees it in
// that frame (seenFrom() in src/common/aim_ray.h). It counts until the next frame says otherwise, and for a quarter of
// a second at most, should no frame follow.
void aimAlong(const AimRay &seen);

// On the render thread: the game aims by itself again, from its next call.
void aimAsGame();

// Whether the player's sight is the aim now: given by aimAlong() and still fresh. On any thread.
bool sightIsAim();

// What the hook did since the last call of this, for the log. On the render thread.
struct AimNotes {
    std::size_t calls = 0;     // of the game's function
    std::size_t sights = 0;    // of them, given the player's sight
    bool otherThread = false;  // the last call came on another thread than this one
    AimRay game;               // the last ray the game asked for: world, metres
    AimRay sight;              // and the last one it was given instead
};

AimNotes takeAimNotes();

}  // namespace dtvr::gamedata
