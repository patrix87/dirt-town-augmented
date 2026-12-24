// live_settings.h - which of the player's settings the running mod takes at once, as the in-game menu changes them,
// and which only when the game starts again. Pure code, for the mod, the settings' tabs and the tests.
#pragma once
#include "common/settings.h"

namespace dtvr {

// What the mod runs with when the player wants these settings in a game started with those: all of the wanted ones,
// but those a running game cannot take as they were at start, and the launcher's own (the language, the detailed log,
// the launcher kept open), which the mod reads at start. The settings' tabs say of the first four that they wait for
// the game's next start: the driver's seat is held still by a hook installed at start only when it is off; the
// anisotropic filtering is set on the game's texture samplers as it makes them; the Enhanced Mirrors' hook on the
// game's mirror width and their passes go together, from start; the game reads its mirrors' width as it loads
// (src/gamedata/mirror_view.h). Copies the settings: called when the player changes one, not in every frame.
inline Settings runningSettings(const Settings &started, const Settings &wanted) {
    Settings running = wanted;
    running.seatTravel = started.seatTravel;
    running.anisotropic = started.anisotropic;
    running.improvedMirrors = started.improvedMirrors;
    running.mirrorView = started.mirrorView;
    running.debug = started.debug;
    running.language = started.language;
    running.launcherStaysOpen = started.launcherStaysOpen;
    return running;
}

}  // namespace dtvr
