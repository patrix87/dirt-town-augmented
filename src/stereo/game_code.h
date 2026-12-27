// game_code.h - looking at the game's program in memory: which function an address is in, and what a function calls.
#pragma once
#include <cstddef>
#include <string_view>
#include <vector>

namespace dtvr::stereo {

// The start of the game function this address is in; nullptr when it is not in the game's executable.
void *gameFunctionAt(const void *address);

// Where a game function is in the executable, for the log.
std::ptrdiff_t gameOffset(const void *function);

// An address a game function returns to: the game functions its caller calls directly before that one, the last call
// first, each function once.
std::vector<void *> callsBefore(const void *address);

// Whether the game function this address is in uses a text that begins so. What a function writes to the game's log
// says what it is for, also once an update of the game has moved it.
bool usesText(const void *address, std::string_view beginning);

}  // namespace dtvr::stereo
