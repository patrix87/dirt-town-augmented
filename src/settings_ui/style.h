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
constexpr ImVec4 kFaintText{0.72f, 0.69f, 0.64f, 1.0f};
constexpr ImVec4 kGreyed{0.50f, 0.49f, 0.48f, 1.0f};  // in the yellow's place where the player cannot choose
constexpr ImVec4 kYellow{0.95f, 0.70f, 0.13f, 1.0f};
constexpr ImVec4 kYellowHovered{1.0f, 0.78f, 0.27f, 1.0f};
constexpr ImVec4 kYellowPressed{0.82f, 0.58f, 0.07f, 1.0f};
constexpr ImVec4 kGreen{0.45f, 0.75f, 0.35f, 1.0f};
constexpr ImVec4 kRed{0.90f, 0.40f, 0.30f, 1.0f};

// The sizes and the colours for this display scale (1 = 100 %), from Dear ImGui's own: again when the scale changes.
void setLook(float displayScale);

// After setLook, for a window over the running game: dark glass with a light edge, so that what a setting changes is
// seen through it. Clear, not frosted: a blur would hide just that, such as the outlines and the smoothing of edges.
void setGlass();

// Windows' interface font, read from its file, or Dear ImGui's own: once.
void addFont();

// Its bold one, for BoldText: once, after addFont, where bold text is drawn.
void addBoldFont();

// setLook and both fonts, once.
void applyStyle(float displayScale);

// A size at the display scale.
float scaled(float size);

// While it lives, text is drawn bold: the names of the tabs and the words of the buttons. size: in pixels at a display
// scale of 100 %; 0 for the size of the text around it.
class BoldText {
  public:
    explicit BoldText(float size = 0.0f);
    BoldText(const BoldText &) = delete;
    BoldText &operator=(const BoldText &) = delete;
    ~BoldText();
};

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

// The four states of a switch, told apart by their shape as well as their colour (product owner, 2026-12-24):
// - on: a yellow box with a dark tick;
// - off: a dark box with a light edge;
// - forced on, not the player's to choose: a grey box with a dark tick;
// - not available: an empty, faint box with a line through it.
// The player's: whether it was changed.
bool drawCheckbox(const char *label, bool *value);
// Not the player's to choose.
void drawFixedCheckbox(const char *label, bool ticked);

// A button that looks like text, for the smaller actions. Whether it was pressed.
bool drawLink(const char *label, const ImVec4 &colour);

// A plain button, lighter than the boxes. width: 0 for as wide as its words, -1 for all the room of the row. Whether it
// was pressed.
bool drawPlainButton(const std::string &label, float width = 0.0f);

// A tooltip at the mouse now: the text wrapped at a comfortable width, never wider than the window, on an opaque
// background, wholly inside the window. Every tooltip of the settings and the launcher is drawn by it.
void drawTooltip(const std::string &text);
// The same while the mouse rests on the last item, also on one that is not the player's to choose.
void drawItemTooltip(const std::string &text);

// A heading over a group of options, in the machines' yellow.
void drawHeading(const std::string &text);

// A bar as wide as the row, with an arrow and a title, that opens and closes what is drawn under it while open: pressed
// anywhere on it, or with the keyboard and the gamepad as a button. name: its own to Dear ImGui, as the title may
// change. Whether it was pressed.
bool drawFold(const std::string &title, const char *name, bool &open);

}  // namespace dtvr::settings_ui
