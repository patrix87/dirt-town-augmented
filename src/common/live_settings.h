// live_settings.h - which of the player's settings the running mod takes at once, as the in-game menu changes them,
// and which only when the game starts again; and what the mod and the launcher each write to the settings file, which
// both may write while the game runs. Pure code, for the mod, the launcher, the settings' tabs and the tests.
#pragma once
#include <cstddef>
#include <map>
#include <sstream>
#include <string>
#include "common/settings.h"

namespace dtvr {

// What the mod runs with when the player wants these settings in a game started with those: all of the wanted ones,
// but those a running game does not take as they were at start, and the launcher's own (the language, the detailed log,
// the launcher kept open, the VR software), which the mod reads at start. The settings' tabs say of the first four
// that they wait for the game's next start: the game reads its driver's seat's travel as it loads its machines; the
// anisotropic filtering is set on the game's texture samplers as it makes them; the Enhanced Mirrors' hooks and passes
// go together, from start; the headset is told of its own queue once. The Mirror Field of View is taken at once: each
// mirror's camera and picture are worked out with it in every run of the renderer (src/stereo/mirror_pictures.cpp).
// Copies the settings: called when the player changes one, not in every frame.
inline Settings runningSettings(const Settings &started, const Settings &wanted) {
    Settings running = wanted;
    for (const PlayMode mode : {PlayMode::vr, PlayMode::desktop}) {
        running.modes[mode].seatTravel = started.modes[mode].seatTravel;
    }
    running.anisotropic = started.anisotropic;
    running.improvedMirrors = started.improvedMirrors;
    running.ownHeadsetQueue = started.ownHeadsetQueue;
    running.debug = started.debug;
    running.language = started.language;
    running.launcherStaysOpen = started.launcherStaysOpen;
    running.vrSoftware = started.vrSoftware;
    return running;
}

// What the running mod writes to the file: the settings the player wants, but the launcher's own options as the file
// has them now. The launcher lets the player change those while the game runs (its other tabs are read-only then),
// and the game's menu has none of them: written as the game started, they put back what the player had just changed
// in the launcher (review of 2026-12-23).
inline Settings settingsToSave(const Settings &wanted, const Settings &inFile) {
    Settings saved = wanted;
    saved.language = inFile.language;
    saved.launcherStaysOpen = inFile.launcherStaysOpen;
    saved.vrSoftware = inFile.vrSoftware;
    saved.debug = inFile.debug;
    return saved;
}

// The lines of the settings file by their names, such as "mirror_view" or "eyes_vr truck".
inline std::map<std::string, std::string> settingsLines(const Settings &settings) {
    std::map<std::string, std::string> lines;
    std::istringstream text(formatSettings(settings));
    for (std::string line; std::getline(text, line);) {
        const std::size_t equals = line.find(" = ");
        if (equals != std::string::npos) {
            lines.emplace(line.substr(0, equals), line);
        }
    }
    return lines;
}

// What the launcher writes to the file: the file as it is now, with only what the player changed in the launcher
// since it last read it (from before to after), line by line. The mod writes the file while the game runs, also when
// the launcher does not know of the game (started from another launcher, which closed): written whole, the launcher's
// copy put back what the game's menu had changed, such as Enhanced Mirrors off (review of 2026-12-24).
inline Settings launcherChanges(const Settings &before, const Settings &after, const Settings &inFile) {
    const std::map<std::string, std::string> was = settingsLines(before);
    std::map<std::string, std::string> lines = settingsLines(inFile);
    const std::map<std::string, std::string> now = settingsLines(after);
    for (const auto &[name, line] : was) {
        if (!now.contains(name)) {
            lines.erase(name);  // taken away, as a camera offset put back
        }
    }
    for (const auto &[name, line] : now) {
        const auto old = was.find(name);
        if (old == was.end() || old->second != line) {
            lines.insert_or_assign(name, line);
        }
    }
    std::string text;
    for (const auto &[name, line] : lines) {
        text += line + "\n";
    }
    return parseSettings(text);
}

}  // namespace dtvr
