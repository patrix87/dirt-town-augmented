// button_words.h - the controllers' buttons of an action in the player's words: short, for the narrow button that shows
// them, and whole, with the controllers' names, for its tooltip. Pure code, for the settings' tabs and the tests.
#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include "common/controller_button.h"
#include "common/keys.h"
#include "common/texts.h"

namespace dtvr {

// Such as "Button 5", "Btn 5" where it is one of two, "Hat Up", "Hat 2 Up"; a gamepad's by its name in the settings
// file.
inline std::string buttonWords(const Texts &texts, const ControllerButton &button, bool ofTwo) {
    if (!button.joystick) {
        return buttonText(button);
    }
    if (const std::optional<int> hat = hatOf(button)) {
        constexpr std::array<Text, joystick::kWays> kWays{Text::mirrorWayUp, Text::mirrorWayRight, Text::mirrorWayDown,
                                                          Text::mirrorWayLeft};
        const std::string &way = texts.of(kWays.at(wayOf(button)));
        return *hat == 0 ? texts.of(Text::joystickHat, {{.name = "way", .value = way}})
                         : texts.of(Text::joystickHatNumbered, {{.name = "number", .value = std::to_string(*hat + 1)},
                                                                {.name = "way", .value = way}});
    }
    return texts.of(ofTwo ? Text::joystickButtonShort : Text::joystickButton,
                    {{.name = "number", .value = std::to_string(button.number + 1)}});
}

// Such as "Button 5" or "View+Hat Up"; empty for none.
inline std::string comboWords(const Texts &texts, const PadCombo &combo) {
    if (!combo.held.isSet()) {
        return buttonWords(texts, combo.button, false);
    }
    return buttonWords(texts, combo.held, true) + key_names::kJoin + buttonWords(texts, combo.button, true);
}

// A line for each button, with the whole name of its joystick, or the model's numbers while it is not connected; empty
// for a combo of the gamepad's alone, whose names say it all.
inline std::string comboTip(const Texts &texts, const PadCombo &combo, std::span<const JoystickName> connected) {
    std::string tip;
    if (!combo.held.joystick && !combo.button.joystick) {
        return tip;
    }
    for (const ControllerButton &button : {combo.held, combo.button}) {
        if (!button.isSet()) {
            continue;
        }
        const std::string words = buttonWords(texts, button, false);
        tip += tip.empty() ? "" : "\n";
        if (!button.joystick) {
            tip += words;
            continue;
        }
        const auto known = std::find_if(connected.begin(), connected.end(), [&button](const JoystickName &one) {
            return one.model == *button.joystick && !one.name.empty();
        });
        tip += texts.of(
            Text::buttonOf,
            {{.name = "controller", .value = known != connected.end() ? known->name : modelText(*button.joystick)},
             {.name = "button", .value = words}});
    }
    return tip;
}

}  // namespace dtvr
