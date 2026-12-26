// launcher_status.h - what the launcher knows before starting the game, and what it tells the player about it.
#pragma once
#include <optional>
#include <string>
#include <vector>
#include "common/texts.h"
#include "launcher/steam_library.h"
#include "launcher/vr_runtime.h"

namespace dtvr::launcher {

struct LauncherStatus {
    std::optional<SteamGame> game;  // nothing: not in any Steam library
    bool steamRunning = false;
    bool modPresent = false;  // the mod's files are beside the launcher
    VrSoftware vr;            // what is installed, and which of it will show the game; it need not run yet
};

// One line of the launcher's checklist: what is fine, or what the player has to do.
struct StatusLine {
    bool ready = false;
    std::string text;
};

// What the game needs to start; the VR software is not in it, as the desktop needs none.
std::vector<StatusLine> statusLines(const LauncherStatus &status, const Texts &texts);

// Whether every line is ready, so the game can be started on the desktop.
bool canStart(const LauncherStatus &status);

// Whether it can be started in VR too: with VR software installed. The mod's connecting to it starts it, and without a
// headset the mod plays on the desktop by itself (StereoView::start).
bool canStartInVr(const LauncherStatus &status);

// The checklist in one line, once every line is ready: how the game can be played, and with which VR software.
std::string readyText(const LauncherStatus &status, const Texts &texts);

}  // namespace dtvr::launcher
