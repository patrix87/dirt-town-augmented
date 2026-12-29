// view_controls.h - the game's own controls for the view: where its code takes a press of them, whatever key or button
// the player gave them in the game. Pure searches, in the game's program (docs/game-memory.md, "Change view").
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include "gamedata/code_search.h"

namespace dtvr::gamedata {

// "Change view", player.camera: an action, which the game does once for each press.
struct ChangeView {
    std::size_t dispatch = 0;  // the function that does an action, as bytes from the program's start
    std::uint8_t action = 0;   // this one's number
};

// The function by the play screen's calls of it for a key and for a gamepad's button, which must all agree (build
// 27535554: 0x9669f0, called at 0x97ff3e, 0x980872 and 0x9695d5; build 27700264: 0x917ad0, called at 0x92fb85, 0x93000c
// and 0x918fac), and the number from the row with that name in the game's table of controls, whose rows are not as long
// in every build.
std::optional<ChangeView> findChangeView(const Program &program);

}  // namespace dtvr::gamedata
