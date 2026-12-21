// pad_capture.cpp - from the buttons pressed and let go to a gamepad combo.
#include "launcher/pad_capture.h"
#include <bit>

namespace dtvr::launcher {

std::optional<PadCombo> PadCapture::update(std::uint32_t down) {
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

}  // namespace dtvr::launcher
