// settings_tabs.h - the mod's settings in five tabs, Comfort, Camera, Graphics, Controls and Quality of Life: what the
// launcher's window shows between its checklist and its buttons. In the first three, each setting in a row with a
// column for VR and one for the desktop, and at the end of Graphics, closed at first, Advanced: what few players need
// to change. Needs a current Dear ImGui context; knows nothing of what it is drawn in.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "common/controller_button.h"
#include "common/geometry.h"
#include "common/keys.h"
#include "common/pad_capture.h"
#include "common/performance_advice.h"
#include "common/play_mode.h"
#include "common/settings.h"
#include "common/texts.h"
#include "common/upscalers.h"

namespace dtvr::settings_ui {

enum class SettingsTab : std::uint8_t {
    comfort,        // how the player sits, looks and walks
    camera,         // what else the view does in first person, and its damping
    graphics,       // what the picture is made of, and the frame timing
    keybinds,       // the mod's keys and controllers' buttons
    qualityOfLife,  // small helps for the game itself; the last, as they go once the game has its own
};

constexpr int kSettingsTabs = 5;

// What is printed on keys of the player's keyboard, by the mod's code of the key (where it is): the letters, digits and
// signs, which move between layouts. Keys without one are shown by their name in the settings file.
using KeyLabels = std::map<int, std::string>;

// The tab so many steps after this one, round: -1 the one before, 1 the one after.
constexpr SettingsTab tabAfter(SettingsTab tab, int steps) {
    return static_cast<SettingsTab>(((static_cast<int>(tab) + steps) % kSettingsTabs + kSettingsTabs) % kSettingsTabs);
}

// In the mod's menu, where the player is now: the camera offset and the mirrors' own turns of this kind of machine, or
// on foot; and whether the player asked to put them back.
struct CurrentPlace {
    std::string machine;  // the kind of machine, as the settings file names it; empty: on foot
    Vector3 offset;       // the camera offset, metres: x right, y up, -z ahead
    std::array<Vector3, 3>
        mirrors{};            // the player's own turn of the left, middle and right mirror, degrees: x out, y up
    bool hasMirrors = false;  // in a machine, with the enhanced mirrors
    PlayMode mode = PlayMode::desktop;  // the mirrors' turns are this mode's
    bool resetOffset = false;           // pressed in this frame
    bool resetMirrors = false;
};

struct SettingsView {
    Settings settings;                     // the player changes them here
    std::optional<KeyAction> choosingKey;  // the action the player is choosing keys or buttons for
    bool choosingPad = false;              // a controller's buttons
    PadCapture padCapture;
    std::vector<ControllerButton> joysticksDown;  // now, while the player chooses buttons
    std::vector<JoystickName> joystickNames;      // of those connected
    std::optional<KeyCombo> keyPressed;           // in this frame, by where the key is, with the modifiers held
    KeyLabels keyLabels;                          // empty: the names of the settings file
    // Why DLAA and DLSS, and AMD FSR, cannot run on this PC; nothing until that is known, when every choice can be
    // picked.
    std::optional<UpscalerSupport> upscalers;
    Texts texts;                             // in the player's language
    SettingsTab tab = SettingsTab::comfort;  // the one shown
    bool tabScrolls = false;                 // it does not fit in its room, as drawn last: for the tests
    // Drawn by the mod in a game started with these settings: a row the game takes only as it starts says so, and the
    // resolution is taken once its slider is let go. Nothing in the launcher.
    std::optional<Settings> started;
    std::optional<CurrentPlace> place;  // in the mod's menu, in play: the Comfort tab shows it
    std::optional<PlayMode> playing;    // in the mod's menu: the mode played now, whose column is marked
    int monitorHz = 0;                  // in the mod's menu: the refresh rate of the window's monitor; 0: not known
    Advice advice;                      // the recommendations, under the Comfort tab's settings

    // Whether every joystick is to be read, for the player to choose a button of any.
    bool choosingButtons() const {
        return choosingKey.has_value() && choosingPad;
    }
};

// The size of the mod's in-game menu, in pixels of its layout: the launcher's width, and the tallest tab with the tabs'
// names over it and a line of help under it.
constexpr int kMenuWidth = 900;
constexpr int kMenuHeight = 800;

// The mod's in-game menu: the tabs' names and the tab shown in a window over the whole display, the tab scrolling only
// if it does not fit, and the hint under them. Whether the player changed a setting.
bool drawMenuWindow(SettingsView &view, const std::string &hint);

// An action's key combo as the player knows it: the modifiers, and the key with what is printed on it on the player's
// keyboard where that is known, else its name in the settings file.
std::string keyText(const SettingsView &view, KeyAction action);

// The tabs' names in a row, the one shown in the machines' yellow, over a line. Pressing another shows it. How wide the
// names are together, in Dear ImGui's pixels: what the row has left is after them.
float drawTabNames(SettingsView &view);

// The tab shown. Whether the player changed a setting.
bool drawTab(SettingsView &view);

}  // namespace dtvr::settings_ui
