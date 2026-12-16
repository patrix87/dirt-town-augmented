// driver_seat.h - keeping the driver's seat still: the game bounces it, and the view of a cab with it.
// Whether the view turns to the bucket is an option of the game itself, in its menu.
#pragma once

namespace dtvr::gamedata {

// Before the game reads its machines' data. Works for every machine, also new and modded ones.
void holdDriverSeats();

}  // namespace dtvr::gamedata
