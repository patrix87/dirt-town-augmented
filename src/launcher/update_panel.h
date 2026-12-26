// update_panel.h - the panel over the launcher's window about a newer version: its notes, and the choice to install it.
// Needs a current Dear ImGui context; knows nothing of the web or the disk.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "common/texts.h"
#include "launcher/release_check.h"
#include "launcher/release_notes.h"

namespace dtvr::launcher {

struct UpdatePanel {
    Release release;
    std::vector<NoteLine> notes;  // the release's, as they are shown
    bool open = false;
    bool installed = false;         // this copy by the installer, which alone can be updated from here
    bool gameRunning = false;       // with the mod, however it was started
    std::optional<float> progress;  // of the download, 0 to 1, while it goes on
    bool cancelling = false;        // asked for, and not done yet
    std::string problem;            // why nothing was installed the last time; empty when there is nothing to say
    bool fits = true;               // drawn: whether all but the notes, which scroll, fits in the panel
};

enum class UpdateChoice : std::uint8_t {
    none,
    install,   // download the installer, check it and run it
    cancel,    // the download
    openPage,  // the release's page on GitHub
};

// Draws the panel while it is open, over the current window. What the player chose: nothing is downloaded before
// UpdateChoice::install.
UpdateChoice drawUpdatePanel(UpdatePanel &panel, const Texts &texts);

}  // namespace dtvr::launcher
