// launcher_view.cpp - the launcher's look, drawn with Dear ImGui.
#include "launcher/launcher_view.h"
#include <filesystem>
#include <imgui.h>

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
void drawStatusLine(const StatusLine &line) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float radius = scaled(kDotRadius);
    const ImVec2 centre{corner.x + radius, corner.y + ImGui::GetTextLineHeight() * 0.5f};
    ImGui::GetWindowDrawList()->AddCircleFilled(centre, radius, ImGui::GetColorU32(line.ready ? kGreen : kRed));
    ImGui::SetCursorScreenPos({corner.x + scaled(kDotColumn), corner.y});
    ImGui::TextUnformatted(line.text.c_str());
}

void drawTitle(const std::string &version) {
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted("Dirt Town VR");
    ImGui::PopFont();
    ImGui::TextColored(kFaintText, "Version %s", version.c_str());
}

// At the bottom of the window, over its whole width.
bool drawStartButton(bool enabled) {
    const float height = scaled(kButtonHeight);
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - height);
    ImGui::BeginDisabled(!enabled);
    ImGui::PushStyleColor(ImGuiCol_Text, kBackground);
    const bool pressed = ImGui::Button("Start Dirt Town", {-1.0f, height});
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    return pressed;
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
    style.Colors[ImGuiCol_Button] = kYellow;
    style.Colors[ImGuiCol_ButtonHovered] = kYellowHovered;
    style.Colors[ImGuiCol_ButtonActive] = kYellowPressed;

    const ImFontAtlas *fonts = ImGui::GetIO().Fonts;
    std::error_code ignored;
    if (std::filesystem::exists(kWindowsFont, ignored)) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(kWindowsFont);
    }
    if (fonts->Fonts.empty()) {
        ImGui::GetIO().Fonts->AddFontDefaultVector();
    }
}

bool drawLauncher(const LauncherView &view) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    ImGui::Begin("launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
    drawTitle(view.version);
    ImGui::Dummy({0.0f, scaled(kPadding * 0.5f)});
    for (const StatusLine &line : statusLines(view.status)) {
        drawStatusLine(line);
    }
    if (!view.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", view.problem.c_str());
        ImGui::PopStyleColor();
    }
    const bool start = drawStartButton(canStart(view.status));
    ImGui::End();
    return start;
}

}  // namespace dtvr::launcher
