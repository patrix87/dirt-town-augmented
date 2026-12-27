// monitor_rate.h - the refresh rate of the monitor the game's window is on, for the Frame Rate Limit's choice
// "Monitor" and its name in the menu. Read as the game claims its window, and again only when SDL says that the window
// is on another monitor or that a monitor's mode changed. Cost: two comparisons for each event the game polls, and one
// relaxed atomic load where the rate is used; nothing on the graphics card.
#pragma once
#include "mod/sdl_table.h"

namespace dtvr::monitor_rate {

// The game's window is this one: reads its monitor's refresh rate. On the thread that claims the window. sdl: without
// hooks. Hz; 0: SDL does not know it.
float follow(const SdlTable &sdl, SDL_Window *window);

// An event the game polls, on its thread: when it tells of another monitor or mode for the window, the rate is read
// again, and the log says it.
void noteEvent(const SdlTable &sdl, const SDL_Event &event);

// The rate, to the nearest whole frame a second; 0 when it is not known. Any thread.
int hz();

}  // namespace dtvr::monitor_rate
