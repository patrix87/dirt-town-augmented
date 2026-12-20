// launcher_view.h - what the launcher's window shows: the title, the checklist, the settings and the buttons.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "common/settings.h"
#include "common/texts.h"
#include "launcher/language_files.h"
#include "launcher/launcher_status.h"
#include "launcher/release_check.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 900;
constexpr int kViewHeight = 680;

struct LauncherView {
    LauncherStatus status;
    Settings settings;  // the player changes them here
    std::string version;
    std::string problem;                   // what went wrong last; empty when there is nothing to say
    bool gameRunning = false;              // started from here, with the launcher kept open
    std::optional<KeyAction> choosingKey;  // the key the player is choosing in the Keys tab
    std::optional<Release> update;         // a newer release, when one is out
    Texts texts;                           // in the player's language
    std::vector<LanguageFile> languages;   // to choose from
};

// Sets the font and the colours, once, for this display scale (1 = 100 %).
void applyStyle(float displayScale);

enum class LauncherAction : std::uint8_t {
    None,
    SaveSettings,
    Start,       // the game
    SaveReport,  // for somebody who can help
    OpenUpdate,  // the newer release's page
    OpenFolder,  // the mod's folder, with its log
};

// Draws the whole window; what the player asked for.
LauncherAction drawLauncher(LauncherView &view);

}  // namespace dtvr::launcher
