// key_capture.h - the key the player presses in the launcher to choose one of the mod's keys, as the mod names it
// (src/common/keys.h). Needs a current Dear ImGui context.
#pragma once
#include <optional>

namespace dtvr::launcher {

// A key the mod knows, pressed in this frame; nothing when none was.
std::optional<int> pressedModKey();

// Whether Escape was pressed in this frame: no key is chosen then.
bool escapePressed();

}  // namespace dtvr::launcher
