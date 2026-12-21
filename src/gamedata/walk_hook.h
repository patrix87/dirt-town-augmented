// walk_hook.h - the walker walking where the player looks.
// The game turns what the player pushes to walk into a direction of the world with its camera's yaw, so the walker
// goes where the game's camera looks, not where the player's head does. A hook on the function the game reads the two
// walk controls with turns the pair by the head's turn from that camera (src/common/walk_way.h): the game then makes
// the direction the head looks in, and its camera, the mouse and the stick are left alone.
#pragma once
#include <cstddef>
#include "common/walk_way.h"

namespace dtvr::gamedata {

// Once, before the game plays: finds the function in the game's code and hooks it. False when it is not found, or not
// once, or cannot be hooked, with the reason in the log: the walker then walks as it always does.
bool hookWalk();

// On the render thread, in each frame the walk is to follow the head: how far the head is turned from the game's
// camera of that frame, seen from above (headTurn() in src/common/walk_way.h): radians, positive to the right. It
// counts until the next frame says otherwise, and for a quarter of a second at most, should no frame follow.
void walkTurned(double turn);

// On the render thread: the walker walks by the game's camera again, from the game's next reading.
void walkAsGame();

// What the hook did since the last call of this, for the log. On the render thread.
struct WalkNotes {
    std::size_t reads = 0;     // of the two walk controls by the game
    std::size_t turned = 0;    // of them, turned by the head
    bool otherThread = false;  // the last reading came on another thread than this one
    WalkPush pushed;           // the last push the player made, by the game's camera
    WalkPush given;            // and what the game was given for it
    double turn = 0.0;         // by this much: radians, positive to the right
};

WalkNotes takeWalkNotes();

}  // namespace dtvr::gamedata
