// keys.h - the mod's keys: what each does, its key, and the keys' names in the settings file.
// A key is its USB HID usage, which SDL's scancodes are (SDL_scancode.h): the same on every keyboard layout, as the mod
// reads where a key is, not what it types. Pure code, for the mod, the launcher and the tests.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace dtvr {

// USB HID usages of the keys the mod knows (SDL_scancode.h). Letters and digits are in runs.
namespace key {
constexpr int kLetterA = 4;
constexpr int kLetterZ = 29;
constexpr int kDigit1 = 30;
constexpr int kDigit0 = 39;
constexpr int kF1 = 58;
constexpr int kF12 = 69;
constexpr int kKeypad1 = 89;
constexpr int kKeypad0 = 98;
constexpr int kF5 = 62;
constexpr int kF6 = 63;
constexpr int kF7 = 64;
constexpr int kInsert = 73;
constexpr int kHome = 74;
constexpr int kPageUp = 75;
constexpr int kDelete = 76;
constexpr int kEnd = 77;
constexpr int kPageDown = 78;
}  // namespace key

// What the mod's keys do; their order is the launcher's.
enum class KeyAction : std::uint8_t {
    recenter,     // pressed: the view ahead again; held for a second in a cab: the eyes back at their place
    horizon,      // the level horizon on or off
    firstPerson,  // first person on foot on or off
    eyesAhead,    // the six that move the eyes in a cab, or on foot
    eyesBack,
    eyesLeft,
    eyesRight,
    eyesUp,
    eyesDown,
};
constexpr std::size_t kKeyActions = 9;

struct KeyActionInfo {
    std::string_view setting;  // its name in the settings file
    std::string_view title;    // for the player
    int defaultKey = 0;
};

constexpr std::array<KeyActionInfo, kKeyActions> kKeyActionInfo{{
    {.setting = "key_recenter", .title = "Recenter (Hold to reset head offset)", .defaultKey = key::kF5},
    {.setting = "key_horizon", .title = "Horizon Lock Toggle", .defaultKey = key::kF6},
    {.setting = "key_first_person", .title = "First Person Toggle", .defaultKey = key::kF7},
    {.setting = "key_eyes_ahead", .title = "Offset head forward", .defaultKey = key::kHome},
    {.setting = "key_eyes_back", .title = "Offset head back", .defaultKey = key::kEnd},
    {.setting = "key_eyes_left", .title = "Offset head left", .defaultKey = key::kDelete},
    {.setting = "key_eyes_right", .title = "Offset head right", .defaultKey = key::kPageDown},
    {.setting = "key_eyes_up", .title = "Offset head up", .defaultKey = key::kPageUp},
    {.setting = "key_eyes_down", .title = "Offset head down", .defaultKey = key::kInsert},
}};

constexpr const KeyActionInfo &infoOf(KeyAction action) {
    return kKeyActionInfo.at(static_cast<std::size_t>(action));
}

// The key of each action.
struct ModKeys {
    std::array<int, kKeyActions> keys{};

    constexpr ModKeys() {
        for (std::size_t i = 0; i < kKeyActions; i++) {
            keys.at(i) = kKeyActionInfo.at(i).defaultKey;
        }
    }

    constexpr int of(KeyAction action) const {
        return keys.at(static_cast<std::size_t>(action));
    }

    constexpr void set(KeyAction action, int code) {
        keys.at(static_cast<std::size_t>(action)) = code;
    }
};

namespace key_names {

struct Named {
    std::string_view name;
    int code = 0;
};

// The keys besides letters, digits, F1 to F12 and the keypad's digits.
constexpr std::array<Named, 22> kOthers{{
    {.name = "Enter", .code = 40},          {.name = "Backspace", .code = 42},   {.name = "Tab", .code = 43},
    {.name = "Space", .code = 44},          {.name = "PrintScreen", .code = 70}, {.name = "ScrollLock", .code = 71},
    {.name = "Pause", .code = 72},          {.name = "Insert", .code = 73},      {.name = "Home", .code = 74},
    {.name = "PageUp", .code = 75},         {.name = "Delete", .code = 76},      {.name = "End", .code = 77},
    {.name = "PageDown", .code = 78},       {.name = "Right", .code = 79},       {.name = "Left", .code = 80},
    {.name = "Down", .code = 81},           {.name = "Up", .code = 82},          {.name = "KeypadDivide", .code = 84},
    {.name = "KeypadMultiply", .code = 85}, {.name = "KeypadMinus", .code = 86}, {.name = "KeypadPlus", .code = 87},
    {.name = "KeypadEnter", .code = 88},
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
    constexpr int kLastKnown = 99;  // the keypad's last key
    for (int code = key::kLetterA; code <= kLastKnown; code++) {
        if (keyName(code) == name) {
            return code;
        }
    }
    return std::nullopt;
}

// Keys the game or Steam use themselves (2026-12-16): F1, F8 (the game's debug dump), F9 (recording), F12 (Steam's
// screenshot). The launcher warns about them.
constexpr bool gameUses(int code) {
    constexpr int kF8 = 65;
    constexpr int kF9 = 66;
    return code == key::kF1 || code == kF8 || code == kF9 || code == key::kF12;
}

}  // namespace dtvr
