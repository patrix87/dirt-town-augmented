// settings_tabs.cpp - the Comfort, Graphics and Controls tabs, drawn with Dear ImGui.
#include "settings_ui/settings_tabs.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <imgui.h>
#include "common/keys.h"
#include "settings_ui/key_capture.h"
#include "settings_ui/style.h"

namespace dtvr::settings_ui {
namespace {

// Pixels at 100 %.
constexpr float kChoiceWidth = 130.0f;  // a key combo's or gamepad buttons' button
constexpr float kNameWidth = 210.0f;    // the name of a slider or a list in a tab, to its left; the longest fits
constexpr float kListWidth = 320.0f;    // a slider or a list in a tab; the longest choice fits in every language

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

// Whether the player changed one. The options of first person on foot can be chosen with it off at the start, as its
// key turns it on in play (product owner, 2026-12-23).
bool drawViewOptions(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    const KeyLabels &labels = view.keyLabels;
    bool changed = ImGui::Checkbox(
        withKey(texts, Text::firstPersonView, settings, labels, KeyAction::firstPerson).c_str(), &settings.firstPerson);
    changed = ImGui::Checkbox(texts.of(Text::lookUpOnFoot).c_str(), &settings.lookUpOnFoot) || changed;
    changed = ImGui::Checkbox(withKey(texts, Text::horizonLock, settings, labels, KeyAction::horizon).c_str(),
                              &settings.levelHorizon) ||
              changed;
    changed = ImGui::Checkbox(texts.of(Text::mouseLook).c_str(), &settings.mouseLook) || changed;
    changed = ImGui::Checkbox(texts.of(Text::hideDriver).c_str(), &settings.hideDriver) || changed;
    changed = ImGui::Checkbox(texts.of(Text::seatBounces).c_str(), &settings.seatTravel) || changed;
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

// The same for its gamepad buttons, which only the mod's own actions can share.
std::string padClash(const Settings &settings, const Texts &texts, KeyAction action) {
    const PadCombo &combo = settings.keys.padOf(action);
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto other = static_cast<KeyAction>(i);
        if (combo.isSet() && other != action && settings.keys.padOf(other) == combo) {
            return texts.of(Text::keyUsedTwice, {{.name = "key", .value = padText(combo)},
                                                 {.name = "action", .value = texts.of(infoOf(other).title)}});
        }
    }
    return {};
}

constexpr std::string_view kNoButton = "-";  // an action without gamepad buttons

// A button that shows a key combo or gamepad buttons, yellow while the player chooses them, red when they clash.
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
    std::optional<PadCombo> combo = view.padCapture.update(padButtonsDown());
    if (clearPressed()) {
        combo = PadCombo{};
    }
    if (combo) {
        view.settings.keys.set(action, *combo);
        view.choosingKey.reset();
    }
    return combo.has_value();
}

// One row: what the action does, its key combo, its gamepad buttons. Pressing one, the player chooses it anew.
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
    if (drawChoice(choosingPad ? texts.of(Text::pressButtons) : (pad.isSet() ? padText(pad) : std::string(kNoButton)),
                   std::string(infoOf(action).padSetting), choosingPad,
                   !padClash(view.settings, texts, action).empty())) {
        view.choosingKey = choosingPad ? std::nullopt : std::optional(action);
        view.choosingPad = true;
        view.padCapture = PadCapture(padButtonsDown());
    }
    return chosen && choose(view, action);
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
// the window: gamepad buttons for them can be set in DirtTownAugmented.ini. Whether the player changed one.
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
        }
        ImGui::EndTable();
    }
    changed = drawMirrorKeys(view) || changed;
    drawKeyNote(view);
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    if (ImGui::Button(view.texts.of(Text::resetKeybinds).c_str(), {-1.0f, 0.0f})) {
        view.settings.keys = ModKeys{};
        view.choosingKey.reset();
        changed = true;
    }
    ImGui::PopStyleColor(3);
    return changed;
}

// The name of the slider or the list drawn next, to its left, all of them starting in one column.
void drawName(const std::string &name) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name.c_str());
    ImGui::SameLine(scaled(kNameWidth));
    ImGui::SetNextItemWidth(scaled(kListWidth));
}

// What the monitor shows while the headset is worn. Whether the player changed it.
bool drawMonitorView(Settings &settings, const Texts &texts) {
    constexpr std::array<std::pair<MonitorView, Text>, 3> kChoices{{{MonitorView::eye, Text::monitorEye},
                                                                    {MonitorView::both, Text::monitorBoth},
                                                                    {MonitorView::none, Text::monitorNone}}};
    Text name = Text::monitorEye;
    for (const auto &[choice, text] : kChoices) {
        name = choice == settings.monitorView ? text : name;
    }
    drawName(texts.of(Text::monitorView));
    if (!ImGui::BeginCombo("##monitor", texts.of(name).c_str())) {
        return false;
    }
    bool changed = false;
    for (const auto &[choice, text] : kChoices) {
        if (ImGui::Selectable(texts.of(text).c_str(), choice == settings.monitorView) &&
            choice != settings.monitorView) {
            settings.monitorView = choice;
            changed = true;
        }
    }
    ImGui::EndCombo();
    return changed;
}

// A list of choices as wide as its longest one (or as the choice shown, which may be none of them), with what it does
// in a tooltip: the index of the choice the player made, when another than current.
std::optional<std::size_t> drawList(const char *label, const std::string &shown, std::span<const std::string> names,
                                    std::size_t current, const std::string &tip) {
    float widest = ImGui::CalcTextSize(shown.c_str()).x;
    for (const std::string &name : names) {
        widest = std::max(widest, ImGui::CalcTextSize(name.c_str()).x);
    }
    ImGui::SetNextItemWidth(widest + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetFrameHeight());
    const bool open = ImGui::BeginCombo(label, shown.c_str());
    ImGui::SetItemTooltip("%s", tip.c_str());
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

// The pace of the game's frames while the headset does not set it (on the desktop, and in VR with the headset off), in
// one row, as the tab has room for one more: the Frame Rate Limit, from the usual refresh rates, and V-Sync. Whether
// the player changed one. A limit from the file that is not in the list is shown, and stays until another is chosen.
bool drawFramePace(Settings &settings, const Texts &texts) {
    constexpr std::array<int, 9> kLimits{0, 30, 60, 72, 90, 120, 144, 165, 240};  // frames a second; 0: no limit
    constexpr std::array<std::pair<Vsync, Text>, 3> kVsyncs{
        {{Vsync::game, Text::vsyncGame}, {Vsync::on, Text::vsyncOn}, {Vsync::off, Text::vsyncOff}}};
    const auto limitName = [&texts](int limit) {
        return limit > 0 ? texts.of(Text::perfFrames, {{.name = "rate", .value = std::to_string(limit)}})
                         : texts.of(Text::frameRateOff);
    };
    std::array<std::string, kLimits.size()> limits{};
    std::size_t limit = kLimits.size();  // none of them
    for (std::size_t i = 0; i < kLimits.size(); i++) {
        limits.at(i) = limitName(kLimits.at(i));
        limit = kLimits.at(i) == settings.frameRateLimit ? i : limit;
    }
    drawName(texts.of(Text::frameRateLimit));
    const std::optional<std::size_t> newLimit =
        drawList("##limit", limitName(settings.frameRateLimit), limits, limit, texts.of(Text::frameRateLimitTip));
    if (newLimit) {
        settings.frameRateLimit = kLimits.at(*newLimit);
    }
    std::array<std::string, kVsyncs.size()> vsyncs{};
    std::size_t vsync = 0;
    for (std::size_t i = 0; i < kVsyncs.size(); i++) {
        vsyncs.at(i) = texts.of(kVsyncs.at(i).second);
        vsync = kVsyncs.at(i).first == settings.vsync ? i : vsync;
    }
    ImGui::SameLine(0.0f, scaled(kPadding));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(texts.of(Text::vsync).c_str());
    ImGui::SetItemTooltip("%s", texts.of(Text::vsyncTip).c_str());
    ImGui::SameLine();
    const std::optional<std::size_t> newVsync =
        drawList("##vsync", vsyncs.at(vsync), vsyncs, vsync, texts.of(Text::vsyncTip));
    if (newVsync) {
        settings.vsync = kVsyncs.at(*newVsync).first;
    }
    return newLimit.has_value() || newVsync.has_value();
}

// The choices of the smoothing list, those this PC cannot run greyed, with why in a tooltip. Whether the player chose
// another.
bool drawSmoothingChoices(SettingsView &view, std::span<const std::pair<Smoothing, Text>> choices) {
    bool changed = false;
    for (const auto &[choice, text] : choices) {
        const std::optional<Text> why = whyNotHere(choice, view.upscalers);
        const ImGuiSelectableFlags flags = why ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None;
        if (ImGui::Selectable(view.texts.of(text).c_str(), choice == view.settings.smoothing, flags) &&
            choice != view.settings.smoothing) {
            view.settings.smoothing = choice;
            changed = true;
        }
        if (why && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", view.texts.of(*why).c_str());
        }
    }
    return changed;
}

// How the mod smooths the edges: not at all, with SMAA, with its own smoothing over frames (TAA), with NVIDIA's DLAA
// or DLSS, on an NVIDIA RTX graphics card only, or with AMD's FSR, on any card. A list to choose from, as twelve
// choices are more than a row holds. Whether the player chose another.
// A choice this PC cannot run, as an older settings file or another PC's may have, is shown greyed with why under it,
// and stays the player's until they choose another: the mod then shows the game as it draws it, and says why in its
// log.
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
    Text name = Text::smoothOff;
    for (const auto &[choice, text] : kChoices) {
        name = choice == view.settings.smoothing ? text : name;
    }
    const std::optional<Text> cannot = whyNotHere(view.settings.smoothing, view.upscalers);
    drawName(texts.of(Text::smoothEdges));
    if (cannot) {
        ImGui::PushStyleColor(ImGuiCol_Text, kFaintText);
    }
    const bool open = ImGui::BeginCombo("##smoothing", texts.of(name).c_str());
    if (cannot) {
        ImGui::PopStyleColor();
    }
    const bool changed = open && drawSmoothingChoices(view, kChoices);
    if (open) {
        ImGui::EndCombo();
    }
    if (cannot && !changed) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + scaled(kNameWidth));
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", texts.of(*cannot).c_str());
        ImGui::PopStyleColor();
    }
    return changed;
}

// One type of the game's outlines: its name and its width, with what it covers in a tooltip over either. Whether the
// player changed it.
bool drawOutlineWidth(const Texts &texts, Text name, Text covers, int &percent) {
    ImGui::PushID(static_cast<int>(name));
    drawName(texts.of(name));
    const std::string &tip = texts.of(covers);
    // The name was drawn before drawName set the slider's width, so it is the item before last: its own tooltip.
    const bool nameHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip);
    const bool changed =
        ImGui::SliderInt("##width", &percent, kLeastOutline, kMostOutline, "%d %%", ImGuiSliderFlags_AlwaysClamp);
    if (nameHovered) {
        ImGui::SetTooltip("%s", tip.c_str());
    }
    ImGui::SetItemTooltip("%s", tip.c_str());
    ImGui::PopID();
    return changed;
}

// The game's outlines by type, each slider for one type alone (product owner, 2026-12-23): the black ink along the
// edges of things, with a width for machines, the ground and nature, around grade sticks and everything else, under
// its name; the white edge of what the player is about to use; the game's coloured highlights. Whether the player
// changed one.
bool drawOutlines(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    constexpr float kInkIndent = 16.0f;  // pixels at 100 %, of the black ink's types under its name
    drawHeading(texts.of(Text::headingOutlines));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(texts.of(Text::outlineInk).c_str());
    ImGui::Indent(scaled(kInkIndent));
    bool changed =
        drawOutlineWidth(texts, Text::outlineInkMachines, Text::outlineInkMachinesTip, settings.outlineMachines);
    changed =
        drawOutlineWidth(texts, Text::outlineInkNature, Text::outlineInkNatureTip, settings.outlineNature) || changed;
    changed =
        drawOutlineWidth(texts, Text::outlineInkSticks, Text::outlineInkSticksTip, settings.outlineSticks) || changed;
    changed = drawOutlineWidth(texts, Text::outlineInkOther, Text::outlineInkOtherTip, settings.outlineInk) || changed;
    ImGui::Unindent(scaled(kInkIndent));
    changed = drawOutlineWidth(texts, Text::outlineWhite, Text::outlineWhiteTip, settings.outlineWhite) || changed;
    changed = drawOutlineWidth(texts, Text::outlineColour, Text::outlineColourTip, settings.outlineColour) || changed;
    return changed;
}

// How the renderer draws both eyes, a choice with a tooltip for each. Whether the player changed it.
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
    drawName(texts.of(Text::eyeDrawing));
    const bool open = ImGui::BeginCombo("##eyes", texts.of(name).c_str());
    ImGui::SetItemTooltip("%s", texts.of(Text::eyeDrawingTip).c_str());
    if (!open) {
        return false;
    }
    bool changed = false;
    for (const Choice &choice : kChoices) {
        if (ImGui::Selectable(texts.of(choice.name).c_str(), choice.drawing == settings.eyeDrawing) &&
            choice.drawing != settings.eyeDrawing) {
            settings.eyeDrawing = choice.drawing;
            changed = true;
        }
        ImGui::SetItemTooltip("%s", texts.of(choice.tip).c_str());
    }
    ImGui::EndCombo();
    return changed;
}

// The experiments of frame timing (product owner, 2026-12-23), to compare in the headset with the performance view:
// each a choice the game takes at once, VR only, which its tooltip says. Whether the player changed one.
bool drawFrameTiming(Settings &settings, const Texts &texts) {
    drawHeading(texts.of(Text::headingFrameTiming));
    bool changed = ImGui::Checkbox(texts.of(Text::steadyClock).c_str(), &settings.steadyClock);
    ImGui::SetItemTooltip("%s", texts.of(Text::steadyClockTip).c_str());
    changed = ImGui::Checkbox(texts.of(Text::waitAtFrameEnd).c_str(), &settings.waitAtFrameEnd) || changed;
    ImGui::SetItemTooltip("%s", texts.of(Text::waitAtFrameEndTip).c_str());
    changed = drawEyeDrawing(settings, texts) || changed;
    return changed;
}

// The player's dominant eye: the monitor shows it, and aiming on foot comes from it. Whether the player chose the
// other.
bool drawDominantEye(Settings &settings, const Texts &texts) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(texts.of(Text::dominantEye).c_str());
    ImGui::SameLine();
    int eye = settings.rightEyeDominant ? 1 : 0;
    bool changed = ImGui::RadioButton(texts.of(Text::leftEye).c_str(), &eye, 0);
    ImGui::SameLine();
    changed = ImGui::RadioButton(texts.of(Text::rightEye).c_str(), &eye, 1) || changed;
    settings.rightEyeDominant = eye == 1;
    return changed;
}

// The Graphics tab: what the picture in the headset is made of. Whether the player changed one.
bool drawGraphics(SettingsView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    drawName(texts.of(Text::resolution));
    const bool moved = ImGui::SliderInt("##resolution", &settings.resolution, kLeastResolution, kMostResolution,
                                        "%d %%", ImGuiSliderFlags_AlwaysClamp);
    // In the running game once the slider is let go: the game makes its pictures again at each size.
    bool changed = view.started ? ImGui::IsItemDeactivatedAfterEdit() : moved;
    changed = drawSmoothing(view) || changed;
    changed = ImGui::Checkbox(texts.of(Text::lensMask).c_str(), &settings.lensMask) || changed;
    ImGui::SetItemTooltip("%s", texts.of(Text::lensMaskTip).c_str());
    // Beside it, for the room of the frame pace's row (the tab fits in the launcher's window).
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed =
        ImGui::Checkbox(withKey(texts, Text::performanceView, settings, view.keyLabels, KeyAction::performance).c_str(),
                        &settings.performanceView) ||
        changed;
    changed = drawMonitorView(settings, texts) || changed;
    changed = drawFramePace(settings, texts) || changed;
    changed = ImGui::Checkbox(texts.of(Text::anisotropic).c_str(), &settings.anisotropic) || changed;
    drawLaterNote(view);
    changed = ImGui::Checkbox(texts.of(Text::improvedMirrors).c_str(), &settings.improvedMirrors) || changed;
    drawLaterNote(view);
    ImGui::BeginDisabled(!settings.improvedMirrors);  // the game's own mirrors have the game's own width
    drawName(texts.of(Text::mirrorView));
    // Taken at once, also while the slider is dragged: the mod shows the mirrors' width itself.
    changed = ImGui::SliderInt("##mirrors", &settings.mirrorView, kLeastMirrorView, kMostMirrorView, "%d %%",
                               ImGuiSliderFlags_AlwaysClamp) ||
              changed;
    ImGui::EndDisabled();
    changed = drawOutlines(view) || changed;
    changed = drawFrameTiming(settings, texts) || changed;
    return changed;
}

// The Comfort tab: how the player sits, looks and walks in the headset. Whether the player changed one.
// A plain button, lighter than the boxes, as wide as its words. Whether it was pressed.
bool drawPlainButton(const std::string &label) {
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const bool pressed = ImGui::Button(label.c_str());
    ImGui::PopStyleColor(3);
    return pressed;
}

// In the mod's menu, where the player is now: the camera offset there and the mirrors' turns, each with a button that
// puts them back. Nothing changes in the settings here: the mod does it, from the place's flags.
void drawPlace(CurrentPlace &place, const Texts &texts) {
    drawHeading(texts.of(Text::headingCurrent,
                         {{.name = "name", .value = place.machine.empty() ? texts.of(Text::onFoot) : place.machine}}));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(
        texts
            .of(Text::offsetNow, {{.name = "right", .value = std::format("{:.2f}", place.offset.x)},
                                  {.name = "up", .value = std::format("{:.2f}", place.offset.y)},
                                  {.name = "ahead", .value = std::format("{:.2f}", -place.offset.z)}})
            .c_str());
    ImGui::SameLine();
    place.resetOffset = drawPlainButton(texts.of(Text::resetOffset));
    if (!place.hasMirrors) {
        return;
    }
    constexpr std::array<Text, 3> kMirrors{Text::leftMirror, Text::middleMirror, Text::rightMirror};
    for (std::size_t i = 0; i < kMirrors.size(); i++) {
        ImGui::TextUnformatted(
            texts
                .of(Text::messageMirrors, {{.name = "mirror", .value = texts.of(kMirrors.at(i))},
                                           {.name = "right", .value = std::format("{:.0f}", place.mirrors.at(i).x)},
                                           {.name = "up", .value = std::format("{:.0f}", place.mirrors.at(i).y)}})
                .c_str());
    }
    // The mirrors' turns are kept apart for VR and the desktop: the button names the mode whose turns it puts back.
    const Text mode = place.mode == PlayMode::vr ? Text::playModeVr : Text::playModeDesktop;
    place.resetMirrors = drawPlainButton(texts.of(Text::resetMirrors, {{.name = "mode", .value = texts.of(mode)}}));
}

bool drawComfort(SettingsView &view) {
    bool changed = drawViewOptions(view);
    changed = drawDominantEye(view.settings, view.texts) || changed;
    if (view.place) {
        drawPlace(*view.place, view.texts);
    }
    return changed;
}

constexpr std::array<std::pair<SettingsTab, Text>, 3> kTabs{{{SettingsTab::comfort, Text::tabComfort},
                                                             {SettingsTab::graphics, Text::tabGraphics},
                                                             {SettingsTab::keybinds, Text::tabKeybinds}}};
constexpr float kTabPadding = 22.0f;  // pixels at 100 %, to the sides of a tab's name
constexpr float kTabLine = 2.0f;      // under the tabs, yellow under the one shown

// The tabs' names in a row, the one shown in the machines' yellow, over a line. Pressing another shows it.
}  // namespace

void drawTabNames(SettingsView &view) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {scaled(kTabPadding), scaled(kTallPadding)});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, 0.0f});
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    float bottom = corner.y;
    for (const auto &[tab, text] : kTabs) {
        const bool shown = view.tab == tab;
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
}

// The tab shown. Whether the player changed an option.
bool drawTab(SettingsView &view) {
    switch (view.tab) {
        case SettingsTab::graphics:
            return drawGraphics(view);
        case SettingsTab::keybinds:
            return drawKeys(view);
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
