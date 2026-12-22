// settings.h - what the player can choose, and the text of the file it is kept in: DirtTownVR.ini beside the mod,
// written by the launcher and by the mod.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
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
    // The mod's own smoothing over frames (TAA) in each eye, in the place of the game's FXAA: each picture is mixed
    // with the ones before it, which steadies edges that crawl and flicker while the head moves, as SMAA cannot. One
    // more pass over each picture, on every graphics card.
    taa,
    // NVIDIA's DLAA in each eye, in the place of the game's FXAA: DLSS at the picture's own size, which smooths over
    // frames and so steadies edges that crawl while the head moves. Only on an NVIDIA RTX graphics card; elsewhere
    // the eyes are shown as the game draws them.
    dlaa,
    // NVIDIA's DLSS in each eye: the game draws fewer pixels, two thirds of each side (Quality), 58 % (Balanced) or
    // half (Performance), and DLSS makes the picture of the full size of them, smoothed over frames as with DLAA.
    // Less work for the graphics card than the full size. Only on an NVIDIA RTX graphics card. The detail of the
    // game's textures is set for it once, as the game makes its samplers: with another choice at the start, the key
    // gets to DLSS with the textures a little softer.
    dlssQuality,
    dlssBalanced,
    dlssPerformance,
    // DLSS of the mod's own size, 0.77 of each side, NVIDIA's "Ultra Quality": sharper than Quality and its thin
    // things lost less, for less saved (product owner, 2026-12-21: "maybe a DLSS Ultra would work, at 0.75 or 0.8").
    dlssUltra,
};

// Whether the game draws fewer pixels with this choice, which DLSS enlarges.
constexpr bool isDlss(Smoothing smoothing) {
    return smoothing == Smoothing::dlssQuality || smoothing == Smoothing::dlssBalanced ||
           smoothing == Smoothing::dlssPerformance || smoothing == Smoothing::dlssUltra;
}

// The smoothing the key for it switches to: from off to SMAA, to the mod's TAA where it works, to DLAA and then every
// DLSS, from the sharpest (Ultra Quality) to the fastest (Performance), where the graphics card has it, and back to
// off; with the debug setting, the view of SMAA's edges comes after SMAA (product owner, 2026-12-22: F4 went to one
// DLSS).
constexpr Smoothing nextSmoothing(Smoothing now, bool debug, bool taaWorks, bool dlaaWorks) {
    if (now == Smoothing::off) {
        return Smoothing::smaa;
    }
    if (now == Smoothing::smaa && debug) {
        return Smoothing::edges;
    }
    if ((now == Smoothing::smaa || now == Smoothing::edges) && taaWorks) {
        return Smoothing::taa;
    }
    if (now == Smoothing::smaa || now == Smoothing::edges || now == Smoothing::taa) {
        return dlaaWorks ? Smoothing::dlaa : Smoothing::off;
    }
    if (!dlaaWorks) {
        return Smoothing::off;
    }
    switch (now) {
        case Smoothing::dlaa:
            return Smoothing::dlssUltra;
        case Smoothing::dlssUltra:
            return Smoothing::dlssQuality;
        case Smoothing::dlssQuality:
            return Smoothing::dlssBalanced;
        case Smoothing::dlssBalanced:
            return Smoothing::dlssPerformance;
        default:
            return Smoothing::off;
    }
}

// Where a type of the game's outlines goes in each eye's picture.
enum class OutlinePlace : std::uint8_t {
    around,  // as the game: on the pixels around a marked thing; the ink also on both sides of every other edge
    onEdge,  // on the pixels of the thing itself, the nearer one at an edge: a thin stick is a whole line
};

// Percent of the game's outline width on a monitor (OutlineType::percent).
constexpr int kLeastOutline = 0;     // none of that type
constexpr int kDefaultOutline = 80;  // the outside tester's best (2026-12-21): from 90 % grade sticks break up
constexpr int kMostOutline = 100;

// Millimetres of a line of real size, on the thing it belongs to (OutlineType::millimetres). The most fits the five
// bits the mod's outline shader has for it (src/stereo/outline_choices.h).
constexpr int kLeastOutlineMm = 0;     // none of that type
constexpr int kDefaultOutlineMm = 10;  // a centimetre: the product owner's example (2026-12-22)
constexpr int kMostOutlineMm = 30;

// One type of the game's outlines in the eyes, as the player sets it. The mod hands the game a copy of its outline
// shader that draws them so (src/stereo/outline.hlsl), once, as the game makes its shaders.
struct OutlineType {
    // Percent of the game's width on a monitor, the eye's taller view taken into account, in whole pixels, at least
    // one (src/stereo/outline_choices.h); 0: none of this type.
    int percent = kDefaultOutline;
    OutlinePlace place = OutlinePlace::around;
    // Of real size: as wide as millimetres on the thing would be, wider close up and thinner far away, in the place of
    // the percent; 0 millimetres: none of this type.
    bool realSize = false;
    int millimetres = kDefaultOutlineMm;

    bool operator==(const OutlineType &) const = default;
};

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
    // The three types of the game's outlines: the black ink, the dark lines along the edges of everything and
    // around grade sticks; the white edge of what the player is about to use; the game's two coloured highlights.
    OutlineType outlineInk{};
    OutlineType outlineWhite{};
    OutlineType outlineColour{};
    // Anisotropic filtering, 16 times, on the game's textures: sharp at a slant, as the ground ahead is. Set once as
    // the game makes its samplers; a little graphics card time.
    bool anisotropic = true;
    std::string language{};  // the launcher's, by its file in lang such as "fr"; empty: Windows' own language
    ModKeys keys{};          // the mod's keys
    EyeOffsets eyes{};       // where the player has moved the view in each cab
};

constexpr int kLeastResolution = 40;  // percent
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

// Each type of outline: its width, where it goes, whether it has a real size and that size. The ink's are the oldest.
struct OutlineNames {
    std::string_view width;
    std::string_view place;
    std::string_view realSize;
    std::string_view millimetres;
};

constexpr OutlineNames kOutlineInk{
    .width = "outline_width", .place = "outline_ink", .realSize = "outline_ink_real", .millimetres = "outline_ink_mm"};
constexpr OutlineNames kOutlineWhite{.width = "outline_white_width",
                                     .place = "outline_white",
                                     .realSize = "outline_white_real",
                                     .millimetres = "outline_white_mm"};
constexpr OutlineNames kOutlineColour{.width = "outline_colour_width",
                                      .place = "outline_colour",
                                      .realSize = "outline_colour_real",
                                      .millimetres = "outline_colour_mm"};
constexpr std::string_view kAround = "around";
constexpr std::string_view kOnEdge = "edge";
constexpr std::string_view kAnisotropic = "anisotropic";
constexpr std::string_view kSmoothing = "smoothing";
constexpr std::string_view kSmaa = "smaa";
constexpr std::string_view kEdges = "edges";
constexpr std::string_view kTaa = "taa";
constexpr std::string_view kDlaa = "dlaa";
constexpr std::string_view kDlssUltra = "dlss_ultra";
constexpr std::string_view kDlssQuality = "dlss_quality";
constexpr std::string_view kDlssBalanced = "dlss_balanced";
constexpr std::string_view kDlssPerformance = "dlss_performance";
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

// Each way of smoothing, by its name in the settings file.
constexpr std::array<std::pair<std::string_view, Smoothing>, 9> kSmoothings{
    {{kOff, Smoothing::off},
     {kSmaa, Smoothing::smaa},
     {kEdges, Smoothing::edges},
     {kTaa, Smoothing::taa},
     {kDlaa, Smoothing::dlaa},
     {kDlssUltra, Smoothing::dlssUltra},
     {kDlssQuality, Smoothing::dlssQuality},
     {kDlssBalanced, Smoothing::dlssBalanced},
     {kDlssPerformance, Smoothing::dlssPerformance}}};

// One of those names; anything else keeps what it had.
inline void readSmoothing(std::string_view value, Smoothing &setting) {
    for (const auto &[name, smoothing] : kSmoothings) {
        if (value == name) {
            setting = smoothing;
        }
    }
}

constexpr std::string_view smoothingText(Smoothing setting) {
    for (const auto &[name, smoothing] : kSmoothings) {
        if (setting == smoothing) {
            return name;
        }
    }
    return kOff;
}

constexpr std::string_view outlinePlaceText(OutlinePlace place) {
    return place == OutlinePlace::onEdge ? kOnEdge : kAround;
}

inline std::string outlineText(const OutlineNames &names, const OutlineType &outline) {
    return std::string(names.width) + " = " + std::to_string(outline.percent) + "\n" + std::string(names.place) +
           " = " + std::string(outlinePlaceText(outline.place)) + "\n" + std::string(names.realSize) + " = " +
           std::string(outline.realSize ? kOn : kOff) + "\n" + std::string(names.millimetres) + " = " +
           std::to_string(outline.millimetres) + "\n";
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

// One type of outline. Its place is "around" or "edge"; anything else keeps what it had, but "off", which was a
// choice for the ink until sprint 15: the width of 0 is what it was, so a file that says it gives that (the file has
// the width before the place). Whether the name was one of the type's.
inline bool readOutline(const OutlineNames &names, std::string_view name, std::string_view value,
                        OutlineType &outline) {
    if (name == names.width) {
        readNumber(value, kLeastOutline, kMostOutline, outline.percent);
    } else if (name == names.place) {
        if (value == kAround || value == kOnEdge) {
            outline.place = value == kOnEdge ? OutlinePlace::onEdge : OutlinePlace::around;
        } else if (value == kOff) {
            outline.percent = 0;
        }
    } else if (name == names.realSize) {
        readSwitch(value, outline.realSize);
    } else if (name == names.millimetres) {
        readNumber(value, kLeastOutlineMm, kMostOutlineMm, outline.millimetres);
    } else {
        return false;
    }
    return true;
}

// The settings of the eyes' picture. Whether the name was one of them.
inline bool readPicture(std::string_view name, std::string_view value, Settings &settings) {
    if (name == kLensMask) {
        readSwitch(value, settings.lensMask);
    } else if (name == kSmoothing) {
        readSmoothing(value, settings.smoothing);
    } else if (readOutline(kOutlineInk, name, value, settings.outlineInk) ||
               readOutline(kOutlineWhite, name, value, settings.outlineWhite) ||
               readOutline(kOutlineColour, name, value, settings.outlineColour)) {
        return true;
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
           settings_text::outlineText(settings_text::kOutlineInk, settings.outlineInk) +
           settings_text::outlineText(settings_text::kOutlineWhite, settings.outlineWhite) +
           settings_text::outlineText(settings_text::kOutlineColour, settings.outlineColour) +
           line(settings_text::kAnisotropic, settings.anisotropic) +
           text(settings_text::kSmoothing, std::string(settings_text::smoothingText(settings.smoothing))) +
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
