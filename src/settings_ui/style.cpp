// style.cpp - Dear ImGui's style and font for the launcher and the mod's settings, and the small widgets both draw.
#include "settings_ui/style.h"
#include <algorithm>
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
constexpr float kBoxEdge = 1.5f;           // the line around a switch's box
constexpr float kTipWidth = 420.0f;        // of a tooltip's text, at most
constexpr float kTipPadding = 12.0f;
constexpr float kTipMargin = 8.0f;    // from the window's edges
constexpr float kFoldGap = 10.0f;     // above the bar of a fold, which is no part of the rows over it
constexpr float kFoldPadding = 7.0f;  // beside its arrow
constexpr float kScrollbar = 8.0f;    // thin, in the margin right of the settings' columns, which it would cover

// The glass over the game: how much of it is the window's own colour, chosen over a bright sky.
constexpr float kGlassOpacity = 0.62f;
constexpr float kGlassBoxOpacity = 0.80f;  // of the boxes, lists and sliders on it
constexpr float kGlassRounding = 16.0f;
constexpr ImVec4 kGlassEdge{1.0f, 1.0f, 1.0f, 0.30f};
constexpr ImVec4 kBehindPanel{0.0f, 0.0f, 0.0f, 0.6f};  // over the window behind a panel that is to be answered first
constexpr ImVec4 kClear{0.0f, 0.0f, 0.0f, 0.0f};

constexpr const char *kWindowsFont = "C:\\Windows\\Fonts\\segoeui.ttf";
constexpr const char *kWindowsBoldFont = "C:\\Windows\\Fonts\\segoeuib.ttf";
constexpr int kBoldPlace = 1;  // among the fonts of the context, after the usual one

// Whether it could. Dear ImGui would stop the program on a file that is not there.
bool addFontFile(const char *file) {
    std::error_code ignored;
    return std::filesystem::exists(file, ignored) && ImGui::GetIO().Fonts->AddFontFromFileTTF(file) != nullptr;
}

}  // namespace

float scaled(float size) {
    return size * ImGui::GetStyle().FontScaleDpi;
}

GreyedOut::GreyedOut(bool greyed) : greyed_(greyed) {
    ImGui::BeginDisabled(greyed_);
    if (greyed_) {
        ImGui::PushStyleColor(ImGuiCol_CheckMark, kFaintText);  // lighter than the box it is in
        ImGui::PushStyleColor(ImGuiCol_Button, kGreyed);
        ImGui::PushStyleColor(ImGuiCol_CheckboxSelectedBg, kGreyed);
    }
}

GreyedOut::~GreyedOut() {
    if (greyed_) {
        ImGui::PopStyleColor(3);
    }
    ImGui::EndDisabled();
}

bool drawCheckbox(const char *label, bool *value) {
    // Under the mouse a ticked box stays as it is: Dear ImGui would give it the colour of an empty one.
    const ImVec4 box = ImGui::GetStyleColorVec4(*value ? ImGuiCol_CheckboxSelectedBg : ImGuiCol_FrameBg);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, scaled(kBoxEdge));
    ImGui::PushStyleColor(ImGuiCol_Border, *value ? box : kFaintText);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, box);
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, box);
    ImGui::PushStyleColor(ImGuiCol_CheckMark, kBackground);
    const bool changed = ImGui::Checkbox(label, value);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return changed;
}

void drawFixedCheckbox(const char *label, bool ticked) {
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);  // its greys as they are, not faded once more
    {
        const GreyedOut greyed;
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, scaled(kBoxEdge));
        ImGui::PushStyleColor(ImGuiCol_Border, kGreyed);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, kClear);
        ImGui::PushStyleColor(ImGuiCol_CheckMark, kBackground);
        ImGui::Checkbox(label, &ticked);
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
    }
    ImGui::PopStyleVar();
    if (!ticked) {
        const ImVec2 from = ImGui::GetItemRectMin();
        const float size = ImGui::GetFrameHeight();
        const float inset = size * 0.25f;
        ImGui::GetWindowDrawList()->AddLine({from.x + inset, from.y + size - inset},
                                            {from.x + size - inset, from.y + inset}, ImGui::GetColorU32(kGreyed),
                                            scaled(kBoxEdge));
    }
}

bool drawLink(const char *label, const ImVec4 &colour) {
    ImGui::PushStyleColor(ImGuiCol_Button, kClear);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRaised);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kClear);
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    const bool pressed = ImGui::Button(label);
    ImGui::PopStyleColor(4);
    return pressed;
}

bool drawPlainButton(const std::string &label, float width) {
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const BoldText bold;
    const bool pressed = ImGui::Button(label.c_str(), {width, 0.0f});
    ImGui::PopStyleColor(3);
    return pressed;
}

void drawHeading(const std::string &text) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
    ImGui::SeparatorText(text.c_str());
    ImGui::PopStyleColor();
}

bool drawFold(const std::string &title, const char *name, bool &open) {
    ImGui::Dummy({0.0f, scaled(kFoldGap)});
    ImGui::SetNextItemOpen(open);  // what the player keeps, not what Dear ImGui remembers
    ImGui::PushStyleColor(ImGuiCol_Header, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));  // seen through on the glass
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, kButton);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {scaled(kFoldPadding), scaled(kFramePaddingHigh)});
    {
        const BoldText bold;
        ImGui::CollapsingHeader((title + "###" + name).c_str());
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(4);
    const bool pressed = ImGui::IsItemToggledOpen();
    open = open != pressed;
    return pressed;
}

void drawTooltip(const std::string &text) {
    const float padding = scaled(kTipPadding);
    const float margin = scaled(kTipMargin);
    const float room = ImGui::GetIO().DisplaySize.x - (padding + margin) * 2.0f;
    const float width = std::max(std::min(scaled(kTipWidth), room), 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {padding, padding});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, scaled(kRounding));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, scaled(1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, kGreyed);
    if (ImGui::BeginTooltip()) {  // Dear ImGui keeps it inside the window, on another side of the mouse if need be
        ImGui::PushTextWrapPos(padding + width);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void drawItemTooltip(const std::string &text) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
        drawTooltip(text);
    }
}

void setLook(float displayScale) {
    ImGuiStyle &style = ImGui::GetStyle();
    style = ImGuiStyle();  // Dear ImGui's own sizes, which ScaleAllSizes then scales
    style.WindowPadding = {kPadding, kPadding};
    style.FrameRounding = kRounding;
    style.FramePadding = {kFramePadding, kFramePaddingHigh};  // larger boxes and buttons
    style.ItemSpacing = {kFramePadding, kRowGap};
    style.WindowBorderSize = 0.0f;
    style.ScrollbarSize = kScrollbar;
    style.DisplaySafeAreaPadding = {kTipMargin, kTipMargin};
    style.ScaleAllSizes(displayScale);
    style.FontSizeBase = kTextSize;
    style.FontScaleDpi = displayScale;
    style.Colors[ImGuiCol_WindowBg] = kBackground;
    style.Colors[ImGuiCol_PopupBg] = kRaised;  // opaque, on the glass too: tooltips and lists are to be read
    style.Colors[ImGuiCol_Text] = kText;
    style.Colors[ImGuiCol_FrameBg] = kRaised;
    style.Colors[ImGuiCol_FrameBgHovered] = kRaised;
    style.Colors[ImGuiCol_FrameBgActive] = kRaised;
    style.Colors[ImGuiCol_CheckboxSelectedBg] = kYellow;
    style.Colors[ImGuiCol_CheckMark] = kYellow;
    style.Colors[ImGuiCol_SliderGrab] = kFaintText;
    style.Colors[ImGuiCol_SliderGrabActive] = kFaintText;
    style.Colors[ImGuiCol_Button] = kYellow;
    style.Colors[ImGuiCol_ButtonHovered] = kYellowHovered;
    style.Colors[ImGuiCol_ButtonActive] = kYellowPressed;
    style.Colors[ImGuiCol_Separator] = kRaised;
    style.Colors[ImGuiCol_Border] = kRaised;
    style.Colors[ImGuiCol_ModalWindowDimBg] = kBehindPanel;
}

void setGlass() {
    ImGuiStyle &style = ImGui::GetStyle();
    const auto seenThrough = [](ImVec4 colour, float opacity) {
        colour.w = opacity;
        return colour;
    };
    style.WindowRounding = scaled(kGlassRounding);
    style.WindowBorderSize = scaled(1.0f);
    style.Colors[ImGuiCol_Border] = kGlassEdge;
    style.Colors[ImGuiCol_WindowBg] = seenThrough(kBackground, kGlassOpacity);
    for (const ImGuiCol_ box : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive}) {
        style.Colors[box] = seenThrough(kRaised, kGlassBoxOpacity);
    }
}

void addFont() {
    if (!addFontFile(kWindowsFont)) {
        ImGui::GetIO().Fonts->AddFontDefaultVector();
    }
}

void addBoldFont() {
    static_cast<void>(addFontFile(kWindowsBoldFont));  // without it, BoldText keeps the usual one
}

BoldText::BoldText(float size) {
    const ImVector<ImFont *> &fonts = ImGui::GetIO().Fonts->Fonts;
    ImGui::PushFont(fonts.Size > kBoldPlace ? fonts[kBoldPlace] : nullptr, size);
}

BoldText::~BoldText() {
    ImGui::PopFont();
}

void applyStyle(float displayScale) {
    setLook(displayScale);
    addFont();
    addBoldFont();
}

}  // namespace dtvr::settings_ui
