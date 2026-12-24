// style.cpp - Dear ImGui's style and font for the launcher and the mod's settings, and the small widgets both draw.
#include "settings_ui/style.h"
#include <filesystem>
#include <system_error>

namespace dtvr::settings_ui {
namespace {

// Sizes in pixels at a display scale of 100 %.
constexpr float kTextSize = 18.0f;
constexpr float kRounding = 6.0f;
constexpr float kFramePadding = 10.0f;     // to the sides of a box's or a button's text
constexpr float kFramePaddingHigh = 3.0f;  // above and below it
constexpr float kRowGap = 3.0f;            // between rows

constexpr const char *kWindowsFont = "C:\\Windows\\Fonts\\segoeui.ttf";

}  // namespace

float scaled(float size) {
    return size * ImGui::GetStyle().FontScaleDpi;
}

GreyedOut::GreyedOut(bool greyed) : greyed_(greyed) {
    ImGui::BeginDisabled(greyed_);
    if (greyed_) {
        ImGui::PushStyleColor(ImGuiCol_CheckMark, kFaintText);  // lighter than the box it is in
        ImGui::PushStyleColor(ImGuiCol_Button, kGreyed);
    }
}

GreyedOut::~GreyedOut() {
    if (greyed_) {
        ImGui::PopStyleColor(2);
    }
    ImGui::EndDisabled();
}

bool drawLink(const char *label, const ImVec4 &colour) {
    ImGui::PushStyleColor(ImGuiCol_Button, kBackground);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRaised);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kBackground);
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    const bool pressed = ImGui::Button(label);
    ImGui::PopStyleColor(4);
    return pressed;
}

bool drawPlainButton(const std::string &label) {
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const bool pressed = ImGui::Button(label.c_str());
    ImGui::PopStyleColor(3);
    return pressed;
}

void drawHeading(const std::string &text) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
    ImGui::SeparatorText(text.c_str());
    ImGui::PopStyleColor();
}

void setLook(float displayScale) {
    ImGuiStyle &style = ImGui::GetStyle();
    style = ImGuiStyle();  // Dear ImGui's own sizes, which ScaleAllSizes then scales
    style.WindowPadding = {kPadding, kPadding};
    style.FrameRounding = kRounding;
    style.FramePadding = {kFramePadding, kFramePaddingHigh};  // larger boxes and buttons
    style.ItemSpacing = {kFramePadding, kRowGap};
    style.WindowBorderSize = 0.0f;
    style.ScaleAllSizes(displayScale);
    style.FontSizeBase = kTextSize;
    style.FontScaleDpi = displayScale;
    style.Colors[ImGuiCol_WindowBg] = kBackground;
    style.Colors[ImGuiCol_Text] = kText;
    style.Colors[ImGuiCol_FrameBg] = kRaised;
    style.Colors[ImGuiCol_FrameBgHovered] = kRaised;
    style.Colors[ImGuiCol_FrameBgActive] = kRaised;
    style.Colors[ImGuiCol_CheckboxSelectedBg] = kRaised;
    style.Colors[ImGuiCol_CheckMark] = kYellow;
    style.Colors[ImGuiCol_SliderGrab] = kFaintText;
    style.Colors[ImGuiCol_SliderGrabActive] = kFaintText;
    style.Colors[ImGuiCol_Button] = kYellow;
    style.Colors[ImGuiCol_ButtonHovered] = kYellowHovered;
    style.Colors[ImGuiCol_ButtonActive] = kYellowPressed;
    style.Colors[ImGuiCol_Separator] = kRaised;
    style.Colors[ImGuiCol_Border] = kRaised;
}

void addFont() {
    const ImFontAtlas *fonts = ImGui::GetIO().Fonts;
    std::error_code ignored;
    if (std::filesystem::exists(kWindowsFont, ignored)) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(kWindowsFont);
    }
    if (fonts->Fonts.empty()) {
        ImGui::GetIO().Fonts->AddFontDefaultVector();
    }
}

void applyStyle(float displayScale) {
    setLook(displayScale);
    addFont();
}

}  // namespace dtvr::settings_ui
