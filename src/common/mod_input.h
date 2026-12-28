// mod_input.h - which of the mod's actions the player is holding down, from the keyboard and the controllers, and which
// buttons the game must not see. Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#include "common/keys.h"

namespace dtvr {

// The keyboard and the controllers in this frame.
struct InputState {
    const bool *keys = nullptr;  // SDL's keyboard state, by scancode; nullptr: none
    ControllersDown buttons{};
    bool stickClicked = false;  // the game's own button to look ahead counts for the mod in this frame (StickClick)
};

// The actions held down, a bit for each.
struct ActionsDown {
    std::uint32_t bits = 0;

    constexpr bool has(KeyAction action) const {
        return (bits & (1U << static_cast<unsigned>(action))) != 0;
    }
};

namespace mod_input {

// The bit of a gamepad button the mod knows; none for pad::kNone, or a number outside SDL's buttons.
constexpr std::uint32_t bit(int button) {
    return button >= 0 && button < pad::kButtons ? 1U << static_cast<unsigned>(button) : 0U;
}

inline std::uint8_t modifiersDown(const bool *keys) {
    std::uint8_t down = 0;
    if (keys[key::kLeftCtrl] || keys[key::kRightCtrl]) {
        down = static_cast<std::uint8_t>(down | modifier::kCtrl);
    }
    if (keys[key::kLeftShift] || keys[key::kRightShift]) {
        down = static_cast<std::uint8_t>(down | modifier::kShift);
    }
    if (keys[key::kLeftAlt] || keys[key::kRightAlt]) {
        down = static_cast<std::uint8_t>(down | modifier::kAlt);
    }
    return down;
}

// The key is down with at least the combo's modifiers, and no other action's combo of that key fits better: so Shift,
// held to run, does not stop F6, but Ctrl+F5 does not recenter when it has an action of its own.
inline bool keyDown(const ModKeys &keys, const KeyCombo &combo, const bool *state, std::uint8_t modifiers) {
    const auto fits = [modifiers](const KeyCombo &one) {
        return (static_cast<unsigned>(one.modifiers) & ~static_cast<unsigned>(modifiers)) == 0U;
    };
    if (!state[combo.key] || !fits(combo)) {
        return false;
    }
    for (const KeyCombo &other : keys.keys) {
        if (other.key == combo.key && fits(other) && std::popcount(other.modifiers) > std::popcount(combo.modifiers)) {
            return false;
        }
    }
    return true;
}

// The same with buttons: a button alone does nothing while another action holds the button it is pressed with.
inline bool padDown(const ModKeys &keys, const PadCombo &combo, const ControllersDown &buttons) {
    const auto down = [&buttons](const PadCombo &one) {
        return buttons.has(one.button) && (!one.held.isSet() || buttons.has(one.held));
    };
    if (!down(combo)) {
        return false;
    }
    for (const PadCombo &other : keys.pads) {
        if (!combo.held.isSet() && other.button == combo.button && other.held.isSet() && down(other)) {
            return false;
        }
    }
    return true;
}

}  // namespace mod_input

// When the game's own button to look ahead, the left stick pushed in, recenters the mod's view too: in the one frame it
// goes in, and only where the game looks ahead with it (StereoView::stickLooksAhead). Held, it does nothing more,
// unlike the key: a stick is easily held in by accident, and would lose the player's camera offset. Pushed in
// elsewhere, it does not count on getting into a cab either.
class StickClick {
  public:
    // Once a frame. buttons: the gamepad's that are down, a bit for each.
    constexpr bool clicked(std::uint32_t buttons, bool looksAhead) {
        const bool down = (buttons & mod_input::bit(kGameRecenter.button.number)) != 0;
        return !std::exchange(wasDown_, down) && down && looksAhead;
    }

  private:
    bool wasDown_ = false;
};

inline ActionsDown actionsDown(const ModKeys &keys, const InputState &input) {
    const std::uint8_t modifiers = input.keys != nullptr ? mod_input::modifiersDown(input.keys) : 0;
    ActionsDown down;
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const bool key = input.keys != nullptr && mod_input::keyDown(keys, keys.keys.at(i), input.keys, modifiers);
        const PadCombo &combo = keys.pads.at(i);
        const bool gamesOwn = static_cast<KeyAction>(i) == KeyAction::recenter && combo == kGameRecenter;
        if (key || (mod_input::padDown(keys, combo, input.buttons) && (!gamesOwn || input.stickClicked))) {
            down.bits |= 1U << i;
        }
    }
    return down;
}

// Every gamepad button of the player's combos, to read each frame; none: no gamepad is read.
inline std::uint32_t padButtonsUsed(const ModKeys &keys) {
    std::uint32_t used = 0;
    for (const PadCombo &combo : keys.pads) {
        for (const ControllerButton &button : {combo.held, combo.button}) {
            used |= button.joystick ? 0U : mod_input::bit(button.number);
        }
    }
    return used;
}

// The same for the joysticks', each once; none: no joystick is opened nor read.
inline std::vector<BoundButton> joystickButtonsUsed(const ModKeys &keys) {
    std::vector<BoundButton> used;
    const auto use = [&used](const ControllerButton &button, bool held) {
        if (!button.joystick) {
            return;
        }
        const auto known =
            std::find_if(used.begin(), used.end(), [&button](const BoundButton &one) { return one.button == button; });
        if (known == used.end()) {
            used.push_back({.button = button, .held = held});
        } else {
            known->held = known->held || held;
        }
    };
    for (const PadCombo &combo : keys.pads) {
        use(combo.held, true);
        use(combo.button, false);
    }
    return used;
}

// The gamepad's buttons that are pressed with a held one, on any controller, for an action: the game may see all
// others.
inline std::uint32_t padButtonsToHide(const ModKeys &keys) {
    std::uint32_t second = 0;
    for (const PadCombo &combo : keys.pads) {
        second |= combo.held.isSet() && !combo.button.joystick ? mod_input::bit(combo.button.number) : 0U;
    }
    return second;
}

// Whether a joystick's button is pressed with a held one for any action: else the game may see them all.
inline bool hidesJoystickButtons(const ModKeys &keys) {
    return std::any_of(keys.pads.begin(), keys.pads.end(),
                       [](const PadCombo &combo) { return combo.button.joystick && combo.held.isSet(); });
}

// Whether the game must not see this button now: it is pressed with a held one for the mod.
inline bool hiddenFromGame(const ModKeys &keys, const ControllerButton &button, const ControllersDown &down) {
    return std::any_of(keys.pads.begin(), keys.pads.end(), [&](const PadCombo &combo) {
        return combo.button == button && combo.held.isSet() && down.has(combo.held);
    });
}

}  // namespace dtvr
