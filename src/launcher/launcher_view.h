// launcher_view.h - what the launcher's window shows: the title, the checklist and the start button.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <string>
#include "launcher/launcher_status.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 460;
constexpr int kViewHeight = 320;

struct LauncherView {
    LauncherStatus status;
    std::string version;
    std::string problem;  // why the last start failed; empty when there is nothing to say
};

// Sets the font and the colours, once, for this display scale (1 = 100 %).
void applyStyle(float displayScale);

// Draws the whole window; true when the player pressed the start button.
bool drawLauncher(const LauncherView &view);

}  // namespace dtvr::launcher
