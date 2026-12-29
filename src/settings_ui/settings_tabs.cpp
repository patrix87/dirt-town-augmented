// settings_tabs.cpp - the settings' tabs, drawn with Dear ImGui: Comfort, Camera and Graphics in a column for VR and
// one for the desktop, with what few players need to change under Advanced in Graphics; Controls; and Quality of Life.
#include "settings_ui/settings_tabs.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <imgui.h>
#include "common/advanced_settings.h"
#include "common/advice_words.h"
#include "common/button_words.h"
#include "common/direction_words.h"
#include "common/keys.h"
#include "common/slider_steps.h"
#include "settings_ui/key_capture.h"
#include "settings_ui/style.h"

namespace dtvr::settings_ui {
namespace {

// Pixels at 100 %.
constexpr float kChoiceWidth = 130.0f;  // a key combo's or controller buttons' button
// The rows of the Comfort and Graphics tabs: a setting's name, then its control in VR's column and in the desktop's,
// in the launcher's 852 pixels between its margins (the menu has as many). The longest name fits in every language,
// and the longest choice in a column.
constexpr float kNameWidth = 250.0f;
constexpr float kColumnWidth = 290.0f;
constexpr float kColumnGap = 12.0f;
constexpr std::array<PlayMode, kPlayModes> kModes{PlayMode::vr, PlayMode::desktop};

// What a slider's number is of, as written after it, and how far apart the round values are that it stops at.
struct SliderUnit {
    std::string_view name;  // a % doubled, as Dear ImGui takes it
    int step = 1;
};

constexpr SliderUnit kPercentUnit{.name = " %%", .step = 5};
constexpr SliderUnit kTurnUnit{.name = " ms", .step = 10};
constexpr SliderUnit kBumpUnit{.name = " ms", .step = 25};  // a range half as long again
constexpr const char *kNotThere = "\xE2\x80\x94";           // an em dash: in a column whose mode has no such setting

// An action's key combo as the player knows it: the modifiers, and the key with what is printed on it on the player's
// keyboard where the launcher knows that (src/launcher/main.cpp), else its name in the settings file.
std::string keyOf(const Settings &settings, const KeyLabels &labels, KeyAction action) {
    const KeyCombo &combo = settings.keys.of(action);
    std::string text = comboText(combo);  // the modifiers, then the key's name
    const auto label = labels.find(combo.key);
    if (label == labels.end() || text.empty()) {
        return text;
    }
    return text.substr(0, text.size() - keyName(combo.key).size()) + label->second;
}

// A text with the key of an action in it, as {key}.
std::string withKey(const Texts &texts, Text text, const Settings &settings, const KeyLabels &labels,
                    KeyAction action) {
    return texts.of(text, {{.name = "key", .value = keyOf(settings, labels, action)}});
}

// In the running game, after a row of a setting the game takes only as it starts (src/common/live_settings.h): a
// faint note that says so.
void drawLaterNote(const SettingsView &view) {
    if (view.started) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kFaintText, "%s", view.texts.of(Text::afterRestart).c_str());
    }
}

// Where a mode's column starts, from the tab's left.
float columnX(PlayMode mode) {
    return scaled(mode == PlayMode::vr ? kNameWidth : kNameWidth + kColumnWidth + kColumnGap);
}

// The next item at the start of a mode's column on the row's line, as wide as the column.
void atColumn(PlayMode mode) {
    ImGui::SameLine(columnX(mode));
    ImGui::SetNextItemWidth(scaled(kColumnWidth));
}

// The name of a row, left of the columns, wrapped before them if it is too long; with what the setting does in a
// tooltip, when there is one.
void drawRowName(const std::string &name, const std::string &tip) {
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(scaled(kNameWidth - kColumnGap));
    ImGui::TextUnformatted(name.c_str());
    ImGui::PopTextWrapPos();
    if (!tip.empty()) {
        drawItemTooltip(tip);
    }
}

// Over the rows: the columns' names, VR and Desktop. In the mod's menu the one of the mode played now is yellow, and
// says so.
void drawColumnHeads(const SettingsView &view) {
    constexpr std::array<std::pair<PlayMode, Text>, kPlayModes> kHeads{
        {{PlayMode::vr, Text::columnVr}, {PlayMode::desktop, Text::columnDesktop}}};
    for (const auto &[mode, text] : kHeads) {
        const bool now = view.playing == mode;
        const std::string name = now ? view.texts.of(Text::columnNow, {{.name = "mode", .value = view.texts.of(text)}})
                                     : view.texts.of(text);
        if (mode == PlayMode::vr) {
            ImGui::SetCursorPosX(columnX(mode));
        } else {
            ImGui::SameLine(columnX(mode));
        }
        ImGui::TextColored(now ? kYellow : kFaintText, "%s", name.c_str());
    }
}

// In a mode's column, where the player cannot choose the setting: what it is there, greyed, with why in a tooltip.
void drawFixedValue(PlayMode mode, const std::string &shown, const std::string &why) {
    ImGui::SameLine(columnX(mode));
    ImGui::TextColored(kFaintText, "%s", shown.c_str());
    drawItemTooltip(why);
}

// The same for a switch: ticked when it is forced on there, else not available.
void drawFixedBox(PlayMode mode, bool ticked, const std::string &why) {
    ImGui::SameLine(columnX(mode));
    drawFixedCheckbox("##fixed", ticked);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled)) {
        drawTooltip(why);
    }
}

// A list of choices as wide as the column it is in, with what it does in a tooltip: the index of the choice the player
// made, when another than current. shown may be none of them.
std::optional<std::size_t> drawList(const char *label, const std::string &shown, std::span<const std::string> names,
                                    std::size_t current, const std::string &tip) {
    const bool open = ImGui::BeginCombo(label, shown.c_str());
    drawItemTooltip(tip);
    if (!open) {
        return std::nullopt;
    }
    std::optional<std::size_t> chosen;
    for (std::size_t i = 0; i < names.size(); i++) {
        if (ImGui::Selectable(names[i].c_str(), i == current) && i != current) {
            chosen = i;
        }
    }
    ImGui::EndCombo();
    return chosen;
}

// A row of a switch kept for each mode: its name, and its box in each column, with what it does in a tooltip when there
// is one. A feature of the mod's cab camera (ofSeat) is greyed and unticked, as it does nothing there, in the column of
// a mode with the game's own cab camera, with why; the player's choice is kept for the mod's. Whether the player
// changed one.
bool drawModeSwitch(SettingsView &view, const std::string &name, bool ModeSettings::*field, bool ofSeat = false,
                    const std::string &tip = {}) {
    ImGui::PushID(name.c_str());
    drawRowName(name, tip);
    bool changed = false;
    for (const PlayMode mode : kModes) {
        ModeSettings &settings = view.settings.modes[mode];
        ImGui::PushID(static_cast<int>(mode));
        if (ofSeat && !settings.seatCamera) {
            drawFixedBox(mode, false, view.texts.of(Text::gameCameraTip));
        } else {
            ImGui::SameLine(columnX(mode));
            changed = drawCheckbox("##on", &(settings.*field)) || changed;
            if (!tip.empty()) {
                drawItemTooltip(tip);
            }
        }
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

// A row of the cab camera of each mode: the mod's, fixed above the seat, or the game's own, in a list in each column,
// with what each does in a tooltip. Whether the player changed one.
bool drawCabCamera(SettingsView &view) {
    const Texts &texts = view.texts;
    const std::array<std::string, 2> names{texts.of(Text::cabCameraSeat), texts.of(Text::cabCameraGame)};
    drawRowName(texts.of(Text::cabCamera), texts.of(Text::cabCameraTip));
    bool changed = false;
    for (const PlayMode mode : kModes) {
        bool &seat = view.settings.modes[mode].seatCamera;
        const std::size_t now = seat ? 0 : 1;
        atColumn(mode);
        ImGui::PushID(static_cast<int>(mode));
        if (const std::optional<std::size_t> chosen =
                drawList("##cab", names.at(now), names, now, texts.of(Text::cabCameraTip))) {
            seat = *chosen == 0;
            changed = true;
        }
        ImGui::PopID();
    }
    return changed;
}

// A row of a switch of VR only: its box in VR's column, with "(after restart)" in the running game when the mod takes
// it only as the game starts, and in the desktop's as it is there, greyed, with why. Whether the player changed it.
bool drawVrSwitch(const SettingsView &view, const std::string &name, const std::string &tip, bool &value,
                  bool onDesktop, const std::string &why, bool later = false) {
    ImGui::PushID(name.c_str());
    drawRowName(name, tip);
    ImGui::SameLine(columnX(PlayMode::vr));
    const bool changed = drawCheckbox("##vr", &value);
    if (!tip.empty()) {
        drawItemTooltip(tip);
    }
    if (later) {
        drawLaterNote(view);
    }
    drawFixedBox(PlayMode::desktop, onDesktop, why);
    ImGui::PopID();
    return changed;
}

// A row of a switch the mod has once for both modes: one box, named for both, from VR's column, and "(after restart)"
// in the running game when the game takes it only as it starts. tip: what it does, over its name. Whether the player
// changed it.
bool drawSharedSwitch(const SettingsView &view, const std::string &name, bool &value, bool later,
                      Text tip = Text::bothModesTip) {
    ImGui::PushID(name.c_str());
    drawRowName(name, view.texts.of(tip));
    ImGui::SameLine(columnX(PlayMode::vr));
    const bool changed = drawCheckbox(view.texts.of(Text::bothModes).c_str(), &value);
    drawItemTooltip(view.texts.of(Text::bothModesTip));
    if (later) {
        drawLaterNote(view);
    }
    ImGui::PopID();
    return changed;
}

// A slider that stops at round values, by mouse, arrow keys and gamepad, with its tip; Ctrl and a click to type any
// value, which the tip says, but not in the mod's own menu, as the game takes no typed text then. words: shown in the
// place of the number. Whether the value changed.
bool drawNumberSlider(const SettingsView &view, const char *label, int &value, std::pair<int, int> bounds,
                      const SliderUnit &unit, const std::string &tip, const std::string &words = {}) {
    // The number is written out here: Dear ImGui would write the one under the mouse, between two stops.
    const std::string shown = words.empty() ? std::to_string(value) + std::string(unit.name) : words;
    const bool typing = ImGui::GetIO().WantTextInput;
    int moved = value;
    const ImGuiSliderFlags flags =  // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
        ImGuiSliderFlags_AlwaysClamp | (view.started ? ImGuiSliderFlags_NoInput : ImGuiSliderFlags_None);
    bool changed = false;
    if (ImGui::SliderInt(label, &moved, bounds.first, bounds.second, shown.c_str(), flags) && moved != value) {
        if (!typing) {
            moved = ImGui::IsMouseDown(ImGuiMouseButton_Left) ? nearestStop(moved, unit.step, bounds)
                                                              : nextStop(value, moved > value, unit.step, bounds);
        }
        changed = moved != value;
        value = moved;
    }
    const std::string howToType = view.started ? std::string() : view.texts.of(Text::typeValueTip);
    if (!tip.empty() || !howToType.empty()) {
        drawItemTooltip(tip.empty() || howToType.empty() ? tip + howToType : tip + "\n" + howToType);
    }
    return changed;
}

// A row of a number kept for each mode, of this unit: its name, and its slider in each column,
// with what it covers in a tooltip over either. Taken at once, also while a slider is dragged. Whether the player
// changed one.
bool drawModeSlider(SettingsView &view, const std::string &name, const std::string &tip, int ModeSettings::*field,
                    std::pair<int, int> bounds, const SliderUnit &unit = kPercentUnit) {
    ImGui::PushID(name.c_str());
    drawRowName(name, tip);
    bool changed = false;
    for (const PlayMode mode : kModes) {
        atColumn(mode);
        ImGui::PushID(static_cast<int>(mode));
        changed = drawNumberSlider(view, "##number", view.settings.modes[mode].*field, bounds, unit, tip) || changed;
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

// Whether the player changed one. The seat's motion is the game's at its start: the note beside it says so in the
// running game.
bool drawViewOptions(SettingsView &view) {
    const Settings &settings = view.settings;
    const Texts &texts = view.texts;
    const KeyLabels &labels = view.keyLabels;
    bool changed = drawModeSwitch(view, texts.of(Text::firstPersonView), &ModeSettings::firstPerson, false,
                                  texts.of(Text::firstPersonViewTip));
    changed = drawModeSwitch(view, withKey(texts, Text::horizonLock, settings, labels, KeyAction::horizon),
                             &ModeSettings::levelHorizon, false, texts.of(Text::horizonLockTip)) ||
              changed;
    changed = drawCabCamera(view) || changed;
    changed = drawModeSwitch(view, texts.of(Text::seatBounces), &ModeSettings::seatTravel, false,
                             texts.of(Text::seatBouncesTip)) ||
              changed;
    drawLaterNote(view);
    return changed;
}

// What else this action's key combo is: one of the game or Steam, or another action's. Empty when it is nothing else.
std::string keyClash(const Settings &settings, const KeyLabels &labels, const Texts &texts, KeyAction action) {
    const KeyCombo &combo = settings.keys.of(action);
    if (gameUses(combo)) {
        return withKey(texts, Text::keyGameUses, settings, labels, action);
    }
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto other = static_cast<KeyAction>(i);
        if (other != action && settings.keys.of(other) == combo) {
            return texts.of(Text::keyUsedTwice, {{.name = "key", .value = keyOf(settings, labels, action)},
                                                 {.name = "action", .value = texts.of(infoOf(other).title)}});
        }
    }
    return {};
}

// The same for its controller's buttons, which only the mod's own actions can share.
std::string padClash(const Settings &settings, const Texts &texts, KeyAction action) {
    const PadCombo &combo = settings.keys.padOf(action);
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto other = static_cast<KeyAction>(i);
        if (combo.isSet() && other != action && settings.keys.padOf(other) == combo) {
            return texts.of(Text::keyUsedTwice, {{.name = "key", .value = comboWords(texts, combo)},
                                                 {.name = "action", .value = texts.of(infoOf(other).title)}});
        }
    }
    return {};
}

constexpr std::string_view kNoButton = "-";  // an action without a controller's buttons

// The controllers' buttons that are down now, as the player chooses one.
ControllersDown buttonsDown(const SettingsView &view) {
    return {.gamepad = padButtonsDown(), .joysticks = view.joysticksDown};
}

// A button that shows a key combo or a controller's buttons, yellow while the player chooses them, red when they clash.
bool drawChoice(const std::string &shown, const std::string &name, bool choosing, bool clashes) {
    ImGui::PushStyleColor(ImGuiCol_Button, choosing ? kYellow : kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, choosing ? kYellowHovered : kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, choosing ? kBackground : (clashes ? kRed : kText));
    const bool pressed = ImGui::Button((shown + "##" + name).c_str(), {-1.0f, 0.0f});
    ImGui::PopStyleColor(3);
    return pressed;
}

// While the player chooses: the key combo or the buttons they press, Escape to keep what there was. Whether it changed.
bool choose(SettingsView &view, KeyAction action) {
    if (escapePressed()) {
        view.choosingKey.reset();
        return false;
    }
    if (!view.choosingPad) {
        const std::optional<KeyCombo> combo = view.keyPressed;
        if (combo) {
            view.settings.keys.set(action, *combo);
            view.choosingKey.reset();
        }
        return combo.has_value();
    }
    std::optional<PadCombo> combo = view.padCapture.update(buttonsDown(view));
    if (clearPressed()) {
        combo = PadCombo{};
    }
    if (combo) {
        view.settings.keys.set(action, *combo);
        view.choosingKey.reset();
    }
    return combo.has_value();
}

// One row: what the action does, its key combo, its controller's buttons. Pressing one, the player chooses it anew.
bool drawKeyRow(SettingsView &view, KeyAction action) {
    const bool chosen = view.choosingKey == action;
    const Texts &texts = view.texts;
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextWrapped("%s", texts.of(infoOf(action).title).c_str());
    ImGui::TableNextColumn();
    const bool choosingKey = chosen && !view.choosingPad;
    if (drawChoice(choosingKey ? texts.of(Text::pressAKey) : keyOf(view.settings, view.keyLabels, action),
                   std::string(infoOf(action).setting), choosingKey,
                   !keyClash(view.settings, view.keyLabels, texts, action).empty())) {
        view.choosingKey = choosingKey ? std::nullopt : std::optional(action);
        view.choosingPad = false;
    }
    ImGui::TableNextColumn();
    const bool choosingPad = chosen && view.choosingPad;
    const PadCombo &pad = view.settings.keys.padOf(action);
    if (drawChoice(choosingPad ? texts.of(Text::pressButtons)
                               : (pad.isSet() ? comboWords(texts, pad) : std::string(kNoButton)),
                   std::string(infoOf(action).padSetting), choosingPad,
                   !padClash(view.settings, texts, action).empty())) {
        view.choosingKey = choosingPad ? std::nullopt : std::optional(action);
        view.choosingPad = true;
        view.padCapture = PadCapture(buttonsDown(view));
    }
    if (const std::string tip = comboTip(texts, pad, view.joystickNames); !tip.empty() && !choosingPad) {
        drawItemTooltip(tip);
    }
    return chosen && choose(view, action);
}

// Under Recenter View's row: whether the game's own recenter recenters the headset too, with what that is in a tooltip.
// Of VR only, which its name and the tooltip say, as there are no columns for the modes here. Whether the player
// changed it.
bool drawRecenterWithGame(SettingsView &view) {
    const std::string &tip = view.texts.of(Text::recenterHeadsetWithGameTip);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::Indent();
    ImGui::TextWrapped("%s", view.texts.of(Text::recenterHeadsetWithGame).c_str());
    ImGui::Unindent();
    drawItemTooltip(tip);
    ImGui::TableNextColumn();
    const bool changed = drawCheckbox("##recenter_headset_with_game", &view.settings.recenterHeadsetWithGame);
    drawItemTooltip(tip);
    return changed;
}

// Under the keys: how to choose buttons while the player does, otherwise the first clash.
void drawKeyNote(const SettingsView &view) {
    if (view.choosingKey && view.choosingPad) {
        ImGui::PushStyleColor(ImGuiCol_Text, kFaintText);
        ImGui::TextWrapped("%s", view.texts.of(Text::padHint).c_str());
        ImGui::PopStyleColor();
        return;
    }
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        std::string clash = keyClash(view.settings, view.keyLabels, view.texts, action);
        if (clash.empty()) {
            clash = padClash(view.settings, view.texts, action);
        }
        if (!clash.empty()) {
            ImGui::TextColored(kRed, "%s", clash.c_str());
            return;  // one at a time, to keep the window's size
        }
    }
}

// The mirrors' twelve keys: a row for each mirror, a column for each way it turns. Their keyboard combos only, to fit
// the window: controllers' buttons for them can be set in DirtTownAugmented.ini. Whether the player changed one.
bool drawMirrorKeys(SettingsView &view) {
    constexpr std::array<Text, 3> kMirrors{Text::leftMirror, Text::middleMirror, Text::rightMirror};
    constexpr std::array<Text, kMirrorWays> kWays{Text::mirrorWayLeft, Text::mirrorWayRight, Text::mirrorWayUp,
                                                  Text::mirrorWayDown};
    const Texts &texts = view.texts;
    drawHeading(texts.of(Text::headingMirrors));
    if (!ImGui::BeginTable("mirrors", 1 + kMirrorWays)) {
        return false;
    }
    ImGui::TableSetupColumn("mirror", ImGuiTableColumnFlags_WidthStretch);
    for (std::size_t way = 0; way < kMirrorWays; way++) {
        ImGui::TableSetupColumn(texts.of(kWays.at(way)).c_str(), ImGuiTableColumnFlags_WidthFixed,
                                scaled(kChoiceWidth));
    }
    ImGui::TableNextRow();
    for (std::size_t way = 0; way < kMirrorWays; way++) {
        ImGui::TableSetColumnIndex(static_cast<int>(way + 1));
        ImGui::TextColored(kFaintText, "%s", texts.of(kWays.at(way)).c_str());
    }
    bool changed = false;
    for (std::size_t mirror = 0; mirror < kMirrors.size(); mirror++) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(texts.of(kMirrors.at(mirror)).c_str());
        for (std::size_t way = 0; way < kMirrorWays; way++) {
            ImGui::TableNextColumn();
            const auto action = static_cast<KeyAction>(kFirstMirrorAction + mirror * kMirrorWays + way);
            const bool choosing = view.choosingKey == action && !view.choosingPad;
            if (drawChoice(choosing ? texts.of(Text::pressAKey) : keyOf(view.settings, view.keyLabels, action),
                           std::string(infoOf(action).setting), choosing,
                           !keyClash(view.settings, view.keyLabels, texts, action).empty())) {
                view.choosingKey = choosing ? std::nullopt : std::optional(action);
                view.choosingPad = false;
            }
            changed = (choosing && choose(view, action)) || changed;
        }
    }
    ImGui::EndTable();
    return changed;
}

bool drawKeys(SettingsView &view) {
    bool changed = false;
    if (ImGui::BeginTable("keys", 3)) {
        ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("keyboard", ImGuiTableColumnFlags_WidthFixed, scaled(kChoiceWidth));
        ImGui::TableSetupColumn("gamepad", ImGuiTableColumnFlags_WidthFixed, scaled(kChoiceWidth));
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(1);
        ImGui::TextColored(kFaintText, "%s", view.texts.of(Text::keyboard).c_str());
        ImGui::TableSetColumnIndex(2);
        ImGui::TextColored(kFaintText, "%s", view.texts.of(Text::gamepad).c_str());
        // The settings menu's key first, the one a player looks for (product owner, 2026-12-23), and the performance
        // view's after it; then the others in their order.
        changed = drawKeyRow(view, KeyAction::menu);
        changed = drawKeyRow(view, KeyAction::performance) || changed;
        for (std::size_t i = 0; i < kFirstMirrorAction; i++) {
            const auto action = static_cast<KeyAction>(i);
            if (action != KeyAction::menu && action != KeyAction::performance) {
                changed = drawKeyRow(view, action) || changed;
            }
            if (action == KeyAction::recenter) {
                changed = drawRecenterWithGame(view) || changed;
            }
        }
        ImGui::EndTable();
    }
    changed = drawMirrorKeys(view) || changed;
    drawKeyNote(view);
    ImGui::Spacing();
    if (drawPlainButton(view.texts.of(Text::resetKeybinds), -1.0f)) {
        view.settings.keys = ModKeys{};
        view.choosingKey.reset();
        changed = true;
    }
    return changed;
}

// What the monitor shows while the headset is worn, VR only. Whether the player changed it.
bool drawMonitorView(Settings &settings, const Texts &texts) {
    constexpr std::array<std::pair<MonitorView, Text>, 5> kChoices{{{MonitorView::eye, Text::monitorEye},
                                                                    {MonitorView::full, Text::monitorFull},
                                                                    {MonitorView::both, Text::monitorBoth},
                                                                    {MonitorView::streamer, Text::monitorStreamer},
                                                                    {MonitorView::none, Text::monitorNone}}};
    Text name = Text::monitorEye;
    for (const auto &[choice, text] : kChoices) {
        name = choice == settings.monitorView ? text : name;
    }
    drawRowName(texts.of(Text::monitorView), texts.of(Text::monitorViewTip));
    atColumn(PlayMode::vr);
    bool changed = false;
    const bool open = ImGui::BeginCombo("##monitor", texts.of(name).c_str());
    drawItemTooltip(texts.of(Text::monitorViewTip));
    if (open) {
        for (const auto &[choice, text] : kChoices) {
            if (ImGui::Selectable(texts.of(text).c_str(), choice == settings.monitorView) &&
                choice != settings.monitorView) {
                settings.monitorView = choice;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    drawFixedValue(PlayMode::desktop, kNotThere, texts.of(Text::vrOnlyTip));
    return changed;
}

// How the Streamer View's edges are smoothed, VR only, greyed out with another Spectator View. Whether the player chose
// another.
bool drawStreamerSmoothing(Settings &settings, const Texts &texts) {
    constexpr std::array<std::pair<Smoothing, Text>, 3> kChoices{
        {{Smoothing::off, Text::smoothOff}, {Smoothing::smaa, Text::smoothSmaa}, {Smoothing::taa, Text::smoothTaa}}};
    const GreyedOut greyed(settings.monitorView != MonitorView::streamer);
    Text name = Text::smoothOff;
    for (const auto &[choice, text] : kChoices) {
        name = choice == settings.streamerSmoothing ? text : name;
    }
    drawRowName(texts.of(Text::streamerSmoothing), texts.of(Text::streamerSmoothingTip));
    atColumn(PlayMode::vr);
    bool changed = false;
    const bool open = ImGui::BeginCombo("##streamer", texts.of(name).c_str());
    drawItemTooltip(texts.of(Text::streamerSmoothingTip));
    if (open) {
        for (const auto &[choice, text] : kChoices) {
            if (ImGui::Selectable(texts.of(text).c_str(), choice == settings.streamerSmoothing) &&
                choice != settings.streamerSmoothing) {
                settings.streamerSmoothing = choice;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    drawFixedValue(PlayMode::desktop, kNotThere, texts.of(Text::vrOnlyTip));
    return changed;
}

// The pace of the game's frames while the headset does not set it, the desktop's (also in VR with the headset off,
// which is the desktop): the Frame Rate Limit, the monitor's refresh rate, none, or one of the usual rates; in VR's
// column the headset, greyed. Whether the player changed it. A limit from the file that is not in the list is shown,
// and stays until another is chosen. monitorHz: 0 when it is not known, as in the launcher, which cannot tell the
// monitor the game will be on.
bool drawFrameRateLimit(Settings &settings, const Texts &texts, int monitorHz) {
    // Frames a second; 0: no limit.
    constexpr std::array<int, 10> kLimits{kMonitorFrameRate, 0, 30, 60, 72, 90, 120, 144, 165, 240};
    const auto limitName = [&texts, monitorHz](int limit) {
        if (limit == kMonitorFrameRate) {
            return monitorHz > 0
                       ? texts.of(Text::frameRateMonitorNow, {{.name = "rate", .value = std::to_string(monitorHz)}})
                       : texts.of(Text::frameRateMonitor);
        }
        return limit > 0 ? texts.of(Text::perfFrames, {{.name = "rate", .value = std::to_string(limit)}})
                         : texts.of(Text::frameRateOff);
    };
    std::array<std::string, kLimits.size()> limits{};
    std::size_t limit = kLimits.size();  // none of them
    for (std::size_t i = 0; i < kLimits.size(); i++) {
        limits.at(i) = limitName(kLimits.at(i));
        limit = kLimits.at(i) == settings.frameRateLimit ? i : limit;
    }
    drawRowName(texts.of(Text::frameRateLimit), texts.of(Text::frameRateLimitTip));
    drawFixedValue(PlayMode::vr, texts.of(Text::headsetPace), texts.of(Text::headsetPacesTip));
    atColumn(PlayMode::desktop);
    const std::optional<std::size_t> newLimit =
        drawList("##limit", limitName(settings.frameRateLimit), limits, limit, texts.of(Text::frameRateLimitTip));
    if (newLimit) {
        settings.frameRateLimit = kLimits.at(*newLimit);
    }
    return newLimit.has_value();
}

// The choices of a smoothing list, those this PC cannot run greyed, with why in a tooltip. Whether the player chose
// another.
bool drawSmoothingChoices(const SettingsView &view, std::span<const std::pair<Smoothing, Text>> choices,
                          Smoothing &chosen) {
    bool changed = false;
    for (const auto &[choice, text] : choices) {
        const std::optional<Text> why = whyNotHere(choice, view.upscalers);
        const ImGuiSelectableFlags flags = why ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None;
        if (ImGui::Selectable(view.texts.of(text).c_str(), choice == chosen, flags) && choice != chosen) {
            chosen = choice;
            changed = true;
        }
        if (why && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            drawTooltip(view.texts.of(*why));
        }
    }
    return changed;
}

// How the mod smooths the edges, in each mode: not at all, with SMAA, with its own smoothing over frames (TAA), with
// NVIDIA's DLAA or DLSS, on an NVIDIA RTX graphics card only, or with AMD's FSR, on any card. A list to choose from in
// each column, as twelve choices are more than a row holds. Whether the player chose another.
// A choice this PC cannot run, as an older settings file or another PC's may have, is shown greyed with why under it
// in its column, and stays the player's until they choose another: the mod then shows the game as it draws it, and
// says why in its log.
bool drawSmoothing(SettingsView &view) {
    const Texts &texts = view.texts;
    constexpr std::array<std::pair<Smoothing, Text>, 12> kChoices{
        {{Smoothing::off, Text::smoothOff},
         {Smoothing::smaa, Text::smoothSmaa},
         {Smoothing::taa, Text::smoothTaa},
         {Smoothing::dlaa, Text::smoothDlaa},
         {Smoothing::dlssUltra, Text::smoothDlssUltra},
         {Smoothing::dlssQuality, Text::smoothDlssQuality},
         {Smoothing::dlssBalanced, Text::smoothDlssBalanced},
         {Smoothing::dlssPerformance, Text::smoothDlssPerformance},
         {Smoothing::fsrNative, Text::smoothFsrNative},
         {Smoothing::fsrQuality, Text::smoothFsrQuality},
         {Smoothing::fsrBalanced, Text::smoothFsrBalanced},
         {Smoothing::fsrPerformance, Text::smoothFsrPerformance}}};
    drawRowName(texts.of(Text::smoothEdges), texts.of(Text::smoothEdgesTip));
    bool changed = false;
    for (const PlayMode mode : kModes) {
        Smoothing &chosen = view.settings.modes[mode].smoothing;
        Text name = Text::smoothOff;
        for (const auto &[choice, text] : kChoices) {
            name = choice == chosen ? text : name;
        }
        const bool cannot = whyNotHere(chosen, view.upscalers).has_value();
        atColumn(mode);
        ImGui::PushID(static_cast<int>(mode));
        if (cannot) {
            ImGui::PushStyleColor(ImGuiCol_Text, kFaintText);
        }
        const bool open = ImGui::BeginCombo("##smoothing", texts.of(name).c_str());
        if (cannot) {
            ImGui::PopStyleColor();
        }
        if (open) {
            changed = drawSmoothingChoices(view, kChoices, chosen) || changed;
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }
    bool noted = false;
    for (const PlayMode mode : kModes) {
        const std::optional<Text> cannot = whyNotHere(view.settings.modes[mode].smoothing, view.upscalers);
        if (!cannot) {
            continue;
        }
        if (noted) {
            ImGui::SameLine(columnX(mode));
        } else {
            ImGui::SetCursorPosX(columnX(mode));
        }
        noted = true;
        ImGui::PushTextWrapPos(columnX(mode) + scaled(kColumnWidth));
        ImGui::TextColored(kRed, "%s", texts.of(*cannot).c_str());
        ImGui::PopTextWrapPos();
    }
    return changed;
}

// The width of the black ink along the edges of things, one slider a mode for vehicles, terrain and foliage, and
// everything else (shareOutline). Where these differ, by their own sliders under Advanced, it says so in the place of
// a number, from their middle, until the player moves it. Whether the player did.
bool drawOutlineWidth(SettingsView &view) {
    constexpr int kTypes = 3;
    const Texts &texts = view.texts;
    drawRowName(texts.of(Text::outlineInk), texts.of(Text::outlineInkTip));
    bool changed = false;
    for (const PlayMode mode : kModes) {
        ModeSettings &settings = view.settings.modes[mode];
        const std::optional<int> shared = sharedOutline(settings);
        int width = shared.value_or((settings.outlineMachines + settings.outlineNature + settings.outlineInk) / kTypes);
        atColumn(mode);
        ImGui::PushID(static_cast<int>(mode));
        // Mixed, no handle: there is no one width for it to stand at, and it would cover the word.
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, shared ? ImGui::GetStyleColorVec4(ImGuiCol_SliderGrab) : ImVec4{});
        const bool moved =
            drawNumberSlider(view, "##outlines", width, {kLeastOutline, kMostOutline}, kPercentUnit,
                             texts.of(Text::outlineInkTip), shared ? std::string() : texts.of(Text::outlineMixed));
        ImGui::PopStyleColor();
        if (moved) {
            shareOutline(settings, width);
            changed = true;
        }
        ImGui::PopID();
    }
    return changed;
}

// The game's outlines by type, each slider for one type alone (product owner, 2026-12-23), in each mode: the black
// ink along the edges of things, with a width for machines, the ground and nature, everything else and around grade
// sticks; the white edge of what the player is about to use; the game's coloured highlights. What each covers in a
// tooltip. Whether the player changed one.
bool drawOutlines(SettingsView &view) {
    const Texts &texts = view.texts;
    constexpr std::pair<int, int> kBounds{kLeastOutline, kMostOutline};

    struct Row {
        Text name;
        Text covers;
        int ModeSettings::*width;
    };

    constexpr std::array<Row, 6> kRows{
        {{Text::outlineInkMachines, Text::outlineInkMachinesTip, &ModeSettings::outlineMachines},
         {Text::outlineInkNature, Text::outlineInkNatureTip, &ModeSettings::outlineNature},
         {Text::outlineInkOther, Text::outlineInkOtherTip, &ModeSettings::outlineInk},
         {Text::outlineInkSticks, Text::outlineInkSticksTip, &ModeSettings::outlineSticks},
         {Text::outlineWhite, Text::outlineWhiteTip, &ModeSettings::outlineWhite},
         {Text::outlineColour, Text::outlineColourTip, &ModeSettings::outlineColour}}};
    drawHeading(texts.of(Text::headingOutlines));
    bool changed = false;
    for (const Row &row : kRows) {
        changed = drawModeSlider(view, texts.of(row.name), texts.of(row.covers), row.width, kBounds) || changed;
    }
    return changed;
}

// How the renderer draws both eyes, VR only: a choice with a tooltip for each. Whether the player changed it.
bool drawEyeDrawing(Settings &settings, const Texts &texts) {
    struct Choice {
        EyeDrawing drawing;
        Text name;
        Text tip;
    };

    constexpr std::array<Choice, 3> kChoices{{{EyeDrawing::twoRuns, Text::eyeDrawingTwo, Text::eyeDrawingTwoTip},
                                              {EyeDrawing::sameCamera, Text::eyeDrawingSame, Text::eyeDrawingSameTip},
                                              {EyeDrawing::oneRun, Text::eyeDrawingOne, Text::eyeDrawingOneTip}}};
    Text name = Text::eyeDrawingTwo;
    for (const Choice &choice : kChoices) {
        name = choice.drawing == settings.eyeDrawing ? choice.name : name;
    }
    drawRowName(texts.of(Text::eyeDrawing), texts.of(Text::eyeDrawingTip));
    atColumn(PlayMode::vr);
    const bool open = ImGui::BeginCombo("##eyes", texts.of(name).c_str());
    drawItemTooltip(texts.of(Text::eyeDrawingTip));
    bool changed = false;
    if (open) {
        for (const Choice &choice : kChoices) {
            if (ImGui::Selectable(texts.of(choice.name).c_str(), choice.drawing == settings.eyeDrawing) &&
                choice.drawing != settings.eyeDrawing) {
                settings.eyeDrawing = choice.drawing;
                changed = true;
            }
            drawItemTooltip(texts.of(choice.tip));
        }
        ImGui::EndCombo();
    }
    drawFixedValue(PlayMode::desktop, kNotThere, texts.of(Text::vrOnlyTip));
    return changed;
}

// Frame timing (product owner, 2026-12-23), to compare in the headset with the performance view:
// each a choice the game takes at once, VR only, but the headset's own queue. Whether the player changed one.
bool drawFrameTiming(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    const std::string &vrOnly = texts.of(Text::vrOnlyTip);
    drawHeading(texts.of(Text::headingFrameTiming));
    bool changed = drawVrSwitch(view, texts.of(Text::steadyClock), texts.of(Text::steadyClockTip), settings.steadyClock,
                                false, vrOnly);
    changed = drawVrSwitch(view, texts.of(Text::waitAtFrameEnd), texts.of(Text::waitAtFrameEndTip),
                           settings.waitAtFrameEnd, false, vrOnly) ||
              changed;
    changed = drawVrSwitch(view, texts.of(Text::ownQueue), texts.of(Text::ownQueueTip), settings.ownHeadsetQueue, false,
                           vrOnly, true) ||
              changed;
    changed = drawEyeDrawing(settings, texts) || changed;
    return changed;
}

// The player's dominant eye, VR only: the monitor shows it, and aiming on foot comes from it. Whether the player chose
// the other.
bool drawDominantEye(Settings &settings, const Texts &texts) {
    drawRowName(texts.of(Text::dominantEye), texts.of(Text::dominantEyeTip));
    ImGui::SameLine(columnX(PlayMode::vr));
    int eye = settings.rightEyeDominant ? 1 : 0;
    bool changed = ImGui::RadioButton(texts.of(Text::leftEye).c_str(), &eye, 0);
    ImGui::SameLine();
    changed = ImGui::RadioButton(texts.of(Text::rightEye).c_str(), &eye, 1) || changed;
    settings.rightEyeDominant = eye == 1;
    drawFixedValue(PlayMode::desktop, kNotThere, texts.of(Text::vrOnlyTip));
    return changed;
}

// The button that puts a tab's settings back to their defaults, greyed out when they are there. Whether it was pressed.
bool drawResetGroup(SettingsView &view, AdvancedGroup group) {
    const GreyedOut greyed(advancedChanges(view.settings, group) == 0);
    if (!drawPlainButton(view.texts.of(Text::resetAdvanced))) {
        return false;
    }
    resetAdvanced(view.settings, group);
    return true;
}

// The part of the Graphics tab closed at first, under its other settings: those few players need to change, for special
// cases and to find out what suits a PC. draw: its rows; whether the player changed one. Open or closed is kept.
// Closed, its heading says how many of them are not at their defaults, so that they are not forgotten; under them, a
// button puts them back. Whether the player changed anything.
template <class Draw>
bool drawAdvanced(SettingsView &view, Draw draw) {
    const Texts &texts = view.texts;
    Settings &settings = view.settings;
    const int changes = advancedChanges(settings, AdvancedGroup::graphics);
    const bool tells = changes > 0 && !settings.showAdvanced;
    const std::string title =
        tells ? texts.of(Text::advancedChanged, {{.name = "count", .value = std::to_string(changes)}})
              : texts.of(Text::advanced);
    bool changed = drawFold(title, "advanced", settings.showAdvanced);
    drawItemTooltip(texts.of(Text::advancedTip));
    if (!settings.showAdvanced) {
        return changed;
    }
    changed = draw() || changed;
    ImGui::Spacing();
    return drawResetGroup(view, AdvancedGroup::graphics) || changed;
}

// The mod's Render Scale, VR only. Whether the player changed it.
bool drawResolution(SettingsView &view) {
    const Texts &texts = view.texts;
    drawRowName(texts.of(Text::resolution), texts.of(Text::resolutionTip));
    atColumn(PlayMode::vr);
    const bool moved =
        drawNumberSlider(view, "##resolution", view.settings.resolution, {kLeastResolution, kMostResolution},
                         kPercentUnit, texts.of(Text::resolutionTip));
    // In the running game once the slider is let go: the game makes its pictures again at each size.
    const bool changed = view.started ? ImGui::IsItemDeactivatedAfterEdit() : moved;
    drawFixedValue(PlayMode::desktop, kNotThere, texts.of(Text::vrOnlyTip));
    return changed;
}

// The Graphics tab's rows under Advanced. Whether the player changed one.
bool drawAdvancedGraphics(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    bool changed = false;
    {
        const GreyedOut greyed(!settings.improvedMirrors);  // the game's own mirrors have the game's own width
        // Taken at once, also while the slider is dragged: the mod shows the mirrors' width itself.
        changed = drawModeSlider(view, texts.of(Text::mirrorView), texts.of(Text::mirrorViewTip),
                                 &ModeSettings::mirrorView, {kLeastMirrorView, kMostMirrorView});
    }
    changed = drawVrSwitch(view, texts.of(Text::lensMask), texts.of(Text::lensMaskTip), settings.lensMask, false,
                           texts.of(Text::vrOnlyTip)) ||
              changed;
    changed = drawSharedSwitch(view, texts.of(Text::anisotropic), settings.anisotropic, true) || changed;
    changed = drawFrameTiming(view) || changed;
    changed = drawOutlines(view) || changed;
    return changed;
}

// The Graphics tab: what the picture is made of, in VR and on the desktop. Whether the player changed one.
bool drawGraphics(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    drawColumnHeads(view);
    bool changed = drawSmoothing(view);
    changed = drawResolution(view) || changed;
    changed = drawSharedSwitch(view, texts.of(Text::improvedMirrors), settings.improvedMirrors, true,
                               Text::improvedMirrorsTip) ||
              changed;
    changed = drawModeSwitch(view, texts.of(Text::sharperShadows), &ModeSettings::sharperShadows, false,
                             texts.of(Text::sharperShadowsTip)) ||
              changed;
    changed = drawOutlineWidth(view) || changed;
    changed = drawFrameRateLimit(settings, texts, view.monitorHz) || changed;
    changed = drawMonitorView(settings, texts) || changed;
    changed = drawStreamerSmoothing(settings, texts) || changed;
    changed =
        drawSharedSwitch(view, withKey(texts, Text::performanceView, settings, view.keyLabels, KeyAction::performance),
                         settings.performanceView, false, Text::performanceViewTip) ||
        changed;
    return drawAdvanced(view, [&view] { return drawAdvancedGraphics(view); }) || changed;
}

// In the mod's menu, where the player is now: the camera offset there and the mirrors' turns, each with a button that
// puts them back. Nothing changes in the settings here: the mod does it, from the place's flags.
void drawPlace(CurrentPlace &place, const Texts &texts) {
    drawHeading(texts.of(Text::headingCurrent,
                         {{.name = "name", .value = place.machine.empty() ? texts.of(Text::onFoot) : place.machine}}));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(
        texts.of(Text::offsetNow, {{.name = "offset", .value = offsetWords(texts, place.offset)}}).c_str());
    ImGui::SameLine();
    place.resetOffset = drawPlainButton(texts.of(Text::resetOffset));
    if (!place.hasMirrors) {
        return;
    }
    constexpr std::array<Text, 3> kMirrors{Text::leftMirror, Text::middleMirror, Text::rightMirror};
    for (std::size_t i = 0; i < kMirrors.size(); i++) {
        ImGui::TextUnformatted(
            texts
                .of(Text::messageMirrors,
                    {{.name = "mirror", .value = texts.of(kMirrors.at(i))},
                     {.name = "turn", .value = turnWords(texts, place.mirrors.at(i).x, place.mirrors.at(i).y)}})
                .c_str());
    }
    // The mirrors' turns are kept apart for VR and the desktop: the button names the mode whose turns it puts back.
    const Text mode = place.mode == PlayMode::vr ? Text::playModeVr : Text::playModeDesktop;
    place.resetMirrors = drawPlainButton(texts.of(Text::resetMirrors, {{.name = "mode", .value = texts.of(mode)}}));
}

// What the last VR session, or this one, tells about the refresh rate and the settings that suit the PC; faint while
// there is nothing to tell yet. Only words: it changes nothing.
void drawAdvice(const Advice &advice, const Texts &texts) {
    drawHeading(texts.of(Text::headingAdvice));
    ImGui::PushStyleColor(ImGuiCol_Text, advice.state == Advice::State::ready ? kText : kFaintText);
    for (const std::string &line : adviceLines(advice, texts)) {
        ImGui::TextWrapped("%s", line.c_str());
    }
    ImGui::PopStyleColor();
}

// The dampings of first or of third person, a slider for each and each mode. Whether the player changed one.
bool drawDampings(SettingsView &view, bool third) {
    struct Row {
        Text name;
        Text tip;
    };

    constexpr std::size_t kRows = 4;  // of each view, in the order of kDampings
    constexpr std::array<Row, kRows> kNames{{{.name = Text::turnOnFoot, .tip = Text::turnDampingTip},
                                             {.name = Text::bumpOnFoot, .tip = Text::bumpDampingTip},
                                             {.name = Text::turnDriving, .tip = Text::turnDampingTip},
                                             {.name = Text::bumpDriving, .tip = Text::bumpInCabTip}}};
    static_assert(kDampings.size() == 2 * kRows);
    const Texts &texts = view.texts;
    drawHeading(texts.of(third ? Text::headingThirdDamping : Text::headingFirstDamping));
    if (third) {
        drawItemTooltip(texts.of(Text::headingThirdDampingTip));
    }
    ImGui::PushID(third ? "third" : "first");
    bool changed = false;
    for (std::size_t i = 0; i < kRows; i++) {
        const DampingSetting &damping = kDampings.at(i + (third ? kRows : 0));
        const Text tip = third && kNames.at(i).tip == Text::bumpInCabTip ? Text::bumpDampingTip : kNames.at(i).tip;
        changed = drawModeSlider(view, texts.of(kNames.at(i).name), texts.of(tip), damping.field,
                                 {kNoDamping, damping.most}, i % 2 == 0 ? kTurnUnit : kBumpUnit) ||
                  changed;
    }
    ImGui::PopID();
    return changed;
}

// The Camera tab. Whether the player changed something. Vertical Look on Foot can be chosen with first person off at
// the start, as its key turns it on in play (product owner, 2026-12-23), and is VR's: on the desktop the mouse always
// tilts the view (StereoView::renderFlat).
bool drawCamera(SettingsView &view) {
    const Texts &texts = view.texts;
    drawColumnHeads(view);
    bool changed = drawVrSwitch(view, texts.of(Text::lookUpOnFoot), {}, view.settings.lookUpOnFoot, true,
                                texts.of(Text::desktopLooksUpTip));
    changed = drawVrSwitch(view, texts.of(Text::soundFollowsHead), texts.of(Text::soundFollowsHeadTip),
                           view.settings.soundFollowsHead, false, texts.of(Text::vrOnlyTip)) ||
              changed;
    changed = drawModeSwitch(view, texts.of(Text::mouseLook), &ModeSettings::mouseLook, true) || changed;
    changed = drawModeSwitch(view, texts.of(Text::hideDriver), &ModeSettings::hideDriver, true,
                             texts.of(Text::hideDriverTip)) ||
              changed;
    changed = drawDampings(view, false) || changed;
    changed = drawDampings(view, true) || changed;
    ImGui::Spacing();
    return drawResetGroup(view, AdvancedGroup::camera) || changed;
}

// The Comfort tab: how the player sits, looks and walks, in VR and on the desktop, and under it the recommendations.
// Whether the player changed one.
bool drawComfort(SettingsView &view) {
    drawColumnHeads(view);
    bool changed = drawViewOptions(view);
    changed = drawDominantEye(view.settings, view.texts) || changed;
    if (view.place) {
        drawPlace(*view.place, view.texts);
    }
    drawAdvice(view.advice, view.texts);
    return changed;
}

// The Quality of Life tab: what it is for, then small helps for the game itself, not for VR or the desktop alone
// (product owner, 2026-12-28: they "will probably go away at some point when the game fixes it"). Whether the player
// changed one.
bool drawQualityOfLife(SettingsView &view) {
    const Texts &texts = view.texts;
    ImGui::PushStyleColor(ImGuiCol_Text, kFaintText);
    ImGui::TextWrapped("%s", texts.of(Text::qualityOfLifeNote).c_str());
    ImGui::PopStyleColor();
    ImGui::Spacing();
    return drawSharedSwitch(view, texts.of(Text::noGettingInWithChain), view.settings.noGettingInWithChain, false,
                            Text::noGettingInWithChainTip);
}

constexpr std::array<std::pair<SettingsTab, Text>, kSettingsTabs> kTabs{
    {{SettingsTab::comfort, Text::tabComfort},
     {SettingsTab::camera, Text::tabCamera},
     {SettingsTab::graphics, Text::tabGraphics},
     {SettingsTab::keybinds, Text::tabKeybinds},
     {SettingsTab::qualityOfLife, Text::tabQualityOfLife}}};
// Pixels at 100 %, to the sides of a tab's name: the launcher has the list of the VR software in the same row.
constexpr float kTabPadding = 16.0f;
constexpr float kTabLine = 2.0f;  // under the tabs, yellow under the one shown

}  // namespace

float drawTabNames(SettingsView &view) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {scaled(kTabPadding), scaled(kTallPadding)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, 0.0f});
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    float bottom = corner.y;
    for (const auto &[tab, text] : kTabs) {
        const bool shown = view.tab == tab;
        const BoldText bold;
        if (drawLink(view.texts.of(text).c_str(), shown ? kYellow : kFaintText) && !shown) {
            view.tab = tab;
            view.choosingKey.reset();
        }
        const ImVec2 from = ImGui::GetItemRectMin();
        const ImVec2 end = ImGui::GetItemRectMax();
        bottom = end.y;
        ImGui::GetWindowDrawList()->AddRectFilled({from.x, end.y}, {end.x, end.y + scaled(kTabLine)},
                                                  ImGui::GetColorU32(shown ? kYellow : kRaised));
        ImGui::SameLine();
    }
    const float after = ImGui::GetCursorScreenPos().x;
    ImGui::GetWindowDrawList()->AddRectFilled({after, bottom}, {corner.x + width, bottom + scaled(kTabLine)},
                                              ImGui::GetColorU32(kRaised));
    ImGui::NewLine();
    ImGui::PopStyleVar(2);
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f)});
    return after - corner.x;
}

// The tab shown. Whether the player changed an option.
bool drawTab(SettingsView &view) {
    switch (view.tab) {
        case SettingsTab::camera:
            return drawCamera(view);
        case SettingsTab::graphics:
            return drawGraphics(view);
        case SettingsTab::keybinds:
            return drawKeys(view);
        case SettingsTab::qualityOfLife:
            return drawQualityOfLife(view);
        case SettingsTab::comfort:
            break;
    }
    return drawComfort(view);
}

std::string keyText(const SettingsView &view, KeyAction action) {
    return keyOf(view.settings, view.keyLabels, action);
}

bool drawMenuWindow(SettingsView &view, const std::string &hint) {
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    ImGui::Begin("menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    drawTabNames(view);
    const ImGuiStyle &style = ImGui::GetStyle();
    const float room = ImGui::GetWindowHeight() - style.WindowPadding.y - ImGui::GetTextLineHeightWithSpacing() -
                       style.ItemSpacing.y - ImGui::GetCursorPosY();
    bool changed = false;
    // The keyboard and the gamepad go from the tabs' names to the tab's settings and back.
    if (ImGui::BeginChild("tab", {0.0f, room}, ImGuiChildFlags_NavFlattened)) {
        changed = drawTab(view);
        view.tabScrolls = ImGui::GetScrollMaxY() > 0.0f;
    }
    ImGui::EndChild();
    ImGui::TextColored(kFaintText, "%s", hint.c_str());
    ImGui::End();
    return changed;
}

}  // namespace dtvr::settings_ui
