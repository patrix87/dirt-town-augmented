// installer_panel.cpp - the look of the Nexus Mods version's panel about the installer, drawn with Dear ImGui.
#include "launcher/installer_panel.h"
#include <string>
#include <imgui.h>
#include "common/settings.h"
#include "launcher/panel_window.h"
#include "settings_ui/style.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::launcher {
namespace {

using namespace settings_ui;

// Sizes in pixels at a display scale of 100 %.
constexpr float kWidth = 680.0f;
constexpr float kTitleSize = 26.0f;
constexpr float kGap = 8.0f;          // between the paragraphs
constexpr float kButtonsGap = 12.0f;  // over the buttons

// Where installer/setup.iss puts the mod's settings, unless the player chooses another folder there.
constexpr const char *kInstalledModFolder = "%LOCALAPPDATA%\\Programs\\" DTVR_PRODUCT_NAME "\\mod";

void drawParagraph(const std::string &text) {
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::Dummy({0.0f, scaled(kGap)});
}

// An address or a folder, to read or to type.
void drawPlace(const char *place) {
    ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
    ImGui::TextWrapped("%s", place);
    ImGui::PopStyleColor();
    ImGui::Dummy({0.0f, scaled(kGap)});
}

bool drawContent(InstallerPanel &panel, const Texts &texts) {
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    {
        const BoldText bold(kTitleSize);
        ImGui::TextUnformatted(texts.of(Text::easyUpdates).c_str());
    }
    ImGui::Dummy({0.0f, scaled(kGap)});
    drawParagraph(texts.of(Text::easyUpdatesWhy));
    ImGui::TextWrapped("%s", texts.of(Text::easyUpdatesHow).c_str());
    drawPlace(kInstallerPage);
    ImGui::TextWrapped("%s", texts.of(Text::easyUpdatesSettings, {{.name = "file", .value = kSettingsFile}}).c_str());
    drawPlace(kInstalledModFolder);
    ImGui::Dummy({0.0f, scaled(kButtonsGap)});
    const bool openPage = drawPlainButton(texts.of(Text::easyUpdatesPage));
    ImGui::SameLine();
    if (drawPlainButton(texts.of(Text::updateLater)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        panel.open = false;
    }
    panel.fits = ImGui::GetItemRectMax().x <= right && ImGui::GetScrollMaxY() <= 0.0f;
    return openPage;
}

}  // namespace

bool drawInstallerPanel(InstallerPanel &panel, const Texts &texts) {
    bool openPage = false;
    drawPanelWindow("##installer", {kWidth, 0.0f}, panel.open, [&] { openPage = drawContent(panel, texts); });
    return openPage;
}

}  // namespace dtvr::launcher
