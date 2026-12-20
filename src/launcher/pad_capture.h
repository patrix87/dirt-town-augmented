// pad_capture.h - the gamepad buttons the player presses in the launcher to give one of the mod's actions: one button,
// or one held and another pressed. Chosen once every button is let go, so a button can be held for a combo.
#pragma once
#include <cstdint>
#include <optional>
#include "common/keys.h"

namespace dtvr::launcher {

class PadCapture {
  public:
    // Every frame while the player chooses, with the buttons down (a bit for each of SDL's numbers): the combo once
    // they are all up again after one was pressed.
    std::optional<PadCombo> update(std::uint32_t down);

  private:
    int first_ = pad::kNone;   // the one pressed first, held for a combo
    int second_ = pad::kNone;  // the one pressed while it was held
    std::uint32_t before_ = 0;
};

}  // namespace dtvr::launcher
