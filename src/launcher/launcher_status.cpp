// launcher_status.cpp - the launcher's checklist, in the player's words.
#include "launcher/launcher_status.h"
#include <algorithm>

namespace dtvr::launcher {
namespace {

StatusLine line(bool ready, const char *whenReady, const char *whatToDo) {
    return {.ready = ready, .text = ready ? whenReady : whatToDo};
}

}  // namespace

std::vector<StatusLine> statusLines(const LauncherStatus &status) {
    return {
        line(status.gameFolder.has_value(), "Dirt Town is installed", "Dirt Town was not found: install it from Steam"),
        line(status.steamRunning, "Steam is running", "Steam is not running: start it and sign in"),
        line(status.modPresent, "The mod is ready", "Files are missing: unzip the whole mod again"),
    };
}

bool canStart(const LauncherStatus &status) {
    return std::ranges::all_of(statusLines(status), &StatusLine::ready);
}

}  // namespace dtvr::launcher
