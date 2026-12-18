// launcher_view.h - what the launcher's window shows: the title, the checklist, the settings and the buttons.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <cstdint>
#include <string>
#include "common/settings.h"
#include "launcher/launcher_status.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 460;
constexpr int kViewHeight = 540;

struct LauncherView {
    LauncherStatus status;
    Settings settings;  // the player changes them here
    std::string version;
    std::string problem;  // what went wrong last; empty when there is nothing to say
};

// Sets the font and the colours, once, for this display scale (1 = 100 %).
void applyStyle(float displayScale);

enum class LauncherAction : std::uint8_t {
    None,
    SaveSettings,
    Start,       // the game
    SaveReport,  // for somebody who can help
};

// Draws the whole window; what the player asked for.
LauncherAction drawLauncher(LauncherView &view);

}  // namespace dtvr::launcher
