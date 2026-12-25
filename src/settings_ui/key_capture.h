// key_capture.h - the gamepad buttons the player presses in the settings' tabs to choose one of the mod's, as the mod
// numbers them (src/common/keys.h), and the keys that cancel or clear a choice. Needs a current Dear ImGui context.
// Keys themselves come from SDL's events by where they are (SettingsView::keyPressed), as Dear ImGui names some by what
// they type on the layout, and has no names for a European keyboard's other keys.
#pragma once
#include <cstdint>
#include <optional>
#include <imgui.h>
#include "common/keys.h"

namespace dtvr::settings_ui {

// The gamepad's buttons the mod knows that are down, a bit for each of SDL's numbers.
std::uint32_t padButtonsDown();

// Dear ImGui's key for a gamepad button the mod knows, by SDL's number; ImGuiKey_None for any other.
ImGuiKey padKey(int button);

// Whether Escape was pressed in this frame: nothing is chosen then.
bool escapePressed();

// Whether Backspace or Delete was pressed in this frame: a gamepad combo is taken away then.
bool clearPressed();

}  // namespace dtvr::settings_ui
