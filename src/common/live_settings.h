// live_settings.h - which of the player's settings the running mod takes at once, as the in-game menu changes them,
// and which only when the game starts again. Pure code, for the mod, the settings' tabs and the tests.
#pragma once
#include <cstdint>
#include "common/settings.h"

namespace dtvr {

// The settings a running game cannot take: the mod acts on them once, as the game starts or loads.
enum class StartSetting : std::uint8_t {
    seatTravel,       // the driver's seat is held still by a hook installed at start only when it is off
    anisotropic,      // set on the game's texture samplers as it makes them, when it loads
    improvedMirrors,  // its hook on the game's mirror width and the mirror passes go together, from start
    mirrorView,       // the game reads its mirrors' width as it loads (src/gamedata/mirror_view.h)
    machineInk,       // a width of its own on machines, when the game did not start with one: its pipelines are
                      // tagged as it loads (src/stereo/outline_tags.h); with one, a change is taken at once
    natureInk,        // the same on the ground and nature
};

// Whether a change of this setting waits for the game's next start, in a game started with these settings.
inline bool waitsForRestart(StartSetting setting, const Settings &started) {
    switch (setting) {
        case StartSetting::machineInk:
            return !ownMachineInk(started);
        case StartSetting::natureInk:
            return !ownNatureInk(started);
        case StartSetting::seatTravel:
        case StartSetting::anisotropic:
        case StartSetting::improvedMirrors:
        case StartSetting::mirrorView:
            break;
    }
    return true;
}

// What the mod runs with when the player wants these settings in a game started with those: all of the wanted ones,
// but those a running game cannot take as they were at start, and the launcher's own (the language, the detailed log,
// the launcher kept open), which the mod reads at start. The black ink on machines, or on the ground and nature,
// without a width of its own at start is drawn as the ink on everything else: it has the ink's width. Copies the
// settings: called when the player changes one, not in every frame.
inline Settings runningSettings(const Settings &started, const Settings &wanted) {
    Settings running = wanted;
    running.seatTravel = started.seatTravel;
    running.anisotropic = started.anisotropic;
    running.improvedMirrors = started.improvedMirrors;
    running.mirrorView = started.mirrorView;
    running.debug = started.debug;
    running.language = started.language;
    running.launcherStaysOpen = started.launcherStaysOpen;
    if (!ownMachineInk(started)) {
        running.outlineMachines = running.outlineInk;
    }
    if (!ownNatureInk(started)) {
        running.outlineNature = running.outlineInk;
    }
    return running;
}

}  // namespace dtvr
