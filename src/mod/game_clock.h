// game_clock.h - the Steady Game Clock setting (experimental, VR only): the game's three SDL clocks, SDL_GetTicksNS,
// SDL_GetTicks and SDL_GetPerformanceCounter, moved on by the headset's display step at each frame's start
// (src/common/steady_clock.h), through hooks put into the game's table of SDL functions while the setting is on, and
// taken out again once the game's clock is back on the real one. SDL's dynamic API has the game's every SDL call go
// through that table, read anew in each call, so a hook put in during play takes every call from then on, and without
// the setting the game's clocks are SDL's own, untouched.
#pragma once
#include <cstdint>
#include <optional>
#include "mod/sdl_table.h"

namespace dtvr::game_clock {

// Once, as the mod's hooks go into the game's table, on the game's main thread: where the table is, and the game's own
// clock functions in it, SDL's. Nothing is hooked yet.
void prepare(SdlTable &game);

// On the render thread, once a frame, right after the wait for the headset: steady, the setting is on with the headset
// started; displayNs, when the headset will show this frame (xrWaitFrame's predictedDisplayTime), none when it shows
// none. The first frame with the setting puts the hooks in; once the setting is off and the game's clock has come back
// to the real one, they go. Never on: one branch.
void frameStarts(bool steady, std::optional<std::int64_t> displayNs);

// On the render thread, as the game ends: what the clock did since its last line in the log, while it is hooked.
void report();

}  // namespace dtvr::game_clock
