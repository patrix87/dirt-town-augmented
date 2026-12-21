// key_capture.h - the keys and gamepad buttons the player presses in the launcher to choose one of the mod's, as the
// mod numbers them (src/common/keys.h). Needs a current Dear ImGui context.
#pragma once
#include <cstdint>
#include <optional>
#include "common/keys.h"

namespace dtvr::launcher {

// A key the mod knows, pressed in this frame with the modifiers held; nothing when none was.
std::optional<KeyCombo> pressedModKey();

// The gamepad's buttons the mod knows that are down, a bit for each of SDL's numbers.
std::uint32_t padButtonsDown();

// Whether Escape was pressed in this frame: nothing is chosen then.
bool escapePressed();

// Whether Backspace or Delete was pressed in this frame: a gamepad combo is taken away then.
bool clearPressed();

}  // namespace dtvr::launcher
