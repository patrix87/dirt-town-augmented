// launcher_view.h - what the launcher's window shows: the title, the checklist, the settings' tabs and the buttons.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "launcher/language_files.h"
#include "launcher/launcher_status.h"
#include "launcher/release_check.h"
#include "settings_ui/settings_tabs.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 900;
constexpr int kViewHeight = 960;

struct LauncherView {
    LauncherStatus status;
    settings_ui::SettingsView tabs;  // the settings, the player's language, the tab shown
    std::string version;
    std::string problem;                  // what went wrong last; empty when there is nothing to say
    bool gameRunning = false;             // started from here, with the launcher kept open
    std::optional<Release> update;        // a newer release, when one is out
    std::vector<LanguageFile> languages;  // to choose from
};

enum class LauncherAction : std::uint8_t {
    None,
    SaveSettings,
    Start,       // the game, in the headset
    StartFlat,   // the game, flat, with the mod's choices
    SaveReport,  // for somebody who can help
    OpenUpdate,  // the newer release's page
};

// Draws the whole window; what the player asked for.
LauncherAction drawLauncher(LauncherView &view);

}  // namespace dtvr::launcher
