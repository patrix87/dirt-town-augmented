// sound_hook.h - the game's sound heard from the player's head in the headset, instead of from the game's camera.
// The game works out how loud each sound is, and how far to the left or the right, from the camera its sound update is
// given. On foot in first person that camera is some metres behind the player, and it never turns with the head. A hook
// on the function gives it a copy of the camera with the head's place and turn, or on a bike a place behind the head
// (heardFromBehind in src/gamedata/head_listener.h); the game's own camera is left alone.
// All on the game's render thread: its play screen updates the sound and runs the renderer in the same function.
#pragma once
#include "gamedata/head_listener.h"

namespace dtvr::gamedata {

// The player's setting, as the game starts and as they change it. The first time it is on, finds the function in the
// game's code and hooks it; when that fails, the log says why, once, and the sound stays the game's. Off from the
// start: no hook. Putting a hook on or taking it off stops the game's other threads for a moment, so nothing else does.
void soundFollowsHead(bool follows);

// For each frame in the headset, with the setting on: the sound of the game's next frame is heard from there.
void hearFrom(const HeadPose &head);

}  // namespace dtvr::gamedata
