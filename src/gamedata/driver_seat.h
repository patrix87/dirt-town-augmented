// driver_seat.h - the driver's seat still or bouncing, as the player chose: the game bounces it, and the view of a cab
// with it.
#pragma once

namespace dtvr::gamedata {

// Hooks how the game reads its machines, before it does: the seat of every machine, also new and modded ones, then
// bounces as the game's data say, or stays still.
void hookDriverSeat(bool bounces);

// The choice again, once it is known whether the headset started. For machines the game reads from now on; it reads
// them as it starts, after its graphics device is made. From any thread; without the hook, nothing.
void setDriverSeat(bool bounces);

}  // namespace dtvr::gamedata
