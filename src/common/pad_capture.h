// pad_capture.h - the gamepad buttons the player presses to give one of the mod's actions, in the launcher or the mod's
// menu: one button, or one held and another pressed. Chosen once every button is let go, so a button can be held for a
// combo. Pure code, for the launcher, the mod and the tests.
#pragma once
#include <bit>
#include <cstdint>
#include <optional>
#include "common/keys.h"

namespace dtvr {

class PadCapture {
  public:
    // held: the buttons down as the player starts choosing, such as the gamepad's A that started it in the mod's menu:
    // they count once they are let go and pressed again.
    explicit PadCapture(std::uint32_t held) : before_(held) {}

    PadCapture() = default;

    // Every frame while the player chooses, with the buttons down (a bit for each of SDL's numbers): the combo once
    // they are all up again after one was pressed.
    std::optional<PadCombo> update(std::uint32_t down) {
        for (std::uint32_t pressed = down & ~before_; pressed != 0; pressed &= pressed - 1) {
            const int button = std::countr_zero(pressed);
            if (first_ == pad::kNone) {
                first_ = button;
            } else if (second_ == pad::kNone && button != first_) {
                second_ = button;
            }
        }
        before_ = down;
        if (down != 0 || first_ == pad::kNone) {
            return std::nullopt;
        }
        const PadCombo combo = second_ == pad::kNone ? PadCombo{.held = pad::kNone, .button = first_}
                                                     : PadCombo{.held = first_, .button = second_};
        first_ = pad::kNone;
        second_ = pad::kNone;
        return combo;
    }

  private:
    int first_ = pad::kNone;   // the one pressed first, held for a combo
    int second_ = pad::kNone;  // the one pressed while it was held
    std::uint32_t before_ = 0;
};

}  // namespace dtvr
