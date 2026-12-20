// launcher_view.cpp - the launcher's look, drawn with Dear ImGui.
#include "launcher/launcher_view.h"
#include <filesystem>
#include <optional>
#include <string>
#include <imgui.h>
#include "common/keys.h"
#include "launcher/key_capture.h"

namespace dtvr::launcher {
namespace {

// Sizes in pixels at a display scale of 100 %.
constexpr float kTextSize = 18.0f;
constexpr float kTitleSize = 34.0f;
constexpr float kPadding = 24.0f;
constexpr float kRounding = 6.0f;
constexpr float kButtonHeight = 56.0f;
constexpr float kDotRadius = 5.0f;
constexpr float kDotColumn = 20.0f;  // from the left of the dot to its text

// Dark earth with the yellow of the machines.
constexpr ImVec4 kBackground{0.11f, 0.10f, 0.09f, 1.0f};
constexpr ImVec4 kRaised{0.18f, 0.17f, 0.15f, 1.0f};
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
void drawStatus(const LauncherStatus &status) {
    if (canStart(status)) {
        drawStatusLine(true, readyText(status));
        return;
    }
    for (const StatusLine &line : statusLines(status)) {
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
    ImGui::TextColored(kFaintText, "Version %s", view.version.c_str());
    if (!view.update) {
        return false;
    }
    ImGui::SameLine();
    const std::string label = "Update available: v" + view.update->version;
    return drawLink(label.c_str(), kYellow);
}

constexpr float kSliderShare = 0.6f;  // of the window's width; its name is beside it

std::string keyOf(const Settings &settings, KeyAction action) {
    return std::string(keyName(settings.keys.of(action)));
}

// Whether the player changed one.
bool drawViewOptions(Settings &settings) {
    const std::string firstPerson = "First person, also on foot (" + keyOf(settings, KeyAction::firstPerson) + ")";
    bool changed = ImGui::Checkbox(firstPerson.c_str(), &settings.firstPerson);
    ImGui::BeginDisabled(!settings.firstPerson);
    changed =
        ImGui::Checkbox("On foot, the mouse and the stick also look up and down", &settings.lookUpOnFoot) || changed;
    ImGui::EndDisabled();
    const std::string horizon = "Level horizon: the view does not lean (" + keyOf(settings, KeyAction::horizon) + ")";
    changed = ImGui::Checkbox(horizon.c_str(), &settings.levelHorizon) || changed;
    changed = ImGui::Checkbox("In a cab, the mouse and the gamepad turn the view", &settings.mouseLook) || changed;
    changed = ImGui::Checkbox("Hide the driver in the cab", &settings.hideDriver) || changed;
    changed = ImGui::Checkbox("The driver's seat bounces", &settings.seatTravel) || changed;
    return changed;
}

// What else this key is: a key of the game or Steam, or of another of the mod's actions.
std::string clashOf(const Settings &settings, KeyAction action) {
    const int code = settings.keys.of(action);
    if (gameUses(code)) {
        return "the game or Steam uses it too";
    }
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto other = static_cast<KeyAction>(i);
        if (other != action && settings.keys.of(other) == code) {
            return "also " + std::string(infoOf(other).title);
        }
    }
    return {};
}

// One row: what the key does, the key; pressed, the next key the player presses becomes it.
bool drawKeyRow(LauncherView &view, KeyAction action) {
    const bool choosing = view.choosingKey == action;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(std::string(infoOf(action).title).c_str());
    ImGui::SameLine(ImGui::GetContentRegionAvail().x * kSliderShare);
    const std::string label = (choosing ? std::string("Press a key...") : keyOf(view.settings, action)) + "##" +
                              std::string(infoOf(action).setting);
    const bool clashes = !clashOf(view.settings, action).empty();
    ImGui::PushStyleColor(ImGuiCol_Button, choosing ? kYellow : kRaised);
    ImGui::PushStyleColor(ImGuiCol_Text, choosing ? kBackground : (clashes ? kRed : kText));
    if (ImGui::Button(label.c_str(), {-1.0f, 0.0f})) {
        view.choosingKey = choosing ? std::nullopt : std::optional(action);
    }
    ImGui::PopStyleColor(2);
    if (!choosing) {
        return false;
    }
    if (escapePressed()) {
        view.choosingKey.reset();
    } else if (const std::optional<int> code = pressedModKey()) {
        view.settings.keys.set(action, *code);
        view.choosingKey.reset();
        return true;
    }
    return false;
}

bool drawKeys(LauncherView &view) {
    bool changed = false;
    for (std::size_t i = 0; i < kKeyActions; i++) {
        changed = drawKeyRow(view, static_cast<KeyAction>(i)) || changed;
    }
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        if (const std::string clash = clashOf(view.settings, action); !clash.empty()) {
            ImGui::TextColored(kRed, "%s: %s", keyOf(view.settings, action).c_str(), clash.c_str());
            break;  // one at a time, to keep the window's size
        }
    }
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Button, kRaised);
    ImGui::PushStyleColor(ImGuiCol_Text, kText);
    if (ImGui::Button("The keys as they were")) {
        view.settings.keys = ModKeys{};
        view.choosingKey.reset();
        changed = true;
    }
    ImGui::PopStyleColor(2);
    return changed;
}

bool drawMoreOptions(Settings &settings) {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * kSliderShare);
    bool changed = ImGui::SliderInt("Resolution", &settings.resolution, kLeastResolution, kMostResolution, "%d %%",
                                    ImGuiSliderFlags_AlwaysClamp);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Your dominant eye, which the monitor shows:");
    ImGui::SameLine();
    int eye = settings.rightEyeDominant ? 1 : 0;
    changed = ImGui::RadioButton("Left", &eye, 0) || changed;
    ImGui::SameLine();
    changed = ImGui::RadioButton("Right", &eye, 1) || changed;
    settings.rightEyeDominant = eye == 1;
    changed =
        ImGui::Checkbox("Keep this window while playing, back when the game closes", &settings.launcherStaysOpen) ||
        changed;
    changed = ImGui::Checkbox("A detailed log, for a problem report (costs a little in each frame)", &settings.debug) ||
              changed;
    return changed;
}

// The options in tabs: the view, the keys, the rest. Whether the player changed one.
bool drawOptions(LauncherView &view) {
    bool changed = false;
    if (!ImGui::BeginTabBar("options")) {
        return false;
    }
    const auto flags = [&view](OptionsTab tab) {
        return view.showTab == tab ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
    };
    if (ImGui::BeginTabItem("View", nullptr, flags(OptionsTab::view))) {
        changed = drawViewOptions(view.settings);
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Keys", nullptr, flags(OptionsTab::keys))) {
        changed = drawKeys(view);
        ImGui::EndTabItem();
    } else {
        view.choosingKey.reset();
    }
    if (ImGui::BeginTabItem("More", nullptr, flags(OptionsTab::more))) {
        changed = drawMoreOptions(view.settings);
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
    view.showTab.reset();
    return changed;
}

bool drawStartButton(bool enabled, bool running, float height) {
    ImGui::BeginDisabled(!enabled || running);
    ImGui::PushStyleColor(ImGuiCol_Text, kBackground);
    const bool pressed = ImGui::Button(running ? "Dirt Town is running" : "Start Dirt Town", {-1.0f, height});
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    return pressed;
}

// At the bottom of the window, over its whole width, the one for the report below the one to start.
LauncherAction drawButtons(bool canStartGame, bool running) {
    const ImGuiStyle &style = ImGui::GetStyle();
    const float height = scaled(kButtonHeight);
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - style.WindowPadding.y - ImGui::GetFrameHeight() -
                         style.ItemSpacing.y - height);
    const bool start = drawStartButton(canStartGame, running, height);
    const bool report = drawLink("Something wrong? Save a report", kFaintText);
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("The mod's folder").x -
                    ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetCursorPosX() -
                    ImGui::GetStyle().WindowPadding.x);
    const bool folder = drawLink("The mod's folder", kFaintText);
    if (start) {
        return LauncherAction::Start;
    }
    if (folder) {
        return LauncherAction::OpenFolder;
    }
    return report ? LauncherAction::SaveReport : LauncherAction::None;
}

}  // namespace

void applyStyle(float displayScale) {
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowPadding = {kPadding, kPadding};
    style.FrameRounding = kRounding;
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
    style.Colors[ImGuiCol_Tab] = kBackground;
    style.Colors[ImGuiCol_TabHovered] = kRaised;
    style.Colors[ImGuiCol_TabSelected] = kRaised;
    style.Colors[ImGuiCol_TabSelectedOverline] = kYellow;
    style.Colors[ImGuiCol_TabDimmed] = kBackground;
    style.Colors[ImGuiCol_TabDimmedSelected] = kRaised;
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
    drawStatus(view.status);
    if (!view.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", view.problem.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f)});
    const bool changed = drawOptions(view);
    const LauncherAction action = drawButtons(canStart(view.status), view.gameRunning);
    ImGui::End();
    if (openUpdate) {
        return LauncherAction::OpenUpdate;
    }
    return changed ? LauncherAction::SaveSettings : action;
}

}  // namespace dtvr::launcher
