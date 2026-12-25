// launcher_status.cpp - the launcher's checklist, in the player's words.
#include "launcher/launcher_status.h"
#include "launcher/vr_runtime.h"

namespace dtvr::launcher {

VrSoftware vrSoftware(const LauncherStatus &status) {
    if (!status.vrRuntime) {
        return VrSoftware::missing;
    }
    if (!isSteamVr(*status.vrRuntime)) {
        return VrSoftware::unknown;
    }
    return status.vrServerRuns ? VrSoftware::running : VrSoftware::notRunning;
}

bool startsInVr(const LauncherStatus &status) {
    const VrSoftware software = vrSoftware(status);
    return software == VrSoftware::running || software == VrSoftware::unknown;
}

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

std::string readyText(const LauncherStatus &status, const Texts &texts) {
    const auto text = [&status] {
        switch (vrSoftware(status)) {
            case VrSoftware::running:
                return Text::readyToPlay;
            case VrSoftware::notRunning:
                return Text::readyVrNotRunning;
            case VrSoftware::unknown:
                return Text::readyVrUnknown;
            case VrSoftware::missing:
                break;
        }
        return Text::readyVrMissing;
    }();
    return texts.of(text, {{.name = "runtime", .value = status.vrRuntime.value_or("")}});
}

}  // namespace dtvr::launcher
