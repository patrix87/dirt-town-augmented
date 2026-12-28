// keys.h - the mod's keys and gamepad buttons: what each action does, the key combo and the buttons the player gave it,
// and their names in the settings file.
// A key is its USB HID usage, which SDL's scancodes are (SDL_scancode.h): the same on every keyboard layout, as the mod
// reads where a key is, not what it types. A button is SDL's number for it (SDL_GamepadButton), by its place on the
// pad. Pure code, for the mod, the launcher and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "common/texts.h"

namespace dtvr {

// USB HID usages of the keys the mod knows (SDL_scancode.h). Letters and digits are in runs.
namespace key {
constexpr int kLetterA = 4;
constexpr int kLetterZ = 29;
constexpr int kDigit1 = 30;
constexpr int kDigit0 = 39;
constexpr int kF1 = 58;
constexpr int kF12 = 69;
constexpr int kF2 = 59;
constexpr int kF3 = 60;
constexpr int kKeypad1 = 89;
constexpr int kKeypad0 = 98;
constexpr int kF4 = 61;
constexpr int kF5 = 62;
constexpr int kF6 = 63;
constexpr int kF7 = 64;
constexpr int kF10 = 67;
constexpr int kInsert = 73;
constexpr int kHome = 74;
constexpr int kPageUp = 75;
constexpr int kDelete = 76;
constexpr int kEnd = 77;
constexpr int kPageDown = 78;
constexpr int kRight = 79;  // the arrows
constexpr int kLeft = 80;
constexpr int kDown = 81;
constexpr int kUp = 82;
constexpr int kLeftCtrl = 224;  // the modifiers, on each side
constexpr int kLeftShift = 225;
constexpr int kLeftAlt = 226;
constexpr int kRightCtrl = 228;
constexpr int kRightShift = 229;
constexpr int kRightAlt = 230;
}  // namespace key

// Modifiers held with a key, either side's, as bits.
namespace modifier {
constexpr std::uint8_t kCtrl = 1;
constexpr std::uint8_t kShift = 2;
constexpr std::uint8_t kAlt = 4;
}  // namespace modifier

// A key, with the modifiers held for it.
struct KeyCombo {
    int key = 0;
    std::uint8_t modifiers = 0;

    constexpr bool operator==(const KeyCombo &) const = default;
};

// SDL's numbers of the gamepad buttons the mod knows, by their place: the names are those of an Xbox pad.
namespace pad {
constexpr int kNone = -1;
constexpr int kButtonA = 0;  // SDL_GAMEPAD_BUTTON_SOUTH
constexpr int kButtonB = 1;
constexpr int kButtonX = 2;
constexpr int kButtonY = 3;
constexpr int kView = 4;  // SDL_GAMEPAD_BUTTON_BACK; 5 is the Guide button, Steam's or Windows'
constexpr int kMenu = 6;
constexpr int kLeftStick = 7;
constexpr int kRightStick = 8;
constexpr int kLB = 9;
constexpr int kRB = 10;
constexpr int kDPadUp = 11;
constexpr int kDPadDown = 12;
constexpr int kDPadLeft = 13;
constexpr int kDPadRight = 14;
constexpr int kButtons = 15;  // SDL's buttons 0 to 14, from A to the D-pad's right
}  // namespace pad

// One button, or one held and then another pressed. Nothing by default.
struct PadCombo {
    int held = pad::kNone;
    int button = pad::kNone;

    constexpr bool isSet() const {
        return button != pad::kNone;
    }

    constexpr bool operator==(const PadCombo &) const = default;
};

// What the mod's keys do; their order is the launcher's.
enum class KeyAction : std::uint8_t {
    recenter,     // pressed: the view ahead again; held for a second in a cab: the eyes back at their place
    horizon,      // the level horizon on or off
    firstPerson,  // first person on foot on or off
    crouch,       // held: the eyes lower, on foot in first person
    smoothing,    // the mod's smoothing of edges on or off, to see what it does
    menu,         // the mod's settings menu in the game, open or closed
    performance,  // the performance view shown or hidden
    switchVr,     // from the desktop to VR, also to try again without a headset; from VR to the desktop
    eyesAhead,    // the six that move the eyes in a cab, or on foot
    eyesBack,
    eyesLeft,
    eyesRight,
    eyesUp,
    eyesDown,
    // Twelve that turn the machine's mirrors in its cab, held: for each mirror, the left one, the one in the middle
    // and the right one (src/stereo/mirror_turn.h), what it shows to the left, right, up and down.
    leftMirrorLeft,
    leftMirrorRight,
    leftMirrorUp,
    leftMirrorDown,
    middleMirrorLeft,
    middleMirrorRight,
    middleMirrorUp,
    middleMirrorDown,
    rightMirrorLeft,
    rightMirrorRight,
    rightMirrorUp,
    rightMirrorDown,
};
constexpr std::size_t kKeyActions = 26;
constexpr std::size_t kFirstMirrorAction = 14;  // the mirrors' twelve, the last ones, by mirror then way
constexpr std::size_t kMirrorWays = 4;          // left, right, up, down

struct KeyActionInfo {
    std::string_view setting;     // its key's name in the settings file
    std::string_view padSetting;  // its buttons'
    Text title;                   // for the player
    int defaultKey = 0;
    std::uint8_t defaultModifiers = 0;
    int defaultButton = pad::kNone;  // one button alone; most actions have none
};

// The game's own gamepad button to look ahead again in a cab and on the dirt bike, pushing in the left stick: Recenter
// View's by default, so that one press does both. On foot and outside a machine the game uses it for something else, so
// there it does not recenter (StickClick in common/mod_input.h).
constexpr PadCombo kGameRecenter{.button = pad::kLeftStick};

constexpr std::array<KeyActionInfo, kKeyActions> kKeyActionInfo{{
    {.setting = "key_recenter",
     .padSetting = "pad_recenter",
     .title = Text::keyRecenter,
     .defaultKey = key::kF5,
     .defaultButton = kGameRecenter.button},
    {.setting = "key_horizon", .padSetting = "pad_horizon", .title = Text::keyHorizon, .defaultKey = key::kF6},
    {.setting = "key_first_person",
     .padSetting = "pad_first_person",
     .title = Text::keyFirstPerson,
     .defaultKey = key::kF7},
    // Left Ctrl: not one of the game's own keys (its table of them, read from the game, 2026-12-27).
    {.setting = "key_crouch", .padSetting = "pad_crouch", .title = Text::keyCrouch, .defaultKey = key::kLeftCtrl},
    {.setting = "key_smoothing", .padSetting = "pad_smoothing", .title = Text::keySmoothing, .defaultKey = key::kF4},
    // F3: free in the game as far as is known (gameUses), beside the mod's F4 to F7; to be checked in the game.
    {.setting = "key_menu", .padSetting = "pad_menu", .title = Text::keyMenu, .defaultKey = key::kF3},
    // F2: beside the menu's F3, free in the game as far as is known (gameUses), and not in the mod's docs.
    {.setting = "key_performance",
     .padSetting = "pad_performance",
     .title = Text::keyPerformance,
     .defaultKey = key::kF2},
    // F10: the first one free after the mod's F7, as the game has F8 and F9 (gameUses).
    {.setting = "key_switch_vr", .padSetting = "pad_switch_vr", .title = Text::keySwitchVr, .defaultKey = key::kF10},
    {.setting = "key_eyes_ahead",
     .padSetting = "pad_eyes_ahead",
     .title = Text::keyEyesAhead,
     .defaultKey = key::kHome},
    {.setting = "key_eyes_back", .padSetting = "pad_eyes_back", .title = Text::keyEyesBack, .defaultKey = key::kEnd},
    {.setting = "key_eyes_left", .padSetting = "pad_eyes_left", .title = Text::keyEyesLeft, .defaultKey = key::kDelete},
    {.setting = "key_eyes_right",
     .padSetting = "pad_eyes_right",
     .title = Text::keyEyesRight,
     .defaultKey = key::kPageDown},
    {.setting = "key_eyes_up", .padSetting = "pad_eyes_up", .title = Text::keyEyesUp, .defaultKey = key::kPageUp},
    {.setting = "key_eyes_down", .padSetting = "pad_eyes_down", .title = Text::keyEyesDown, .defaultKey = key::kInsert},
    // The arrows with a modifier for each mirror (product owner, 2026-12-23): Ctrl the left one, Shift the one in the
    // middle, Alt the right one. Alone the arrows look around, as in the game.
    {.setting = "key_left_mirror_left",
     .padSetting = "pad_left_mirror_left",
     .title = Text::keyLeftMirrorLeft,
     .defaultKey = key::kLeft,
     .defaultModifiers = modifier::kCtrl},
    {.setting = "key_left_mirror_right",
     .padSetting = "pad_left_mirror_right",
     .title = Text::keyLeftMirrorRight,
     .defaultKey = key::kRight,
     .defaultModifiers = modifier::kCtrl},
    {.setting = "key_left_mirror_up",
     .padSetting = "pad_left_mirror_up",
     .title = Text::keyLeftMirrorUp,
     .defaultKey = key::kUp,
     .defaultModifiers = modifier::kCtrl},
    {.setting = "key_left_mirror_down",
     .padSetting = "pad_left_mirror_down",
     .title = Text::keyLeftMirrorDown,
     .defaultKey = key::kDown,
     .defaultModifiers = modifier::kCtrl},
    {.setting = "key_middle_mirror_left",
     .padSetting = "pad_middle_mirror_left",
     .title = Text::keyMiddleMirrorLeft,
     .defaultKey = key::kLeft,
     .defaultModifiers = modifier::kShift},
    {.setting = "key_middle_mirror_right",
     .padSetting = "pad_middle_mirror_right",
     .title = Text::keyMiddleMirrorRight,
     .defaultKey = key::kRight,
     .defaultModifiers = modifier::kShift},
    {.setting = "key_middle_mirror_up",
     .padSetting = "pad_middle_mirror_up",
     .title = Text::keyMiddleMirrorUp,
     .defaultKey = key::kUp,
     .defaultModifiers = modifier::kShift},
    {.setting = "key_middle_mirror_down",
     .padSetting = "pad_middle_mirror_down",
     .title = Text::keyMiddleMirrorDown,
     .defaultKey = key::kDown,
     .defaultModifiers = modifier::kShift},
    {.setting = "key_right_mirror_left",
     .padSetting = "pad_right_mirror_left",
     .title = Text::keyRightMirrorLeft,
     .defaultKey = key::kLeft,
     .defaultModifiers = modifier::kAlt},
    {.setting = "key_right_mirror_right",
     .padSetting = "pad_right_mirror_right",
     .title = Text::keyRightMirrorRight,
     .defaultKey = key::kRight,
     .defaultModifiers = modifier::kAlt},
    {.setting = "key_right_mirror_up",
     .padSetting = "pad_right_mirror_up",
     .title = Text::keyRightMirrorUp,
     .defaultKey = key::kUp,
     .defaultModifiers = modifier::kAlt},
    {.setting = "key_right_mirror_down",
     .padSetting = "pad_right_mirror_down",
     .title = Text::keyRightMirrorDown,
     .defaultKey = key::kDown,
     .defaultModifiers = modifier::kAlt},
}};

constexpr const KeyActionInfo &infoOf(KeyAction action) {
    return kKeyActionInfo.at(static_cast<std::size_t>(action));
}

// The key combo and the buttons of each action.
struct ModKeys {
    std::array<KeyCombo, kKeyActions> keys{};
    std::array<PadCombo, kKeyActions> pads{};

    constexpr ModKeys() {
        for (std::size_t i = 0; i < kKeyActions; i++) {
            keys.at(i) = {.key = kKeyActionInfo.at(i).defaultKey, .modifiers = kKeyActionInfo.at(i).defaultModifiers};
            pads.at(i).button = kKeyActionInfo.at(i).defaultButton;
        }
    }

    constexpr const KeyCombo &of(KeyAction action) const {
        return keys.at(static_cast<std::size_t>(action));
    }

    constexpr const PadCombo &padOf(KeyAction action) const {
        return pads.at(static_cast<std::size_t>(action));
    }

    constexpr void set(KeyAction action, KeyCombo combo) {
        keys.at(static_cast<std::size_t>(action)) = combo;
    }

    constexpr void set(KeyAction action, PadCombo combo) {
        pads.at(static_cast<std::size_t>(action)) = combo;
    }

    constexpr bool operator==(const ModKeys &) const = default;
};

namespace key_names {

struct Named {
    std::string_view name;
    int code = 0;
};

// The keys besides letters, digits, F1 to F12 and the keypad's digits, by where they are: their names are a US
// keyboard's, but a key is the same key on every layout (the ISO keyboards' extra key beside the left Shift is
// NonUSBackslash, the one beside Enter NonUSHash; Japanese and Korean keys are International and Lang). Escape is
// not one: it cancels the choice. Names never change once released: the settings file keeps them.
constexpr std::array<Named, 69> kOthers{{
    {.name = "Enter", .code = 40},
    {.name = "Backspace", .code = 42},
    {.name = "Tab", .code = 43},
    {.name = "Space", .code = 44},
    {.name = "Minus", .code = 45},
    {.name = "Equals", .code = 46},
    {.name = "LeftBracket", .code = 47},
    {.name = "RightBracket", .code = 48},
    {.name = "Backslash", .code = 49},
    {.name = "NonUSHash", .code = 50},
    {.name = "Semicolon", .code = 51},
    {.name = "Apostrophe", .code = 52},
    {.name = "Grave", .code = 53},
    {.name = "Comma", .code = 54},
    {.name = "Period", .code = 55},
    {.name = "Slash", .code = 56},
    {.name = "CapsLock", .code = 57},
    {.name = "PrintScreen", .code = 70},
    {.name = "ScrollLock", .code = 71},
    {.name = "Pause", .code = 72},
    {.name = "Insert", .code = 73},
    {.name = "Home", .code = 74},
    {.name = "PageUp", .code = 75},
    {.name = "Delete", .code = 76},
    {.name = "End", .code = 77},
    {.name = "PageDown", .code = 78},
    {.name = "Right", .code = 79},
    {.name = "Left", .code = 80},
    {.name = "Down", .code = 81},
    {.name = "Up", .code = 82},
    {.name = "NumLock", .code = 83},
    {.name = "KeypadDivide", .code = 84},
    {.name = "KeypadMultiply", .code = 85},
    {.name = "KeypadMinus", .code = 86},
    {.name = "KeypadPlus", .code = 87},
    {.name = "KeypadEnter", .code = 88},
    {.name = "KeypadPeriod", .code = 99},
    {.name = "NonUSBackslash", .code = 100},
    {.name = "Application", .code = 101},
    {.name = "KeypadEquals", .code = 103},
    {.name = "F13", .code = 104},
    {.name = "F14", .code = 105},
    {.name = "F15", .code = 106},
    {.name = "F16", .code = 107},
    {.name = "F17", .code = 108},
    {.name = "F18", .code = 109},
    {.name = "F19", .code = 110},
    {.name = "F20", .code = 111},
    {.name = "F21", .code = 112},
    {.name = "F22", .code = 113},
    {.name = "F23", .code = 114},
    {.name = "F24", .code = 115},
    {.name = "KeypadComma", .code = 133},
    {.name = "International1", .code = 135},
    {.name = "International2", .code = 136},
    {.name = "International3", .code = 137},
    {.name = "International4", .code = 138},
    {.name = "International5", .code = 139},
    {.name = "Lang1", .code = 144},
    {.name = "Lang2", .code = 145},
    {.name = "Lang3", .code = 146},
    {.name = "Lang4", .code = 147},
    {.name = "Lang5", .code = 148},
    {.name = "LeftCtrl", .code = key::kLeftCtrl},  // the modifiers, as keys of their own
    {.name = "LeftShift", .code = key::kLeftShift},
    {.name = "LeftAlt", .code = key::kLeftAlt},
    {.name = "RightCtrl", .code = key::kRightCtrl},
    {.name = "RightShift", .code = key::kRightShift},
    {.name = "RightAlt", .code = key::kRightAlt},
}};

constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr std::string_view kDigits = "1234567890";  // in the order of their codes
constexpr std::array<std::string_view, 12> kFunctionKeys{"F1", "F2", "F3", "F4",  "F5",  "F6",
                                                         "F7", "F8", "F9", "F10", "F11", "F12"};
constexpr std::array<std::string_view, 10> kKeypadDigits{"Keypad1", "Keypad2", "Keypad3", "Keypad4", "Keypad5",
                                                         "Keypad6", "Keypad7", "Keypad8", "Keypad9", "Keypad0"};

}  // namespace key_names

// The name of a key the mod knows, as the settings file and the launcher write it; empty for any other.
constexpr std::string_view keyName(int code) {
    using namespace key_names;
    if (code >= key::kLetterA && code <= key::kLetterZ) {
        return kLetters.substr(static_cast<std::size_t>(code - key::kLetterA), 1);
    }
    if (code >= key::kDigit1 && code <= key::kDigit0) {
        return kDigits.substr(static_cast<std::size_t>(code - key::kDigit1), 1);
    }
    if (code >= key::kF1 && code <= key::kF12) {
        return kFunctionKeys.at(static_cast<std::size_t>(code - key::kF1));
    }
    if (code >= key::kKeypad1 && code <= key::kKeypad0) {
        return kKeypadDigits.at(static_cast<std::size_t>(code - key::kKeypad1));
    }
    for (const Named &named : kOthers) {
        if (named.code == code) {
            return named.name;
        }
    }
    return {};
}

// The key with this name; nothing for a name the mod does not know.
constexpr std::optional<int> keyCode(std::string_view name) {
    using namespace key_names;
    if (name.empty()) {
        return std::nullopt;
    }
    constexpr int kLastKnown = 255;  // SDL's scancodes of keys that are on keyboards, and more
    for (int code = key::kLetterA; code <= kLastKnown; code++) {
        if (keyName(code) == name) {
            return code;
        }
    }
    return std::nullopt;
}

namespace key_names {

struct NamedModifier {
    std::string_view name;
    std::uint8_t bit = 0;
};

constexpr std::array<NamedModifier, 3> kModifiers{{
    {.name = "Ctrl", .bit = modifier::kCtrl},
    {.name = "Shift", .bit = modifier::kShift},
    {.name = "Alt", .bit = modifier::kAlt},
}};

constexpr char kJoin = '+';  // between the parts of a combo; no key's name has it

}  // namespace key_names

// Such as "Ctrl+Shift+F5"; empty for a key the mod does not know.
inline std::string comboText(const KeyCombo &combo) {
    const std::string_view key = keyName(combo.key);
    if (key.empty()) {
        return {};
    }
    std::string text;
    for (const key_names::NamedModifier &named : key_names::kModifiers) {
        if ((combo.modifiers & named.bit) != 0) {
            text += std::string(named.name) + key_names::kJoin;
        }
    }
    return text + std::string(key);
}

// The combo with this name; nothing for a name the mod does not know.
constexpr std::optional<KeyCombo> keyCombo(std::string_view text) {
    KeyCombo combo;
    for (std::size_t join = text.find(key_names::kJoin); join != std::string_view::npos;
         join = text.find(key_names::kJoin)) {
        const std::string_view part = text.substr(0, join);
        const auto named = std::find_if(key_names::kModifiers.begin(), key_names::kModifiers.end(),
                                        [part](const key_names::NamedModifier &one) { return one.name == part; });
        if (named == key_names::kModifiers.end()) {
            return std::nullopt;
        }
        combo.modifiers = static_cast<std::uint8_t>(combo.modifiers | named->bit);
        text.remove_prefix(join + 1);
    }
    const std::optional<int> key = keyCode(text);
    if (!key) {
        return std::nullopt;
    }
    combo.key = *key;
    return combo;
}

// A key that went down or came up, by where it is, with the modifiers held.
struct KeyStroke {
    int key = 0;
    bool down = false;
    std::uint8_t modifiers = 0;
};

// The combo the player chooses with the keys they press, in the launcher and in the game's menu: a key as it goes
// down, with the modifiers held, and a modifier alone, such as the one to crouch, as it comes up with no other key
// pressed since it went down. Nothing for Escape (it cancels) or a key the mod has no name for.
class KeyChooser {
  public:
    constexpr std::optional<KeyCombo> stroke(const KeyStroke &stroke) {
        constexpr int kEscape = 41;
        const int alone = alone_;
        alone_ = 0;
        const bool isModifier = stroke.key >= key::kLeftCtrl && stroke.key <= key::kRightAlt + 1;  // and Windows' two
        if (stroke.key == kEscape || keyName(stroke.key).empty()) {
            return std::nullopt;
        }
        if (!isModifier) {
            return stroke.down ? std::optional(KeyCombo{.key = stroke.key, .modifiers = stroke.modifiers})
                               : std::nullopt;
        }
        if (stroke.down) {
            alone_ = stroke.key;
            return std::nullopt;
        }
        return alone == stroke.key ? std::optional(KeyCombo{.key = stroke.key}) : std::nullopt;
    }

  private:
    int alone_ = 0;  // the modifier that went down last, with nothing after it; 0: none
};

namespace pad_names {

constexpr std::array<std::string_view, pad::kButtons> kButtonNames{
    "A",        "B",         "X",          "Y",  "View", "" /* the Guide button: Steam's or Windows' */,
    "Menu",     "LeftStick", "RightStick", "LB", "RB",   "DPadUp",
    "DPadDown", "DPadLeft",  "DPadRight",
};

constexpr std::string_view kNone = "none";

}  // namespace pad_names

// The name of a button the mod knows; empty for any other.
constexpr std::string_view padButtonName(int button) {
    return button >= 0 && button < pad::kButtons ? pad_names::kButtonNames.at(static_cast<std::size_t>(button))
                                                 : std::string_view();
}

// Such as "View+DPadUp", or "none".
inline std::string padText(const PadCombo &combo) {
    if (!combo.isSet()) {
        return std::string(pad_names::kNone);
    }
    const std::string button(padButtonName(combo.button));
    return combo.held == pad::kNone ? button : std::string(padButtonName(combo.held)) + key_names::kJoin + button;
}

// The combo with this name, "none" too; nothing for a name the mod does not know, or a button with itself.
constexpr std::optional<PadCombo> padCombo(std::string_view text) {
    if (text == pad_names::kNone) {
        return PadCombo{};
    }
    const auto button = [](std::string_view name) {
        const auto found = std::find(pad_names::kButtonNames.begin(), pad_names::kButtonNames.end(), name);
        return name.empty() || found == pad_names::kButtonNames.end()
                   ? pad::kNone
                   : static_cast<int>(found - pad_names::kButtonNames.begin());
    };
    const std::size_t join = text.find(key_names::kJoin);
    const PadCombo combo{.held = join == std::string_view::npos ? pad::kNone : button(text.substr(0, join)),
                         .button = button(join == std::string_view::npos ? text : text.substr(join + 1))};
    const bool heldKnown = join == std::string_view::npos || combo.held != pad::kNone;
    if (combo.button == pad::kNone || !heldKnown || combo.held == combo.button) {
        return std::nullopt;
    }
    return combo;
}

// Keys the game or Steam use themselves (2026-12-16), with any modifier: F1, F8 (the game's debug dump), F9
// (recording), F12 (Steam's screenshot); and Shift+Tab (Steam's overlay). The launcher warns about them.
constexpr bool gameUses(const KeyCombo &combo) {
    constexpr int kF8 = 65;
    constexpr int kF9 = 66;
    constexpr int kTab = 43;
    const int code = combo.key;
    return code == key::kF1 || code == kF8 || code == kF9 || code == key::kF12 ||
           (code == kTab && combo.modifiers == modifier::kShift);
}

}  // namespace dtvr
