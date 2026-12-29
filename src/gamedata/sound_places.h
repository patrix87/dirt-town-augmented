// sound_places.h - the game's function that updates its sound, and the call of it while the player plays.
// Once in each frame it draws, the game's play screen updates the sound with one function, `void f(audio *, const
// world *, const camera *, float seconds)`: the place in the camera is where the sound is heard from, its three angles
// say which way is right. The game's player of clips calls the same function, with a camera of its own
// (docs/game-memory.md, "The sound").
#pragma once
#include <cstddef>
#include <optional>
#include "gamedata/code_search.h"

namespace dtvr::gamedata {

// As bytes from the program's start.
struct SoundPlaces {
    std::size_t function = 0;
    std::size_t playReturn = 0;  // where the play screen's call of it returns to
};

// The function is found where it reads the camera's yaw, roll and pitch, right after it writes the number 20 and two
// empty blocks beside it (build 27535554: read at 0xbb27f4, the function at 0xbb2720; build 27700264: 0xb1ffc4 and
// 0xb1fef0), then by its beginning, before that, and by the register it reads through, which is its third argument. Of
// the program's calls of it, the play screen's is the one that takes the camera from the caller's stack frame (0x974311
// and 0x9245d9); the player of clips has it in a register. Nothing when one of them is not found as expected, or that
// call not once.
std::optional<SoundPlaces> findSoundPlaces(const Program &program);

}  // namespace dtvr::gamedata
