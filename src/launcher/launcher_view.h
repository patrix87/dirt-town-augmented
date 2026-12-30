// launcher_view.h - what the launcher's window shows: the title, the checklist, the settings' tabs and the buttons.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "launcher/installer_panel.h"
#include "launcher/language_files.h"
#include "launcher/launcher_status.h"
#include "launcher/update_panel.h"
#include "settings_ui/settings_tabs.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 900;
constexpr int kViewHeight = 1045;

// The height of the window's content that fits on a monitor, pixels: wanted, or what is left of the monitor's room
// (without the taskbar) under the window's title and borders. Wanted when that is no height at all.
constexpr int fittingHeight(int wanted, int room, int borders) {
    const int left = room - borders;
    return left > 0 ? std::min(wanted, left) : wanted;
}

struct LauncherView {
    LauncherStatus status;
    settings_ui::SettingsView tabs;  // the settings, the player's language, the tab shown
    std::string version;
    std::string problem;                      // what went wrong last; empty when there is nothing to say
    bool gameRunning = false;                 // started from here, with the launcher kept open
    std::optional<UpdatePanel> update;        // about a newer release, when one is out
    std::optional<InstallerPanel> installer;  // in the version without updates: where the one with them is
    std::vector<LanguageFile> languages;      // to choose from
    bool vrSoftwareCut = false;               // its name did not fit in its list, as drawn last: for the tests
};

enum class LauncherAction : std::uint8_t {
    None,
    SaveSettings,
    StartVr,       // the game, in the headset
    StartDesktop,  // the game, without it
    SaveReport,    // for somebody who can help
    ShowUpdate,    // the panel about the newer release, or about the installer
    Update,        // download its installer and run it
    CancelUpdate,
    OpenReleasePage,
};

// Draws the whole window; what the player asked for.
LauncherAction drawLauncher(LauncherView &view);

}  // namespace dtvr::launcher
