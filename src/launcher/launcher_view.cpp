// launcher_view.cpp - the launcher's look, drawn with Dear ImGui.
#include "launcher/launcher_view.h"
#include <array>
#include <cfloat>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <imgui.h>
#include "common/keys.h"
#include "launcher/key_capture.h"
#include "launcher/pad_capture.h"

namespace dtvr::launcher {
namespace {

// Sizes in pixels at a display scale of 100 %.
constexpr float kTextSize = 18.0f;
constexpr float kTitleSize = 34.0f;
constexpr float kPadding = 24.0f;
constexpr float kRounding = 6.0f;
constexpr float kFramePadding = 10.0f;     // to the sides of a box's or a button's text
constexpr float kFramePaddingHigh = 3.0f;  // above and below it
constexpr float kRowGap = 5.0f;            // between rows
constexpr float kTallPadding = 8.0f;       // above and below the text of the buttons at the bottom
constexpr float kButtonHeight = 56.0f;
constexpr float kDotRadius = 5.0f;
constexpr float kDotColumn = 20.0f;  // from the left of the dot to its text

// Dark earth with the yellow of the machines.
constexpr ImVec4 kBackground{0.11f, 0.10f, 0.09f, 1.0f};
constexpr ImVec4 kRaised{0.18f, 0.17f, 0.15f, 1.0f};
constexpr ImVec4 kButton{0.27f, 0.25f, 0.22f, 1.0f};  // the plain buttons, lighter than the boxes
constexpr ImVec4 kButtonHovered{0.36f, 0.33f, 0.29f, 1.0f};
constexpr ImVec4 kText{0.93f, 0.91f, 0.87f, 1.0f};
constexpr ImVec4 kFaintText{0.60f, 0.57f, 0.52f, 1.0f};
constexpr ImVec4 kYellow{0.95f, 0.70f, 0.13f, 1.0f};
constexpr ImVec4 kYellowHovered{1.0f, 0.78f, 0.27f, 1.0f};
constexpr ImVec4 kYellowPressed{0.82f, 0.58f, 0.07f, 1.0f};
constexpr ImVec4 kGreen{0.45f, 0.75f, 0.35f, 1.0f};
constexpr ImVec4 kRed{0.90f, 0.40f, 0.30f, 1.0f};

constexpr const char *kWindowsFont = "C:\\Windows\\Fonts\\segoeui.ttf";

float scaled(float size) {
    return size * ImGui::GetStyle().FontScaleDpi;
}

// A coloured dot, then the text beside it.
void drawStatusLine(bool ready, const std::string &text) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float radius = scaled(kDotRadius);
    const ImVec2 centre{corner.x + radius, corner.y + ImGui::GetTextLineHeight() * 0.5f};
    ImGui::GetWindowDrawList()->AddCircleFilled(centre, radius, ImGui::GetColorU32(ready ? kGreen : kRed));
    ImGui::SetCursorScreenPos({corner.x + scaled(kDotColumn), corner.y});
    ImGui::TextWrapped("%s", text.c_str());
}

// One green line when everything is ready; otherwise only what the player has to do.
void drawStatus(const LauncherStatus &status, const Texts &texts) {
    if (canStart(status)) {
        drawStatusLine(true, readyText(status, texts));
        return;
    }
    for (const StatusLine &line : statusLines(status, texts)) {
        if (!line.ready) {
            drawStatusLine(false, line.text);
        }
    }
}

// A button that looks like text, for the smaller actions.
bool drawLink(const char *label, const ImVec4 &colour) {
    ImGui::PushStyleColor(ImGuiCol_Button, kBackground);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kRaised);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kBackground);
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    const bool pressed = ImGui::Button(label);
    ImGui::PopStyleColor(4);
    return pressed;
}

// The title, the version, and a newer one when it is out. Whether the player asked to see it.
bool drawTitle(const LauncherView &view) {
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted("Dirt Town VR");
    ImGui::PopFont();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(kFaintText, "%s",
                       view.texts.of(Text::version, {{.name = "version", .value = view.version}}).c_str());
    if (!view.update) {
        return false;
    }
    ImGui::SameLine();
    const std::string label =
        view.texts.of(Text::updateAvailable, {{.name = "version", .value = view.update->version}});
    return drawLink(label.c_str(), kYellow);
}

// Pixels at 100 %.
constexpr float kChoiceWidth = 130.0f;    // a key combo's or gamepad buttons' button
constexpr float kLanguageWidth = 250.0f;  // the list of languages, "Same as Operating System" in it
constexpr float kNameWidth = 210.0f;      // the name of a slider or a list in a tab, to its left; the longest fits
constexpr float kListWidth = 320.0f;      // a slider or a list in a tab; the longest choice fits in every language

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

// Whether the player changed one. The options of first person on foot can be chosen with it off at the start, as its
// key turns it on in play (product owner, 2026-12-23).
bool drawViewOptions(Settings &settings, const Texts &texts, const KeyLabels &labels) {
    bool changed = ImGui::Checkbox(
        withKey(texts, Text::firstPersonView, settings, labels, KeyAction::firstPerson).c_str(), &settings.firstPerson);
    changed = ImGui::Checkbox(texts.of(Text::lookUpOnFoot).c_str(), &settings.lookUpOnFoot) || changed;
    changed = ImGui::Checkbox(texts.of(Text::aimFromEye).c_str(), &settings.aimFromEye) || changed;
    changed = ImGui::Checkbox(texts.of(Text::walkWhereYouLook).c_str(), &settings.walkWhereYouLook) || changed;
    changed = ImGui::Checkbox(withKey(texts, Text::horizonLock, settings, labels, KeyAction::horizon).c_str(),
                              &settings.levelHorizon) ||
              changed;
    changed = ImGui::Checkbox(texts.of(Text::mouseLook).c_str(), &settings.mouseLook) || changed;
    changed = ImGui::Checkbox(texts.of(Text::hideDriver).c_str(), &settings.hideDriver) || changed;
    changed = ImGui::Checkbox(texts.of(Text::seatBounces).c_str(), &settings.seatTravel) || changed;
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
bool choose(LauncherView &view, KeyAction action) {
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
bool drawKeyRow(LauncherView &view, KeyAction action) {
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
        view.padCapture = {};
    }
    return chosen && choose(view, action);
}

// Under the keys: how to choose buttons while the player does, otherwise the first clash.
void drawKeyNote(const LauncherView &view) {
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

void drawHeading(const std::string &text);

// The mirrors' twelve keys: a row for each mirror, a column for each way it turns. Their keyboard combos only, to fit
// the window: gamepad buttons for them can be set in DirtTownVR.ini. Whether the player changed one.
bool drawMirrorKeys(LauncherView &view) {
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

bool drawKeys(LauncherView &view) {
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
        for (std::size_t i = 0; i < kFirstMirrorAction; i++) {
            changed = drawKeyRow(view, static_cast<KeyAction>(i)) || changed;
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

// The player's choice of language, in its own name.
std::string chosenLanguageName(const LauncherView &view) {
    if (view.settings.language.empty()) {
        return view.texts.of(Text::sameAsWindows);
    }
    for (const LanguageFile &file : view.languages) {
        if (file.code == view.settings.language) {
            return file.name;
        }
    }
    return view.settings.language;  // its file is gone: English is shown
}

// The languages there are files for, and Windows' own first. Whether the player chose another.
bool drawLanguage(LauncherView &view) {
    const std::string shown = chosenLanguageName(view);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(view.texts.of(Text::language).c_str());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(scaled(kLanguageWidth));
    if (!ImGui::BeginCombo("##language", shown.c_str())) {
        return false;
    }
    bool changed = false;
    if (ImGui::Selectable(view.texts.of(Text::sameAsWindows).c_str(), view.settings.language.empty())) {
        view.settings.language.clear();
        changed = true;
    }
    for (const LanguageFile &file : view.languages) {
        if (ImGui::Selectable(file.name.c_str(), file.code == view.settings.language)) {
            view.settings.language = file.code;
            changed = true;
        }
    }
    ImGui::EndCombo();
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

// The choices of the smoothing list, those this PC cannot run greyed, with why in a tooltip. Whether the player chose
// another.
bool drawSmoothingChoices(LauncherView &view, std::span<const std::pair<Smoothing, Text>> choices) {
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
bool drawSmoothing(LauncherView &view) {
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

// A heading over a group of options, in the machines' yellow.
void drawHeading(const std::string &text) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
    ImGui::SeparatorText(text.c_str());
    ImGui::PopStyleColor();
}

// One type of the game's outlines: its name and its width. Whether the player changed it.
bool drawOutlineWidth(const Texts &texts, Text name, int &percent) {
    ImGui::PushID(static_cast<int>(name));
    drawName(texts.of(name));
    const bool changed =
        ImGui::SliderInt("##width", &percent, kLeastOutline, kMostOutline, "%d %%", ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopID();
    return changed;
}

// The game's outlines by type: the black ink along the edges of things, with a width for everything else, machines,
// the ground and nature, and around grade sticks, under its name; the white edge of what the player is about to use;
// the game's coloured highlights. Whether the player changed one.
bool drawOutlines(Settings &settings, const Texts &texts) {
    constexpr float kInkIndent = 16.0f;  // pixels at 100 %, of the black ink's types under its name
    drawHeading(texts.of(Text::headingOutlines));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(texts.of(Text::outlineInk).c_str());
    ImGui::Indent(scaled(kInkIndent));
    bool changed = drawOutlineWidth(texts, Text::outlineInkOther, settings.outlineInk);
    changed = drawOutlineWidth(texts, Text::outlineInkMachines, settings.outlineMachines) || changed;
    changed = drawOutlineWidth(texts, Text::outlineInkNature, settings.outlineNature) || changed;
    changed = drawOutlineWidth(texts, Text::outlineInkSticks, settings.outlineSticks) || changed;
    ImGui::Unindent(scaled(kInkIndent));
    changed = drawOutlineWidth(texts, Text::outlineWhite, settings.outlineWhite) || changed;
    changed = drawOutlineWidth(texts, Text::outlineColour, settings.outlineColour) || changed;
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
bool drawGraphics(LauncherView &view) {
    Settings &settings = view.settings;
    const Texts &texts = view.texts;
    drawName(texts.of(Text::resolution));
    bool changed = ImGui::SliderInt("##resolution", &settings.resolution, kLeastResolution, kMostResolution, "%d %%",
                                    ImGuiSliderFlags_AlwaysClamp);
    changed = drawSmoothing(view) || changed;
    changed = ImGui::Checkbox(texts.of(Text::lensMask).c_str(), &settings.lensMask) || changed;
    changed = drawMonitorView(settings, texts) || changed;
    changed = ImGui::Checkbox(texts.of(Text::anisotropic).c_str(), &settings.anisotropic) || changed;
    changed = ImGui::Checkbox(texts.of(Text::improvedMirrors).c_str(), &settings.improvedMirrors) || changed;
    ImGui::BeginDisabled(!settings.improvedMirrors);  // the game's own mirrors have the game's own width
    drawName(texts.of(Text::mirrorView));
    changed = ImGui::SliderInt("##mirrors", &settings.mirrorView, kLeastMirrorView, kMostMirrorView, "%d %%",
                               ImGuiSliderFlags_AlwaysClamp) ||
              changed;
    ImGui::EndDisabled();
    changed = drawOutlines(settings, texts) || changed;
    return changed;
}

// The Comfort tab: how the player sits, looks and walks in the headset. Whether the player changed one.
bool drawComfort(LauncherView &view) {
    bool changed = drawViewOptions(view.settings, view.texts, view.keyLabels);
    changed = drawDominantEye(view.settings, view.texts) || changed;
    return changed;
}

constexpr std::array<std::pair<LauncherTab, Text>, 3> kTabs{{{LauncherTab::comfort, Text::tabComfort},
                                                             {LauncherTab::graphics, Text::tabGraphics},
                                                             {LauncherTab::keybinds, Text::tabKeybinds}}};
constexpr float kTabPadding = 22.0f;  // pixels at 100 %, to the sides of a tab's name
constexpr float kTabLine = 2.0f;      // under the tabs, yellow under the one shown
constexpr float kTabsGap = 6.0f;      // between the checklist and the tabs

// The tabs' names in a row, the one shown in the machines' yellow, over a line. Pressing another shows it.
void drawTabs(LauncherView &view) {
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
bool drawTab(LauncherView &view) {
    switch (view.tab) {
        case LauncherTab::graphics:
            return drawGraphics(view);
        case LauncherTab::keybinds:
            return drawKeys(view);
        case LauncherTab::comfort:
            break;
    }
    return drawComfort(view);
}

// Under the tabs, in one row: the launcher's own options. Whether the player changed one.
bool drawLauncherOptions(LauncherView &view) {
    bool changed = drawLanguage(view);
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed = ImGui::Checkbox(view.texts.of(Text::keepOpen).c_str(), &view.settings.launcherStaysOpen) || changed;
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed = ImGui::Checkbox(view.texts.of(Text::detailedLog).c_str(), &view.settings.debug) || changed;
    return changed;
}

constexpr float kFlatShare = 0.32f;  // of the row, for the button to play flat; the larger one plays in the headset

// The button to start in the headset, and beside it the one to start flat, which needs no VR software. Which one the
// player pressed.
LauncherAction drawStartButtons(const LauncherView &view, float height) {
    const float flatWidth = ImGui::GetContentRegionAvail().x * kFlatShare;
    ImGui::BeginDisabled(!canStart(view.status) || view.gameRunning);
    ImGui::PushStyleColor(ImGuiCol_Text, kBackground);
    const bool inHeadset = ImGui::Button(view.texts.of(view.gameRunning ? Text::gameRunning : Text::startGame).c_str(),
                                         {-(flatWidth + ImGui::GetStyle().ItemSpacing.x), height});
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!canStartFlat(view.status) || view.gameRunning);
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const bool flat = ImGui::Button(view.texts.of(Text::startFlat).c_str(), {-1.0f, height});
    ImGui::PopStyleColor(3);
    ImGui::EndDisabled();
    if (inHeadset) {
        return LauncherAction::Start;
    }
    return flat ? LauncherAction::StartFlat : LauncherAction::None;
}

float smallButtonHeight() {
    return ImGui::GetFontSize() + scaled(kTallPadding) * 2.0f;
}

// A plain button, as wide as it is given; -1: the whole width.
bool drawSmallButton(const std::string &label, float width) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {ImGui::GetStyle().FramePadding.x, scaled(kTallPadding)});
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const bool pressed = ImGui::Button(label.c_str(), {width, 0.0f});
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar();
    return pressed;
}

// How high the bottom of the window is: the launcher's options, the button to start, the report.
float bottomHeight() {
    const ImGuiStyle &style = ImGui::GetStyle();
    return ImGui::GetFrameHeight() + scaled(kPadding * 0.5f) + scaled(kButtonHeight) + smallButtonHeight() +
           style.ItemSpacing.y * 2.0f;
}

// At the bottom of the window, over its whole width: the one to start, and under it the report.
LauncherAction drawButtons(const LauncherView &view) {
    const float height = scaled(kButtonHeight);
    const LauncherAction start = drawStartButtons(view, height);
    const bool report = drawSmallButton(view.texts.of(Text::saveReport), -1.0f);
    if (start != LauncherAction::None) {
        return start;
    }
    return report ? LauncherAction::SaveReport : LauncherAction::None;
}

}  // namespace

void applyStyle(float displayScale) {
    ImGuiStyle &style = ImGui::GetStyle();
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

    const ImFontAtlas *fonts = ImGui::GetIO().Fonts;
    std::error_code ignored;
    if (std::filesystem::exists(kWindowsFont, ignored)) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(kWindowsFont);
    }
    if (fonts->Fonts.empty()) {
        ImGui::GetIO().Fonts->AddFontDefaultVector();
    }
}

LauncherAction drawLauncher(LauncherView &view) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    const bool openUpdate = drawTitle(view);
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f)});
    drawStatus(view.status, view.texts);
    if (!view.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", view.problem.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Dummy({0.0f, scaled(kTabsGap)});
    drawTabs(view);
    // The tab between the checklist and the bottom, scrolling only if the window is too small for it.
    const ImGuiStyle &style = ImGui::GetStyle();
    const float room = ImGui::GetWindowHeight() - style.WindowPadding.y - bottomHeight() - style.ItemSpacing.y -
                       ImGui::GetCursorPosY();
    bool changed = false;
    if (ImGui::BeginChild("tab", {0.0f, room})) {
        changed = drawTab(view);
        view.tabScrolls = ImGui::GetScrollMaxY() > 0.0f;
    }
    ImGui::EndChild();
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - style.WindowPadding.y - bottomHeight());
    changed = drawLauncherOptions(view) || changed;
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f) - style.ItemSpacing.y});
    const LauncherAction action = drawButtons(view);
    ImGui::End();
    if (openUpdate) {
        return LauncherAction::OpenUpdate;
    }
    return changed ? LauncherAction::SaveSettings : action;
}

}  // namespace dtvr::launcher
