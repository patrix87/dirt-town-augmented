// launcher_status.cpp - the launcher's checklist, in the player's words.
#include "launcher/launcher_status.h"

namespace dtvr::launcher {

std::vector<StatusLine> statusLines(const LauncherStatus &status, const Texts &texts) {
    const auto line = [&](bool ready, Text whenReady, Text whatToDo) {
        return StatusLine{.ready = ready, .text = texts.of(ready ? whenReady : whatToDo)};
    };
    return {
        line(status.game.has_value(), Text::gameInstalled, Text::gameMissing),
        line(status.steamRunning, Text::steamRunning, Text::steamNotRunning),
        line(status.modPresent, Text::modReady, Text::modFilesMissing),
    };
}

bool canStart(const LauncherStatus &status) {
    return status.game.has_value() && status.steamRunning && status.modPresent;
}

bool canStartInVr(const LauncherStatus &status) {
    return canStart(status) && runtimeToUse(status.vr) != nullptr;
}

std::string readyText(const LauncherStatus &status, const Texts &texts) {
    const VrRuntime *runtime = runtimeToUse(status.vr);
    return runtime == nullptr ? texts.of(Text::readyVrMissing)
                              : texts.of(Text::readyToPlay, {{.name = "runtime", .value = runtime->name}});
}

}  // namespace dtvr::launcher
