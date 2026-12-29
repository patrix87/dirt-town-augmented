// nearby_hook.h - no vehicle offered to a player on foot who has the tow chain or a winch's hook in hand.
// The game offers getting into a vehicle first where a player wants to hook it up, and Use then does that. A hook on
// the function that lists what the player can do nearby takes the vehicles out of the list, and nothing else.
#pragma once

namespace dtvr::gamedata {

// The player's setting, as the game starts and as they change it, on the game's render thread. The first time it is on,
// finds the two functions in the game's code and hooks one; when that fails, the log says why, once, and the game
// offers what it does. Off from the start: no hook. Putting a hook on or taking it off stops the game's other threads
// for a moment.
void noGettingInWithChain(bool wanted);

}  // namespace dtvr::gamedata
