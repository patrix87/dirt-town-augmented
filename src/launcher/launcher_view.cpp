// launcher_view.cpp - the launcher's look, drawn with Dear ImGui.
#include "launcher/launcher_view.h"
#include <array>
#include <cfloat>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <imgui.h>
#include "common/utf8.h"
#include "settings_ui/style.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::launcher {
namespace {

using namespace settings_ui;  // the look and the tabs the mod's menu draws too

// Sizes in pixels at a display scale of 100 %.
constexpr float kTitleSize = 34.0f;
constexpr float kPlayTextSize = 22.0f;  // of the words of the buttons to play
constexpr float kButtonHeight = 38.0f;  // of the two to play
constexpr float kDotRadius = 5.0f;
constexpr float kDotColumn = 20.0f;         // from the left of the dot to its text
constexpr float kLanguageWidth = 250.0f;    // the list of languages, "System Default" in it
constexpr float kVrSoftwareWidth = 300.0f;  // the list of the VR software, at most: as wide as the tabs' names leave it
constexpr float kNamesGap = 16.0f;          // between the tabs' names and what is beside them, at least
constexpr float kTabsGap = 6.0f;            // between the checklist and the tabs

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

// The title, and beside it on its baseline the version, and a newer one when it is out: in one line, as the Graphics
// tab needs the room; or, in the version that does not look for one, the link to the panel about the one that does.
// Whether the player pressed either.
bool drawTitle(const LauncherView &view) {
    constexpr float kAscent = 0.8f;  // of a font's size, from its top to its baseline: about Segoe UI's
    const float top = ImGui::GetCursorPosY();
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted(DTVR_PRODUCT_NAME);
    ImGui::PopFont();
    const float lower =
        top + scaled(kTitleSize) * kAscent - ImGui::GetFontSize() * kAscent - ImGui::GetStyle().FramePadding.y;
    ImGui::SameLine(0.0f, scaled(kPadding));
    ImGui::SetCursorPosY(lower);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(kFaintText, "%s",
                       view.tabs.texts.of(Text::version, {{.name = "version", .value = view.version}}).c_str());
    if (!view.update && !view.installer) {
        return false;
    }
    ImGui::SameLine();
    ImGui::SetCursorPosY(lower);
    const std::string label =
        view.update
            ? view.tabs.texts.of(Text::updateAvailable, {{.name = "version", .value = view.update->release.version}})
            : view.tabs.texts.of(Text::easyUpdates);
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

// The VR software installed on the PC, Windows' default first; the one to use shown, also when there is no other.
// Whether the player chose another. width: the list's, in Dear ImGui's pixels.
bool drawVrSoftwareList(LauncherView &view, float width) {
    const Texts &texts = view.tabs.texts;
    VrSoftware &software = view.status.vr;
    const std::string byDefault =
        software.byDefault ? texts.of(Text::vrSoftwareDefault,
                                      {{.name = "runtime", .value = software.installed.at(*software.byDefault).name}})
                           : texts.of(Text::vrSoftwareNone);
    const std::string &shown = software.chosen ? software.installed.at(*software.chosen).label : byDefault;
    const GreyedOut greyed(software.installed.empty());
    const float arrow = ImGui::GetFrameHeight();
    view.vrSoftwareCut = ImGui::CalcTextSize(shown.c_str()).x + ImGui::GetStyle().FramePadding.x > width - arrow;
    ImGui::SetNextItemWidth(width);
    const bool open = ImGui::BeginCombo("##vr_software", shown.c_str());
    drawItemTooltip(texts.of(Text::vrSoftwareTip));
    if (!open) {
        return false;
    }
    bool changed = false;
    if (software.byDefault && ImGui::Selectable(byDefault.c_str(), !software.chosen)) {
        view.tabs.settings.vrSoftware.clear();
        software.chosen.reset();
        changed = true;
    }
    for (std::size_t i = 0; i < software.installed.size(); i++) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(software.installed.at(i).label.c_str(), software.chosen == i)) {
            view.tabs.settings.vrSoftware = utf8(software.installed.at(i).manifest);
            software.chosen = i;
            changed = true;
        }
        ImGui::PopID();
    }
    ImGui::EndCombo();
    return changed;
}

// The tabs' names, and in what they leave of their row, at the right, the VR software: it takes no height from the
// tabs. Whether the player chose another.
bool drawTabRow(LauncherView &view) {
    const std::string &label = view.tabs.texts.of(Text::vrSoftware);
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec2 row = ImGui::GetCursorPos();
    const float whole = ImGui::GetContentRegionAvail().x;
    const float labelWidth = ImGui::CalcTextSize(label.c_str()).x + style.ItemSpacing.x;
    const float left = whole - drawTabNames(view.tabs) - scaled(kNamesGap) - labelWidth;
    const float width = std::min(scaled(kVrSoftwareWidth), left);
    const ImVec2 after = ImGui::GetCursorPos();
    ImGui::SetCursorPos({row.x + whole - width - labelWidth,
                         row.y + scaled(kTallPadding) - style.FramePadding.y});  // on the names' line
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label.c_str());
    ImGui::SameLine();
    const bool changed = drawVrSoftwareList(view, width);
    ImGui::SetCursorPos(after);
    return changed;
}

// Under the tabs, in one row: the launcher's own options, and beside the detailed log the button that saves the report
// it is for. What the player changed or asked for.
LauncherAction drawLauncherOptions(LauncherView &view) {
    bool changed = drawLanguage(view);
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed =
        drawCheckbox(view.tabs.texts.of(Text::keepOpen).c_str(), &view.tabs.settings.launcherStaysOpen) || changed;
    ImGui::SameLine(0.0f, scaled(kPadding));
    changed = drawCheckbox(view.tabs.texts.of(Text::detailedLog).c_str(), &view.tabs.settings.debug) || changed;
    ImGui::SameLine();
    if (drawPlainButton(view.tabs.texts.of(Text::saveReport))) {
        return LauncherAction::SaveReport;
    }
    return changed ? LauncherAction::SaveSettings : LauncherAction::None;
}

// One of the buttons to play, greyed when it cannot. Whether the player pressed it.
bool drawPlayButton(const std::string &words, bool can, float width) {
    const GreyedOut greyed(!can);
    ImGui::PushStyleColor(ImGuiCol_Text, can ? kBackground : kText);  // dark on the yellow, light on the grey
    const BoldText bold(kPlayTextSize);
    const bool pressed = ImGui::Button(words.c_str(), {width, scaled(kButtonHeight)});
    ImGui::PopStyleColor();
    return pressed;
}

// The two buttons to play, side by side: in VR, whether its software runs yet or not, and on the desktop. Which one
// the player pressed.
LauncherAction drawPlayButtons(const LauncherView &view) {
    const Texts &texts = view.tabs.texts;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float width = (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
    LauncherAction action = LauncherAction::None;
    if (drawPlayButton(texts.of(Text::startGame), canStartInVr(view.status) && !view.gameRunning, width)) {
        action = LauncherAction::StartVr;
    }
    if (runtimeToUse(view.status.vr) == nullptr) {
        drawItemTooltip(texts.of(Text::noVrSoftware));
    }
    ImGui::SameLine(0.0f, gap);
    if (drawPlayButton(texts.of(Text::startFlat), canStart(view.status) && !view.gameRunning, width)) {
        action = LauncherAction::StartDesktop;
    }
    return action;
}

// The panel about a newer version, or about the installer, while it is open. What the player chose in it.
LauncherAction drawUpdate(LauncherView &view) {
    if (view.installer && drawInstallerPanel(*view.installer, view.tabs.texts)) {
        return LauncherAction::OpenReleasePage;
    }
    switch (view.update ? drawUpdatePanel(*view.update, view.tabs.texts) : UpdateChoice::none) {
        case UpdateChoice::install:
            return LauncherAction::Update;
        case UpdateChoice::cancel:
            return LauncherAction::CancelUpdate;
        case UpdateChoice::openPage:
            return LauncherAction::OpenReleasePage;
        case UpdateChoice::none:
            break;
    }
    return LauncherAction::None;
}

// How high the bottom of the window is: the launcher's options, the buttons to play.
float bottomHeight() {
    return ImGui::GetFrameHeight() + scaled(kPadding * 0.5f) + scaled(kButtonHeight) + ImGui::GetStyle().ItemSpacing.y;
}

}  // namespace

LauncherAction drawLauncher(LauncherView &view) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    const bool showUpdate = drawTitle(view);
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
    bool changed = drawTabRow(view);
    // The tab between the checklist and the bottom, scrolling only if the window is too small for it.
    const ImGuiStyle &style = ImGui::GetStyle();
    const float room = ImGui::GetWindowHeight() - style.WindowPadding.y - bottomHeight() - style.ItemSpacing.y -
                       ImGui::GetCursorPosY();
    {
        const GreyedOut greyed(view.gameRunning);  // read-only while the game runs: its menu has the settings then
        if (ImGui::BeginChild("tab", {0.0f, room})) {
            changed = drawTab(view.tabs) || changed;
            view.tabs.tabScrolls = ImGui::GetScrollMaxY() > 0.0f;
        }
        ImGui::EndChild();
    }
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - style.WindowPadding.y - bottomHeight());
    const LauncherAction option = drawLauncherOptions(view);
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f) - style.ItemSpacing.y});
    const LauncherAction play = drawPlayButtons(view);
    const LauncherAction update = drawUpdate(view);
    ImGui::End();
    if (showUpdate) {
        return LauncherAction::ShowUpdate;
    }
    if (update != LauncherAction::None) {
        return update;
    }
    if (changed) {
        return LauncherAction::SaveSettings;
    }
    return play != LauncherAction::None ? play : option;
}

}  // namespace dtvr::launcher
