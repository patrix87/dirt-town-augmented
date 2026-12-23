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
#include "settings_ui/style.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::launcher {
namespace {

using namespace settings_ui;  // the look and the tabs the mod's menu draws too

// Sizes in pixels at a display scale of 100 %.
constexpr float kTitleSize = 34.0f;
constexpr float kButtonHeight = 56.0f;
constexpr float kDotRadius = 5.0f;
constexpr float kDotColumn = 20.0f;       // from the left of the dot to its text
constexpr float kLanguageWidth = 250.0f;  // the list of languages, "System Default" in it
constexpr float kTabsGap = 6.0f;          // between the checklist and the tabs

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

// The title, the version, and a newer one when it is out. Whether the player asked to see it.
bool drawTitle(const LauncherView &view) {
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted(DTVR_PRODUCT_NAME);
    ImGui::PopFont();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(kFaintText, "%s",
                       view.tabs.texts.of(Text::version, {{.name = "version", .value = view.version}}).c_str());
    if (!view.update) {
        return false;
    }
    ImGui::SameLine();
    const std::string label =
        view.tabs.texts.of(Text::updateAvailable, {{.name = "version", .value = view.update->version}});
    return drawLink(label.c_str(), kYellow);
}

// The player's choice of language, in its own name.
std::string chosenLanguageName(const LauncherView &view) {
    if (view.tabs.settings.language.empty()) {
        return view.tabs.texts.of(Text::sameAsWindows);
    }
    for (const LanguageFile &file : view.languages) {
        if (file.code == view.tabs.settings.language) {
            return file.name;
        }
    }
    return view.tabs.settings.language;  // its file is gone: English is shown
}

// The languages there are files for, and Windows' own first. Whether the player chose another.
bool drawLanguage(LauncherView &view) {
    const std::string shown = chosenLanguageName(view);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(view.tabs.texts.of(Text::language).c_str());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(scaled(kLanguageWidth));
    if (!ImGui::BeginCombo("##language", shown.c_str())) {
        return false;
    }
    bool changed = false;
    if (ImGui::Selectable(view.tabs.texts.of(Text::sameAsWindows).c_str(), view.tabs.settings.language.empty())) {
        view.tabs.settings.language.clear();
        changed = true;
    }
    for (const LanguageFile &file : view.languages) {
        if (ImGui::Selectable(file.name.c_str(), file.code == view.tabs.settings.language)) {
            view.tabs.settings.language = file.code;
            changed = true;
        }
    }
    ImGui::EndCombo();
    return changed;
}

// Under the tabs, in one row: the launcher's own options. Whether the player changed one.
bool drawLauncherOptions(LauncherView &view) {
    bool changed = drawLanguage(view);
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed =
        ImGui::Checkbox(view.tabs.texts.of(Text::keepOpen).c_str(), &view.tabs.settings.launcherStaysOpen) || changed;
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed = ImGui::Checkbox(view.tabs.texts.of(Text::detailedLog).c_str(), &view.tabs.settings.debug) || changed;
    return changed;
}

constexpr float kFlatShare = 0.32f;  // of the row, for the button to play flat; the larger one plays in the headset

// The button to start in the headset, and beside it the one to start flat, which needs no VR software. Which one the
// player pressed.
LauncherAction drawStartButtons(const LauncherView &view, float height) {
    const float flatWidth = ImGui::GetContentRegionAvail().x * kFlatShare;
    ImGui::BeginDisabled(!canStart(view.status) || view.gameRunning);
    ImGui::PushStyleColor(ImGuiCol_Text, kBackground);
    const bool inHeadset =
        ImGui::Button(view.tabs.texts.of(view.gameRunning ? Text::gameRunning : Text::startGame).c_str(),
                      {-(flatWidth + ImGui::GetStyle().ItemSpacing.x), height});
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!canStartFlat(view.status) || view.gameRunning);
    ImGui::PushStyleColor(ImGuiCol_Button, kButton);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kButtonHovered);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    const bool flat = ImGui::Button(view.tabs.texts.of(Text::startFlat).c_str(), {-1.0f, height});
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
    const bool report = drawSmallButton(view.tabs.texts.of(Text::saveReport), -1.0f);
    if (start != LauncherAction::None) {
        return start;
    }
    return report ? LauncherAction::SaveReport : LauncherAction::None;
}

}  // namespace

LauncherAction drawLauncher(LauncherView &view) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    const bool openUpdate = drawTitle(view);
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f)});
    if (view.gameRunning) {
        // In the place of the checklist, which is done with: the settings are changed in the game, with its menu.
        drawStatusLine(true, view.tabs.texts.of(Text::settingsInGame,
                                                {{.name = "key", .value = keyText(view.tabs, KeyAction::menu)}}));
    } else {
        drawStatus(view.status, view.tabs.texts);
    }
    if (!view.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", view.problem.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Dummy({0.0f, scaled(kTabsGap)});
    drawTabNames(view.tabs);
    // The tab between the checklist and the bottom, scrolling only if the window is too small for it.
    const ImGuiStyle &style = ImGui::GetStyle();
    const float room = ImGui::GetWindowHeight() - style.WindowPadding.y - bottomHeight() - style.ItemSpacing.y -
                       ImGui::GetCursorPosY();
    bool changed = false;
    ImGui::BeginDisabled(view.gameRunning);  // read-only while the game runs: its menu has the settings then
    if (ImGui::BeginChild("tab", {0.0f, room})) {
        changed = drawTab(view.tabs);
        view.tabs.tabScrolls = ImGui::GetScrollMaxY() > 0.0f;
    }
    ImGui::EndChild();
    ImGui::EndDisabled();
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
