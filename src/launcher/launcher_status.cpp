// launcher_status.cpp - the launcher's checklist, in the player's words.
#include "launcher/launcher_status.h"

namespace dtvr::launcher {

std::vector<StatusLine> statusLines(const LauncherStatus &status, const Texts &texts) {
    const auto line = [&](bool ready, Text whenReady, Text whatToDo) {
        return StatusLine{.ready = ready, .text = texts.of(ready ? whenReady : whatToDo)};
    };
    StatusLine runtime = line(status.vrRuntime.has_value(), Text::vrRuntime, Text::vrMissing);
    runtime.text = filled(runtime.text, {{.name = "runtime", .value = status.vrRuntime.value_or("")}});
    return {
        line(status.game.has_value(), Text::gameInstalled, Text::gameMissing),
        line(status.steamRunning, Text::steamRunning, Text::steamNotRunning),
        line(status.modPresent, Text::modReady, Text::modFilesMissing),
        runtime,
    };
}

bool canStart(const LauncherStatus &status) {
    return status.game.has_value() && status.steamRunning && status.modPresent && status.vrRuntime.has_value();
}

bool canStartFlat(const LauncherStatus &status) {
    return status.game.has_value() && status.steamRunning && status.modPresent;
}

std::string readyText(const LauncherStatus &status, const Texts &texts) {
    return texts.of(Text::readyToPlay, {{.name = "runtime", .value = status.vrRuntime.value_or("")}});
}

}  // namespace dtvr::launcher
