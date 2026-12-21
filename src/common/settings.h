// settings.h - what the player can choose, and the text of the file it is kept in: DirtTownVR.ini beside the mod,
// written by the launcher and by the mod.
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include "common/eye_offsets.h"
#include "common/keys.h"
#include "common/text_file.h"

namespace dtvr {

constexpr const char *kSettingsFile = "DirtTownVR.ini";

#ifdef NDEBUG
constexpr bool kDebugBuild = false;
#else
constexpr bool kDebugBuild = true;
#endif

// How the edges in each eye's picture are smoothed by the mod.
enum class Smoothing : std::uint8_t {
    off,   // as the game draws them, with its own FXAA from its Medium graphics settings
    smaa,  // SMAA 1x in each eye, in the place of the game's FXAA: three more passes over each picture
    // The same, but each eye shows what SMAA found in the place of what it makes of it: the picture dimmed, with the
    // edges and the pixels it would mix in colours. To see in the headset whether the smoothing finds the edges:
    // only with the debug setting, and SMAA without it.
    edges,
};

// The smoothing the key for it switches to. It switches between off and SMAA; with the debug setting, the view of
// SMAA's edges comes after SMAA.
constexpr Smoothing nextSmoothing(Smoothing now, bool debug) {
    if (now == Smoothing::off) {
        return Smoothing::smaa;
    }
    return now == Smoothing::smaa && debug ? Smoothing::edges : Smoothing::off;
}

// Percent of the game's outline width on a monitor (Settings::outlinePercent).
constexpr int kLeastOutline = 33;
constexpr int kMostOutline = 100;

struct Settings {
    bool levelHorizon = false;  // the view does not lean with the machine or the ground
    bool seatTravel = false;    // the driver's seat bounces, as in the game
    bool mouseLook = true;      // the mouse and the gamepad turn the view in a cab
    bool hideDriver = true;     // in the view of the cab
    bool firstPerson = true;    // on foot, and in a machine from the start
    char viewKey = 'C';         // the game's key to change the view, to get into the cab view
    int resolution = 100;       // percent of the pixels the headset asks for
    // The log also tells where each frame's time goes and what the searches saw, at a small cost in every frame; for
    // finding out why, not for playing. On in debug builds.
    bool debug = kDebugBuild;
    bool lookUpOnFoot = false;       // the mouse and the stick also tilt the view up and down in first person on foot
    bool launcherStaysOpen = false;  // the launcher waits while the game runs, and comes back when it closes
    // The player's dominant eye: the game's window shows it, and aiming on foot comes from it. OpenXR cannot tell
    // it; most players' is the right one.
    bool rightEyeDominant = true;
    // In first person on foot the game's tools aim where the player looks, from the dominant eye, instead of from the
    // game's camera behind the walker. Off until it is tested in a headset.
    bool aimFromEye = false;
    // In first person on foot the walker walks where the player's head looks, seen from above, instead of where the
    // game's camera does; the mouse and the stick still turn both. Off until it is tested in a headset.
    bool walkWhereYouLook = false;
    // What the lenses never show is not drawn in the headset's pictures, which saves the graphics card time; the
    // monitor shows it black.
    bool lensMask = true;
    Smoothing smoothing = Smoothing::off;  // heavy for the graphics card, so the player's choice
    // The game's outlines in the eyes, percent of their width on a monitor, the eye's taller view taken into account.
    // A third keeps thin pickets outlined instead of lined (src/stereo/eye_camera.cpp); wider lines flicker less while
    // the head moves, as 1 pixel does on vehicles (product owner's test, 2026-12-21).
    int outlinePercent = kLeastOutline;
    // Anisotropic filtering, 16 times, on the game's textures: sharp at a slant, as the ground ahead is. Set once as
    // the game makes its samplers; a little graphics card time.
    bool anisotropic = true;
    // The refresh rate the headset last ran at, hertz, written by the mod; 0 before. The launcher suggests 90 Hz above
    // kSmoothRefresh, as the game moves its world 60 times a second.
    int headsetHz = 0;
    std::string language{};  // the launcher's, by its file in lang such as "fr"; empty: Windows' own language
    ModKeys keys{};          // the mod's keys
    EyeOffsets eyes{};       // where the player has moved the view in each cab
};

constexpr int kLeastResolution = 40;  // percent
// Hertz. Above it, digging is not smooth: the game's 60 steps of its world a second take up to 8.6 ms of a frame while
// digging (sprint 12's session on an RTX 4090), more than a frame at 120 Hz (8.3 ms), less than one at 90 Hz (11.1 ms).
constexpr int kSmoothRefresh = 100;
constexpr int kMostRefresh = 1000;
constexpr int kMostResolution = 150;

// One side of a picture that has this share of the pixels, for the side of the whole one. Even, as video hardware and
// half size images like it.
inline std::uint32_t sideAt(int percent, std::uint32_t side) {
    constexpr double kWhole = 100.0;
    const double exact = side * std::sqrt(std::clamp(percent, kLeastResolution, kMostResolution) / kWhole);
    return std::max(static_cast<std::uint32_t>(std::lround(exact * 0.5)) * 2U, 2U);
}

namespace settings_text {

constexpr std::string_view kLevelHorizon = "level_horizon";
constexpr std::string_view kSeatTravel = "seat_travel";
constexpr std::string_view kMouseLook = "mouse_look";
constexpr std::string_view kHideDriver = "hide_driver";
constexpr std::string_view kLensMask = "lens_mask";
constexpr std::string_view kOutlineWidth = "outline_width";
constexpr std::string_view kAnisotropic = "anisotropic";
constexpr std::string_view kSmoothing = "smoothing";
constexpr std::string_view kSmaa = "smaa";
constexpr std::string_view kEdges = "edges";
constexpr std::string_view kHeadsetHz = "headset_hz";
constexpr std::string_view kFirstPerson = "first_person";
constexpr std::string_view kViewKey = "view_key";
constexpr std::string_view kResolution = "resolution";
constexpr std::string_view kDebug = "debug";
constexpr std::string_view kLookUpOnFoot = "look_up_on_foot";
constexpr std::string_view kLauncherStaysOpen = "launcher_stays_open";
constexpr std::string_view kDominantEye = "dominant_eye";
constexpr std::string_view kAimFromEye = "aim_from_eye";
constexpr std::string_view kWalkWhereYouLook = "walk_where_you_look";
constexpr std::string_view kRight = "right";
constexpr std::string_view kLeft = "left";
constexpr std::string_view kLanguage = "language";
constexpr std::string_view kAuto = "auto";  // the language: Windows' own
constexpr std::string_view kOn = "on";
constexpr std::string_view kOff = "off";

inline std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t begin = text.find_first_not_of(kBlank);
    return begin == std::string_view::npos ? std::string_view()
                                           : text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
}

inline void readSwitch(std::string_view value, bool &setting) {
    if (value == kOn || value == kOff) {
        setting = value == kOn;
    }
}

// One of the mod's key combos or gamepad buttons, by its name; a name the mod does not know keeps what it had.
inline void readModKey(std::string_view name, std::string_view value, ModKeys &keys) {
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        if (kKeyActionInfo.at(i).setting == name) {
            if (const std::optional<KeyCombo> combo = keyCombo(value)) {
                keys.set(action, *combo);
            }
        } else if (kKeyActionInfo.at(i).padSetting == name) {
            if (const std::optional<PadCombo> combo = padCombo(value)) {
                keys.set(action, *combo);
            }
        }
    }
}

inline std::string modKeysText(const ModKeys &keys) {
    std::string text;
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        text += std::string(kKeyActionInfo.at(i).setting) + " = " + comboText(keys.of(action)) + "\n" +
                std::string(kKeyActionInfo.at(i).padSetting) + " = " + padText(keys.padOf(action)) + "\n";
    }
    return text;
}

// "off", "smaa" or "edges"; anything else keeps what it had.
inline void readSmoothing(std::string_view value, Smoothing &setting) {
    if (value == kOff || value == kSmaa) {
        setting = value == kSmaa ? Smoothing::smaa : Smoothing::off;
    } else if (value == kEdges) {
        setting = Smoothing::edges;
    }
}

constexpr std::string_view smoothingText(Smoothing setting) {
    if (setting == Smoothing::off) {
        return kOff;
    }
    return setting == Smoothing::smaa ? kSmaa : kEdges;
}

// A language file's name, such as "fr" or "pt-BR"; "auto" for Windows' own language.
inline void readLanguage(std::string_view value, std::string &setting) {
    constexpr std::size_t kLongest = 16;  // longer than any language's code
    const bool isCode = !value.empty() && value.size() <= kLongest && std::ranges::all_of(value, [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || letter == '-';
    });
    if (value == kAuto) {
        setting.clear();
    } else if (isCode) {
        setting = value;
    }
}

// A letter or a digit: their codes are those of their keys in Windows.
inline void readKey(std::string_view value, char &setting) {
    const bool isKey =
        value.size() == 1 && ((value[0] >= 'A' && value[0] <= 'Z') || (value[0] >= '0' && value[0] <= '9'));
    if (isKey) {
        setting = value[0];
    }
}

inline void readNumber(std::string_view value, int least, int most, int &setting) {
    int number = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    if (error == std::errc() && end == value.data() + value.size()) {
        setting = std::clamp(number, least, most);
    }
}

// The settings of the eyes' picture. Whether the name was one of them.
inline bool readPicture(std::string_view name, std::string_view value, Settings &settings) {
    if (name == kLensMask) {
        readSwitch(value, settings.lensMask);
    } else if (name == kSmoothing) {
        readSmoothing(value, settings.smoothing);
    } else if (name == kOutlineWidth) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlinePercent);
    } else if (name == kAnisotropic) {
        readSwitch(value, settings.anisotropic);
    } else {
        return false;
    }
    return true;
}

// The switches of first person on foot. Whether the name was one of them.
inline bool readOnFoot(std::string_view name, std::string_view value, Settings &settings) {
    if (name == kLookUpOnFoot) {
        readSwitch(value, settings.lookUpOnFoot);
    } else if (name == kAimFromEye) {
        readSwitch(value, settings.aimFromEye);
    } else if (name == kWalkWhereYouLook) {
        readSwitch(value, settings.walkWhereYouLook);
    } else {
        return false;
    }
    return true;
}

}  // namespace settings_text

// Lines of "name = on", "name = off" or "name = 100". What is missing or cannot be read keeps its default.
inline Settings parseSettings(const std::string &text) {
    Settings settings;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string_view name = settings_text::trimmed(std::string_view(line).substr(0, equals));
        const std::string_view value = settings_text::trimmed(std::string_view(line).substr(equals + 1));
        if (settings.eyes.read(name, value) || settings_text::readOnFoot(name, value, settings)) {
            continue;
        }
        if (name == settings_text::kLevelHorizon) {
            settings_text::readSwitch(value, settings.levelHorizon);
        } else if (name == settings_text::kSeatTravel) {
            settings_text::readSwitch(value, settings.seatTravel);
        } else if (name == settings_text::kMouseLook) {
            settings_text::readSwitch(value, settings.mouseLook);
        } else if (name == settings_text::kHideDriver) {
            settings_text::readSwitch(value, settings.hideDriver);
        } else if (settings_text::readPicture(name, value, settings)) {
            continue;
        } else if (name == settings_text::kFirstPerson) {
            settings_text::readSwitch(value, settings.firstPerson);
        } else if (name == settings_text::kViewKey) {
            settings_text::readKey(value, settings.viewKey);
        } else if (name == settings_text::kHeadsetHz) {
            settings_text::readNumber(value, 0, kMostRefresh, settings.headsetHz);
        } else if (name == settings_text::kResolution) {
            settings_text::readNumber(value, kLeastResolution, kMostResolution, settings.resolution);
        } else if (name == settings_text::kDebug) {
            settings_text::readSwitch(value, settings.debug);
        } else if (name == settings_text::kLauncherStaysOpen) {
            settings_text::readSwitch(value, settings.launcherStaysOpen);
        } else if (name == settings_text::kDominantEye &&
                   (value == settings_text::kRight || value == settings_text::kLeft)) {
            settings.rightEyeDominant = value == settings_text::kRight;
        } else if (name == settings_text::kLanguage) {
            settings_text::readLanguage(value, settings.language);
        } else {
            settings_text::readModKey(name, value, settings.keys);
        }
    }
    return settings;
}

inline std::string formatSettings(const Settings &settings) {
    const auto line = [](std::string_view name, bool value) {
        return std::string(name) + " = " + std::string(value ? settings_text::kOn : settings_text::kOff) + "\n";
    };
    const auto text = [](std::string_view name, const std::string &value) {
        return std::string(name) + " = " + value + "\n";
    };
    return line(settings_text::kLevelHorizon, settings.levelHorizon) +
           line(settings_text::kSeatTravel, settings.seatTravel) + line(settings_text::kMouseLook, settings.mouseLook) +
           line(settings_text::kHideDriver, settings.hideDriver) +
           line(settings_text::kFirstPerson, settings.firstPerson) +
           text(settings_text::kViewKey, std::string(1, settings.viewKey)) +
           text(settings_text::kResolution, std::to_string(settings.resolution)) +
           line(settings_text::kDebug, settings.debug) + line(settings_text::kLookUpOnFoot, settings.lookUpOnFoot) +
           line(settings_text::kLauncherStaysOpen, settings.launcherStaysOpen) +
           line(settings_text::kLensMask, settings.lensMask) +
           text(settings_text::kOutlineWidth, std::to_string(settings.outlinePercent)) +
           line(settings_text::kAnisotropic, settings.anisotropic) +
           text(settings_text::kSmoothing, std::string(settings_text::smoothingText(settings.smoothing))) +
           text(settings_text::kHeadsetHz, std::to_string(settings.headsetHz)) +
           text(settings_text::kDominantEye,
                std::string(settings.rightEyeDominant ? settings_text::kRight : settings_text::kLeft)) +
           line(settings_text::kAimFromEye, settings.aimFromEye) +
           line(settings_text::kWalkWhereYouLook, settings.walkWhereYouLook) +
           text(settings_text::kLanguage,
                settings.language.empty() ? std::string(settings_text::kAuto) : settings.language) +
           settings_text::modKeysText(settings.keys) + settings.eyes.text();
}

// The defaults when there is no file yet.
inline Settings loadSettings(const std::filesystem::path &file) {
    return parseSettings(readText(file).value_or(std::string()));
}

// Whether the file could be written.
inline bool saveSettings(const std::filesystem::path &file, const Settings &settings) {
    std::ofstream stream(file, std::ios::binary);
    stream << formatSettings(settings);
    stream.close();
    return !stream.fail();
}

}  // namespace dtvr
