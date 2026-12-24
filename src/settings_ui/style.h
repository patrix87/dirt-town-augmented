// style.h - the look of the launcher's window and of the mod's settings: dark earth with the yellow of the machines.
// Needs a current Dear ImGui context.
#pragma once
#include <string>
#include <imgui.h>

namespace dtvr::settings_ui {

// Sizes in pixels at a display scale of 100 %.
constexpr float kPadding = 24.0f;
constexpr float kTallPadding = 8.0f;  // above and below the text of the tabs' names

constexpr ImVec4 kBackground{0.11f, 0.10f, 0.09f, 1.0f};
constexpr ImVec4 kRaised{0.18f, 0.17f, 0.15f, 1.0f};
constexpr ImVec4 kButton{0.27f, 0.25f, 0.22f, 1.0f};  // the plain buttons, lighter than the boxes
constexpr ImVec4 kButtonHovered{0.36f, 0.33f, 0.29f, 1.0f};
constexpr ImVec4 kText{0.93f, 0.91f, 0.87f, 1.0f};
constexpr ImVec4 kFaintText{0.60f, 0.57f, 0.52f, 1.0f};
constexpr ImVec4 kGreyed{0.42f, 0.41f, 0.40f, 1.0f};  // in the yellow's place where the player cannot choose
constexpr ImVec4 kYellow{0.95f, 0.70f, 0.13f, 1.0f};
constexpr ImVec4 kYellowHovered{1.0f, 0.78f, 0.27f, 1.0f};
constexpr ImVec4 kYellowPressed{0.82f, 0.58f, 0.07f, 1.0f};
constexpr ImVec4 kGreen{0.45f, 0.75f, 0.35f, 1.0f};
constexpr ImVec4 kRed{0.90f, 0.40f, 0.30f, 1.0f};

// The sizes and the colours for this display scale (1 = 100 %), from Dear ImGui's own: again when the scale changes.
void setLook(float displayScale);

// Windows' interface font, read from its file, or Dear ImGui's own: once.
void addFont();

// Both, once.
void applyStyle(float displayScale);

// A size at the display scale.
float scaled(float size);

// While it lives, what is drawn is greyed when it is not the player's to choose: faded and not taking input, as Dear
// ImGui's BeginDisabled does, and with the machines' yellow of the ticks, the lists' arrows and the buttons in grey, as
// a faded yellow reads as switched on (product owner, 2026-12-24).
class GreyedOut {
  public:
    explicit GreyedOut(bool greyed = true);
    GreyedOut(const GreyedOut &) = delete;
    GreyedOut &operator=(const GreyedOut &) = delete;
    ~GreyedOut();

  private:
    bool greyed_;
};

// A button that looks like text, for the smaller actions. Whether it was pressed.
bool drawLink(const char *label, const ImVec4 &colour);

// A plain button, lighter than the boxes, as wide as its words. Whether it was pressed.
bool drawPlainButton(const std::string &label);

// A heading over a group of options, in the machines' yellow.
void drawHeading(const std::string &text);

}  // namespace dtvr::settings_ui
