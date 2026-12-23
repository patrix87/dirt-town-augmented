// launcher_view.h - what the launcher's window shows: the title, the checklist, the settings and the buttons.
// Needs a current Dear ImGui context; knows nothing of the window it is drawn in.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "common/settings.h"
#include "common/texts.h"
#include "common/upscalers.h"
#include "launcher/language_files.h"
#include "launcher/pad_capture.h"
#include "launcher/launcher_status.h"
#include "launcher/release_check.h"

namespace dtvr::launcher {

// The size of the launcher's content, in pixels at a display scale of 100 %.
constexpr int kViewWidth = 900;
constexpr int kViewHeight = 960;

// The options are in three tabs; the checklist, the language and the buttons are outside of them.
enum class LauncherTab : std::uint8_t {
    comfort,   // how the player sits, looks and walks in the headset
    graphics,  // what the picture is made of
    keybinds,  // the mod's keys and gamepad buttons
};

// What is printed on keys of the player's keyboard, by the mod's code of the key (where it is): the letters, digits and
// signs, which move between layouts. Keys without one are shown by their name in the settings file.
using KeyLabels = std::map<int, std::string>;

struct LauncherView {
    LauncherStatus status;
    Settings settings;  // the player changes them here
    std::string version;
    std::string problem;                   // what went wrong last; empty when there is nothing to say
    bool gameRunning = false;              // started from here, with the launcher kept open
    std::optional<KeyAction> choosingKey;  // the action the player is choosing a key combo or gamepad buttons for
    bool choosingPad = false;              // gamepad buttons
    PadCapture padCapture;
    std::optional<KeyCombo> keyPressed;  // in this frame, by where the key is, with the modifiers held
    KeyLabels keyLabels;                 // empty: the names of the settings file
    std::optional<Release> update;       // a newer release, when one is out
    // Why DLAA and DLSS, and AMD FSR, cannot run on this PC; nothing until the launcher knows, when every choice can be
    // picked.
    std::optional<UpscalerSupport> upscalers;
    Texts texts;                             // in the player's language
    std::vector<LanguageFile> languages;     // to choose from
    LauncherTab tab = LauncherTab::comfort;  // the one shown
    bool tabScrolls = false;                 // it does not fit in the window, as drawn last: for the tests
};

// Sets the font and the colours, once, for this display scale (1 = 100 %).
void applyStyle(float displayScale);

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
