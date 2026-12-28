// controller_button.h - a button the player can give one of the mod's actions, on any controller: a gamepad's, by its
// place, or a button or a hat's direction of any other joystick (a flight stick, a wheel, a button box), by the model
// and the number; and its name in the settings file. Pure code, for the mod, the launcher and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dtvr {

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

// The numbers of a joystick's buttons and of its hats' directions, in one run: SDL's buttons first, then four for each
// hat.
namespace joystick {
constexpr int kButtons = 256;  // the most that SDL's events can number
constexpr int kHats = 4;       // as many as the game reads of a joystick (its code, 2026-12-28)
constexpr int kWays = 4;       // up, right, down, left: the order of SDL_HAT_UP's bits and the next three
constexpr int kNumbers = kButtons + kHats * kWays;

// The number of a hat's direction, both from 0.
constexpr int hatNumber(int hat, int way) {
    return kButtons + hat * kWays + way;
}
}  // namespace joystick

// Which joystick, by its model: USB's numbers of its vendor and product. Two of the same model are not told apart, as
// nothing that lasts from one start of the PC to the next does so for every device: a button of either is that button.
struct JoystickModel {
    std::uint16_t vendor = 0;
    std::uint16_t product = 0;

    constexpr bool operator==(const JoystickModel &) const = default;
};

// A model with its name, as Windows and SDL give it, for the player.
struct JoystickName {
    JoystickModel model;
    std::string name;

    bool operator==(const JoystickName &) const = default;
};

// No button by default.
struct ControllerButton {
    int number = pad::kNone;                  // a gamepad's (pad) or a joystick's (joystick)
    std::optional<JoystickModel> joystick{};  // none: the gamepad's

    constexpr bool isSet() const {
        return number != pad::kNone;
    }

    constexpr bool operator==(const ControllerButton &) const = default;
};

// A button to read in play. held: another is pressed with it, so it counts as it is, also when it was down before the
// mod first read it, as a switch of a flight stick that stays on to give its other buttons a second use.
struct BoundButton {
    ControllerButton button{};
    bool held = false;

    constexpr bool operator==(const BoundButton &) const = default;
};

// The hat a joystick's number is a direction of, from 0; nothing for a button.
constexpr std::optional<int> hatOf(const ControllerButton &button) {
    if (!button.joystick || button.number < joystick::kButtons) {
        return std::nullopt;
    }
    return (button.number - joystick::kButtons) / joystick::kWays;
}

// Which way of its hat (joystick::kWays) a joystick's number is.
constexpr std::size_t wayOf(const ControllerButton &button) {
    return static_cast<std::size_t>((button.number - joystick::kButtons) % joystick::kWays);
}

// Every button of the controllers that is down now.
struct ControllersDown {
    std::uint32_t gamepad = 0;                      // a bit for each of SDL's numbers
    std::span<const ControllerButton> joysticks{};  // of those that were read

    constexpr bool has(const ControllerButton &button) const {
        if (button.joystick) {
            return std::find(joysticks.begin(), joysticks.end(), button) != joysticks.end();
        }
        return button.number >= 0 && button.number < pad::kButtons &&
               (gamepad & (1U << static_cast<unsigned>(button.number))) != 0;
    }
};

namespace pad_names {

constexpr std::array<std::string_view, pad::kButtons> kButtonNames{
    "A",        "B",         "X",          "Y",  "View", "" /* the Guide button: Steam's or Windows' */,
    "Menu",     "LeftStick", "RightStick", "LB", "RB",   "DPadUp",
    "DPadDown", "DPadLeft",  "DPadRight",
};

// A joystick's: "231D:0200/Button5", "231D:0200/Hat1Up". Names never change once released: the settings file keeps
// them.
constexpr std::string_view kButton = "Button";
constexpr std::string_view kHat = "Hat";
constexpr std::array<std::string_view, joystick::kWays> kWays{"Up", "Right", "Down", "Left"};
constexpr char kModelSplit = ':';
constexpr char kModelEnd = '/';
constexpr std::size_t kModelDigits = 4;  // of the vendor, and of the product
constexpr std::string_view kHexDigits = "0123456789ABCDEF";

// The number written with these digits, from 1 to most, without a sign, a space or a 0 before it.
constexpr std::optional<int> countOf(std::string_view text, int most) {
    constexpr int kTen = 10;
    int number = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9') {
            return std::nullopt;
        }
        number = number * kTen + (digit - '0');
        if (number == 0 || number > most) {
            return std::nullopt;
        }
    }
    return number != 0 ? std::optional(number) : std::nullopt;
}

// A vendor or product: four hexadecimal digits, of either case.
constexpr std::optional<std::uint16_t> idOf(std::string_view text) {
    if (text.size() != kModelDigits) {
        return std::nullopt;
    }
    std::size_t number = 0;
    for (const char digit : text) {
        const char upper = digit >= 'a' && digit <= 'f' ? static_cast<char>(digit - 'a' + 'A') : digit;
        const std::size_t value = kHexDigits.find(upper);
        if (value == std::string_view::npos) {
            return std::nullopt;
        }
        number = number * kHexDigits.size() + value;
    }
    return static_cast<std::uint16_t>(number);
}

// The number of a joystick's button or hat direction with this name.
constexpr std::optional<int> joystickNumber(std::string_view name) {
    if (name.starts_with(kButton)) {
        const std::optional<int> button = countOf(name.substr(kButton.size()), joystick::kButtons);
        return button ? std::optional(*button - 1) : std::nullopt;
    }
    if (!name.starts_with(kHat)) {
        return std::nullopt;
    }
    name.remove_prefix(kHat.size());
    for (std::size_t way = 0; way < kWays.size(); way++) {
        if (name.ends_with(kWays.at(way))) {
            const std::optional<int> hat = countOf(name.substr(0, name.size() - kWays.at(way).size()), joystick::kHats);
            return hat ? std::optional(joystick::hatNumber(*hat - 1, static_cast<int>(way))) : std::nullopt;
        }
    }
    return std::nullopt;
}

}  // namespace pad_names

// Such as "231D:0200".
inline std::string modelText(const JoystickModel &model) {
    std::string text;
    for (const std::uint16_t part : {model.vendor, model.product}) {
        if (!text.empty()) {
            text += pad_names::kModelSplit;
        }
        constexpr unsigned kDigitBits = 4;
        for (std::size_t digit = pad_names::kModelDigits; digit > 0; digit--) {
            text += pad_names::kHexDigits.at((static_cast<std::size_t>(part) >> ((digit - 1) * kDigitBits)) %
                                             pad_names::kHexDigits.size());
        }
    }
    return text;
}

// The button's name in the settings file, such as "DPadUp" or "231D:0200/Button5"; empty for none, or one the mod does
// not know. The player's buttons count from 1, SDL's from 0.
inline std::string buttonText(const ControllerButton &button) {
    if (!button.joystick) {
        return button.number >= 0 && button.number < pad::kButtons
                   ? std::string(pad_names::kButtonNames.at(static_cast<std::size_t>(button.number)))
                   : std::string();
    }
    if (button.number < 0 || button.number >= joystick::kNumbers) {
        return {};
    }
    const std::string model = modelText(*button.joystick) + pad_names::kModelEnd;
    if (const std::optional<int> hat = hatOf(button)) {
        return model + std::string(pad_names::kHat) + std::to_string(*hat + 1) +
               std::string(pad_names::kWays.at(wayOf(button)));
    }
    return model + std::string(pad_names::kButton) + std::to_string(button.number + 1);
}

// The button with this name; nothing for a name the mod does not know.
constexpr std::optional<ControllerButton> controllerButton(std::string_view name) {
    using namespace pad_names;
    const std::size_t end = name.find(kModelEnd);
    if (end == std::string_view::npos) {
        const auto found = std::find(kButtonNames.begin(), kButtonNames.end(), name);
        if (name.empty() || found == kButtonNames.end()) {
            return std::nullopt;
        }
        return ControllerButton{.number = static_cast<int>(found - kButtonNames.begin()), .joystick = {}};
    }
    const std::string_view model = name.substr(0, end);
    if (model.size() != 2 * kModelDigits + 1 || model.at(kModelDigits) != kModelSplit) {
        return std::nullopt;
    }
    const std::optional<std::uint16_t> vendor = idOf(model.substr(0, kModelDigits));
    const std::optional<std::uint16_t> product = idOf(model.substr(kModelDigits + 1));
    const std::optional<int> number = joystickNumber(name.substr(end + 1));
    if (!vendor || !product || !number) {
        return std::nullopt;
    }
    return ControllerButton{.number = *number, .joystick = JoystickModel{.vendor = *vendor, .product = *product}};
}

}  // namespace dtvr
