// launcher_status.h - what the launcher knows before starting the game, and what it tells the player about it.
#pragma once
#include <cstdint>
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
    bool vrServerRuns = false;             // SteamVR's, when it is that software; false for any other
};

// The PC's VR software, as far as it can be told without starting it.
enum class VrSoftware : std::uint8_t {
    missing,     // none is set up
    notRunning,  // SteamVR, not started
    running,     // SteamVR, started
    unknown,     // another one, such as Meta's: its services may run all the time, so they do not tell of a headset
};

VrSoftware vrSoftware(const LauncherStatus &status);

// Whether the button to play starts the game in VR, else on the desktop: with SteamVR running, or with VR software that
// cannot be asked, as the mod then plays on the desktop by itself when no headset answers (StereoView::start).
bool startsInVr(const LauncherStatus &status);

// One line of the launcher's checklist: what is fine, or what the player has to do.
struct StatusLine {
    bool ready = false;
    std::string text;
};

// What the game needs to start; the VR software is not in it, as the desktop needs none.
std::vector<StatusLine> statusLines(const LauncherStatus &status, const Texts &texts);

// Whether every line is ready, so the game can be started.
bool canStart(const LauncherStatus &status);

// The checklist in one line, once every line is ready: how the game will be played, and what VR still needs.
std::string readyText(const LauncherStatus &status, const Texts &texts);

}  // namespace dtvr::launcher
