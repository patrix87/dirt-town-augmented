// installer_panel.h - the Nexus Mods version's panel over the launcher's window: that it does not look for updates, and
// where the installer of the version that does is. Needs a current Dear ImGui context; knows nothing of the web.
#pragma once
#include "common/texts.h"

namespace dtvr::launcher {

// The latest release's page, whichever it is, as this version does not ask.
constexpr const char *kInstallerPage = "https://github.com/patrix87/dirt-town-augmented/releases/latest";

struct InstallerPanel {
    bool open = false;
    bool fits = true;  // drawn: whether all of it fits in the window
};

// Draws the panel while it is open, over the current window. Whether the player asked for the page.
bool drawInstallerPanel(InstallerPanel &panel, const Texts &texts);

}  // namespace dtvr::launcher
