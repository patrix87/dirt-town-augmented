// pad_capture.h - the buttons the player presses to give one of the mod's actions, in the launcher or the mod's menu:
// one button, or one held and another pressed, on any controller. Chosen once they are let go, so a button can be held
// for a combo. Pure code, for the launcher, the mod and the tests.
#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>
#include "common/controller_button.h"
#include "common/keys.h"

namespace dtvr {

class PadCapture {
  public:
    // held: the buttons down as the player starts choosing, such as the gamepad's A that started it in the mod's menu,
    // or a switch of a flight stick that stays on: they count once they are let go and pressed again, and the choice
    // does not wait for them.
    explicit PadCapture(const ControllersDown &held) : before_(listOf(held)) {}

    PadCapture() = default;

    // Every frame while the player chooses, with the buttons down: the combo once those pressed for it are up again.
    std::optional<PadCombo> update(const ControllersDown &down) {
        std::vector<ControllerButton> now = listOf(down);
        for (const ControllerButton &button : now) {
            if (std::find(before_.begin(), before_.end(), button) == before_.end()) {
                press(button);
            }
        }
        before_ = std::move(now);
        if (!first_.isSet() || down.has(first_) || down.has(second_)) {
            return std::nullopt;
        }
        const PadCombo combo =
            second_.isSet() ? PadCombo{.held = first_, .button = second_} : PadCombo{.held = {}, .button = first_};
        first_ = {};
        second_ = {};
        return combo;
    }

  private:
    static std::vector<ControllerButton> listOf(const ControllersDown &down) {
        std::vector<ControllerButton> list(down.joysticks.begin(), down.joysticks.end());
        for (std::uint32_t left = down.gamepad; left != 0; left &= left - 1) {
            list.push_back({.number = std::countr_zero(left), .joystick = {}});
        }
        return list;
    }

    void press(const ControllerButton &button) {
        if (!first_.isSet()) {
            first_ = button;
            return;
        }
        // Two directions of one hat are a thumb that rolls over it, not a combo.
        const bool sameHat = hatOf(button) && hatOf(button) == hatOf(first_) && button.joystick == first_.joystick;
        if (!second_.isSet() && button != first_ && !sameHat) {
            second_ = button;
        }
    }

    ControllerButton first_;                // the one pressed first, held for a combo
    ControllerButton second_;               // the one pressed while it was held
    std::vector<ControllerButton> before_;  // down in the frame before
};

}  // namespace dtvr
