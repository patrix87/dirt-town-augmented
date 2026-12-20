// launcher_status.cpp - the launcher's checklist, in the player's words.
#include "launcher/launcher_status.h"
#include <algorithm>

namespace dtvr::launcher {
namespace {

StatusLine line(bool ready, const std::string &whenReady, const std::string &whatToDo) {
    return {.ready = ready, .text = ready ? whenReady : whatToDo};
}

}  // namespace

std::vector<StatusLine> statusLines(const LauncherStatus &status) {
    return {
        line(status.game.has_value(), "Dirt Town is installed", "Dirt Town was not found: install it from Steam"),
        line(status.steamRunning, "Steam is running", "Steam is not running: start it and sign in"),
        line(status.modPresent, "The mod is ready", "Files are missing: unzip the whole mod again"),
        line(status.vrRuntime.has_value(), "VR runs on " + status.vrRuntime.value_or(""),
             "No VR software is set up: make SteamVR, or your headset's own, the OpenXR runtime in its settings"),
    };
}

bool canStart(const LauncherStatus &status) {
    return std::ranges::all_of(statusLines(status), &StatusLine::ready);
}

std::string readyText(const LauncherStatus &status) {
    return "Ready to play in VR with " + status.vrRuntime.value_or("your VR software");
}

}  // namespace dtvr::launcher
