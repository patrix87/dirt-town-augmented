// key_capture.cpp - from Dear ImGui's keys to the mod's: both name where a key is on the keyboard.
#include "launcher/key_capture.h"
#include <array>
#include <optional>
#include <imgui.h>
#include "common/keys.h"

namespace dtvr::launcher {
namespace {

struct KeyPair {
    ImGuiKey imgui = ImGuiKey_None;
    int code = 0;
};

// The keys besides letters, digits, F1 to F12 and the keypad's digits, in Dear ImGui's names and the mod's codes.
constexpr std::array<KeyPair, 22> kOthers{{
    {.imgui = ImGuiKey_Enter, .code = 40},
    {.imgui = ImGuiKey_Backspace, .code = 42},
    {.imgui = ImGuiKey_Tab, .code = 43},
    {.imgui = ImGuiKey_Space, .code = 44},
    {.imgui = ImGuiKey_PrintScreen, .code = 70},
    {.imgui = ImGuiKey_ScrollLock, .code = 71},
    {.imgui = ImGuiKey_Pause, .code = 72},
    {.imgui = ImGuiKey_Insert, .code = 73},
    {.imgui = ImGuiKey_Home, .code = 74},
    {.imgui = ImGuiKey_PageUp, .code = 75},
    {.imgui = ImGuiKey_Delete, .code = 76},
    {.imgui = ImGuiKey_End, .code = 77},
    {.imgui = ImGuiKey_PageDown, .code = 78},
    {.imgui = ImGuiKey_RightArrow, .code = 79},
    {.imgui = ImGuiKey_LeftArrow, .code = 80},
    {.imgui = ImGuiKey_DownArrow, .code = 81},
    {.imgui = ImGuiKey_UpArrow, .code = 82},
    {.imgui = ImGuiKey_KeypadDivide, .code = 84},
    {.imgui = ImGuiKey_KeypadMultiply, .code = 85},
    {.imgui = ImGuiKey_KeypadSubtract, .code = 86},
    {.imgui = ImGuiKey_KeypadAdd, .code = 87},
    {.imgui = ImGuiKey_KeypadEnter, .code = 88},
}};

// A key in a run of Dear ImGui's keys that are in the same order as the mod's codes.
std::optional<int> pressedIn(ImGuiKey first, int count, int firstCode) {
    for (int i = 0; i < count; i++) {
        if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(first + i), false)) {
            return firstCode + i;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<int> pressedModKey() {
    constexpr int kLetters = 26;
    constexpr int kDigits = 9;  // 1 to 9; Dear ImGui has 0 first, the mod's codes last
    constexpr int kFunctionKeys = 12;
    if (const auto letter = pressedIn(ImGuiKey_A, kLetters, key::kLetterA)) {
        return letter;
    }
    if (const auto digit = pressedIn(ImGuiKey_1, kDigits, key::kDigit1)) {
        return digit;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_0, false)) {
        return key::kDigit0;
    }
    if (const auto function = pressedIn(ImGuiKey_F1, kFunctionKeys, key::kF1)) {
        return function;
    }
    if (const auto keypad = pressedIn(ImGuiKey_Keypad1, kDigits, key::kKeypad1)) {
        return keypad;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Keypad0, false)) {
        return key::kKeypad0;
    }
    for (const KeyPair &pair : kOthers) {
        if (ImGui::IsKeyPressed(pair.imgui, false)) {
            return pair.code;
        }
    }
    return std::nullopt;
}

bool escapePressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

}  // namespace dtvr::launcher
