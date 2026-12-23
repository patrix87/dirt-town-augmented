// launcher_status.h - what the launcher knows before starting the game, and what it tells the player about it.
#pragma once
#include <optional>
#include <string>
#include <vector>
#include "common/texts.h"
#include "launcher/steam_library.h"

namespace dtvr::launcher {

struct LauncherStatus {
    std::optional<SteamGame> game;  // nothing: not in any Steam library
    bool steamRunning = false;
    bool modPresent = false;               // the mod's files are beside the launcher
    std::optional<std::string> vrRuntime;  // the name of the VR software; nothing: none is set up
};

// One line of the launcher's checklist: what is fine, or what the player has to do.
struct StatusLine {
    bool ready = false;
    std::string text;
};

std::vector<StatusLine> statusLines(const LauncherStatus &status, const Texts &texts);

// Whether every line is ready, so the game can be started.
bool canStart(const LauncherStatus &status);

// Whether the game can start flat: all of that but the VR software.
bool canStartFlat(const LauncherStatus &status);

// The checklist in one line, once every line is ready: which VR software will show the game.
std::string readyText(const LauncherStatus &status, const Texts &texts);

}  // namespace dtvr::launcher
