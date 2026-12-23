// key_capture.cpp - from Dear ImGui's gamepad buttons to the mod's: both name where a button is.
#include "settings_ui/key_capture.h"
#include <array>
#include <cstdint>
#include <optional>
#include <imgui.h>
#include "common/keys.h"

namespace dtvr::settings_ui {
namespace {

// Dear ImGui's gamepad buttons, by SDL's numbers for them (src/common/keys.h): the Guide button has none.
struct ButtonPair {
    ImGuiKey imgui = ImGuiKey_None;
    int button = 0;
};

constexpr std::array<ButtonPair, 14> kButtons{{
    {.imgui = ImGuiKey_GamepadFaceDown, .button = pad::kButtonA},
    {.imgui = ImGuiKey_GamepadFaceRight, .button = pad::kButtonB},
    {.imgui = ImGuiKey_GamepadFaceLeft, .button = pad::kButtonX},
    {.imgui = ImGuiKey_GamepadFaceUp, .button = pad::kButtonY},
    {.imgui = ImGuiKey_GamepadBack, .button = pad::kView},
    {.imgui = ImGuiKey_GamepadStart, .button = pad::kMenu},
    {.imgui = ImGuiKey_GamepadL3, .button = pad::kLeftStick},
    {.imgui = ImGuiKey_GamepadR3, .button = pad::kRightStick},
    {.imgui = ImGuiKey_GamepadL1, .button = pad::kLB},
    {.imgui = ImGuiKey_GamepadR1, .button = pad::kRB},
    {.imgui = ImGuiKey_GamepadDpadUp, .button = pad::kDPadUp},
    {.imgui = ImGuiKey_GamepadDpadDown, .button = pad::kDPadDown},
    {.imgui = ImGuiKey_GamepadDpadLeft, .button = pad::kDPadLeft},
    {.imgui = ImGuiKey_GamepadDpadRight, .button = pad::kDPadRight},
}};

}  // namespace

std::uint32_t padButtonsDown() {
    std::uint32_t down = 0;
    for (const ButtonPair &pair : kButtons) {
        if (ImGui::IsKeyDown(pair.imgui)) {
            down |= 1U << static_cast<unsigned>(pair.button);
        }
    }
    return down;
}

ImGuiKey padKey(int button) {
    for (const ButtonPair &pair : kButtons) {
        if (pair.button == button) {
            return pair.imgui;
        }
    }
    return ImGuiKey_None;
}

bool clearPressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Backspace, false) || ImGui::IsKeyPressed(ImGuiKey_Delete, false);
}

bool escapePressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

}  // namespace dtvr::settings_ui
