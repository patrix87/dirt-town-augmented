// update_panel.cpp - the update panel's look, drawn with Dear ImGui.
#include "launcher/update_panel.h"
#include <algorithm>
#include <imgui.h>
#include "settings_ui/style.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, written by CMake

namespace dtvr::launcher {
namespace {

using namespace settings_ui;

// Sizes in pixels at a display scale of 100 %.
constexpr float kWidth = 680.0f;
constexpr float kHeight = 640.0f;
constexpr float kMargin = 24.0f;  // from the window's edges, when it is too small for that
constexpr float kTitleSize = 26.0f;
constexpr float kNotesPadding = 14.0f;
constexpr float kNotesRounding = 6.0f;
constexpr float kBulletIndent = 18.0f;
constexpr float kLineGap = 4.0f;      // between the notes' lines
constexpr float kNotesGap = 6.0f;     // for an empty line of theirs
constexpr float kButtonsGap = 12.0f;  // over the buttons, and under the notes

constexpr const char *kName = "##update";

// The notes' text comes from the web: only ever drawn as it is, never a format nor a widget's name.
void drawNote(const NoteLine &line) {
    if (line.kind == NoteLine::Kind::gap) {
        ImGui::Dummy({0.0f, scaled(kNotesGap)});
        return;
    }
    if (line.kind == NoteLine::Kind::heading) {
        const BoldText bold;
        ImGui::PushStyleColor(ImGuiCol_Text, kYellow);
        ImGui::TextUnformatted(line.text.c_str());
        ImGui::PopStyleColor();
        return;
    }
    if (line.kind == NoteLine::Kind::text) {
        ImGui::TextUnformatted(line.text.c_str());
        return;
    }
    const float left = ImGui::GetCursorPosX() + scaled(kBulletIndent) * static_cast<float>(line.depth);
    ImGui::SetCursorPosX(left);
    ImGui::TextUnformatted("\u2022");
    ImGui::SameLine();
    ImGui::SetCursorPosX(left + scaled(kBulletIndent));  // where its next lines begin too
    ImGui::TextUnformatted(line.text.c_str());
}

void drawNotes(const std::vector<NoteLine> &notes, float height) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kBackground);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {scaled(kNotesPadding), scaled(kNotesPadding)});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, scaled(kNotesRounding));
    if (ImGui::BeginChild("notes", {0.0f, height}, ImGuiChildFlags_AlwaysUseWindowPadding)) {
        ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, scaled(kLineGap));
        ImGui::PushTextWrapPos(0.0f);  // at the right edge
        for (const NoteLine &line : notes) {
            drawNote(line);
        }
        ImGui::PopTextWrapPos();
        ImGui::PopStyleVar();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

// Whether the installer can be offered: only over a copy it installed, and for a release with one that can be checked.
bool canInstall(const UpdatePanel &panel) {
    return panel.installed && panel.release.installer.has_value();
}

// The line under the notes: what Update does, or why there is no such button or it is greyed.
std::string explanation(const UpdatePanel &panel, const Texts &texts) {
    if (!panel.installed) {
        return texts.of(Text::updateUnzipped);
    }
    if (!panel.release.installer) {
        return texts.of(Text::updateByHand);
    }
    if (panel.gameRunning) {
        return texts.of(Text::updateGameRunning);
    }
    constexpr std::uint64_t kMegabyte = 1000000;
    const std::string size = std::to_string((panel.release.installer->size + kMegabyte / 2) / kMegabyte);
    return texts.of(Text::updateHow, {{.name = "size", .value = size}});
}

void drawProgress(float progress, const Texts &texts) {
    constexpr float kPercent = 100.0f;
    const std::string percent = std::to_string(static_cast<int>(progress * kPercent));
    ImGui::TextUnformatted(texts.of(Text::updateDownloading, {{.name = "percent", .value = percent}}).c_str());
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kYellow);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, kBackground);
    ImGui::ProgressBar(progress, {-1.0f, 0.0f}, "");
    ImGui::PopStyleColor(2);
}

// The button that installs, the only yellow one. Whether the player pressed it.
bool drawInstallButton(bool can, const Texts &texts) {
    const GreyedOut greyed(!can);
    ImGui::PushStyleColor(ImGuiCol_Text, can ? kBackground : kText);  // dark on the yellow, light on the grey
    const BoldText bold;
    const bool pressed = ImGui::Button(texts.of(Text::updateInstall).c_str());
    ImGui::PopStyleColor();
    return pressed;
}

UpdateChoice drawButtons(UpdatePanel &panel, const Texts &texts) {
    if (panel.progress) {
        const GreyedOut greyed(panel.cancelling);
        return drawPlainButton(texts.of(Text::updateCancel)) ? UpdateChoice::cancel : UpdateChoice::none;
    }
    UpdateChoice choice = UpdateChoice::none;
    if (canInstall(panel)) {
        if (drawInstallButton(!panel.gameRunning, texts)) {
            choice = UpdateChoice::install;
        }
        ImGui::SameLine();
    }
    if (drawPlainButton(texts.of(Text::updatePage))) {
        choice = UpdateChoice::openPage;
    }
    ImGui::SameLine();
    if (drawPlainButton(texts.of(Text::updateLater)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        panel.open = false;
        panel.problem.clear();
    }
    return choice;
}

UpdateChoice drawContent(UpdatePanel &panel, const Texts &texts) {
    const ImGuiStyle &style = ImGui::GetStyle();
    const float width = ImGui::GetContentRegionAvail().x;
    const float right = ImGui::GetCursorScreenPos().x + width;
    {
        const BoldText bold(kTitleSize);
        ImGui::TextUnformatted((std::string(DTVR_PRODUCT_NAME) + " " + panel.release.version).c_str());
    }
    ImGui::TextColored(kFaintText, "%s", texts.of(Text::updateNotes).c_str());

    // The words under the notes take the room they need, and the notes the rest.
    const std::string words = explanation(panel, texts);
    const auto heightOf = [width](const std::string &text) {
        return ImGui::CalcTextSize(text.c_str(), nullptr, false, width).y;
    };
    constexpr float kGaps = 4.0f;  // between the notes and what is under them, down to the buttons
    float under = scaled(kButtonsGap) * 2.0f + ImGui::GetFrameHeight() + style.ItemSpacing.y * kGaps;
    under +=
        panel.progress ? ImGui::GetTextLineHeight() + style.ItemSpacing.y + ImGui::GetFrameHeight() : heightOf(words);
    under += panel.problem.empty() ? 0.0f : heightOf(panel.problem) + style.ItemSpacing.y;
    drawNotes(panel.notes, std::max(ImGui::GetContentRegionAvail().y - under, ImGui::GetTextLineHeight()));

    ImGui::Dummy({0.0f, scaled(kButtonsGap)});
    if (!panel.problem.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kRed);
        ImGui::TextWrapped("%s", panel.problem.c_str());
        ImGui::PopStyleColor();
    }
    if (panel.progress) {
        drawProgress(*panel.progress, texts);
    } else {
        ImGui::TextWrapped("%s", words.c_str());
    }
    ImGui::Dummy({0.0f, scaled(kButtonsGap)});
    const UpdateChoice choice = drawButtons(panel, texts);
    panel.fits = ImGui::GetItemRectMax().x <= right && ImGui::GetScrollMaxY() <= 0.0f;
    return choice;
}

}  // namespace

UpdateChoice drawUpdatePanel(UpdatePanel &panel, const Texts &texts) {
    if (!panel.open) {
        return UpdateChoice::none;
    }
    if (!ImGui::IsPopupOpen(kName)) {
        ImGui::OpenPopup(kName);
    }
    const ImGuiViewport *const window = ImGui::GetMainViewport();
    const ImVec2 room{window->Size.x - scaled(kMargin) * 2.0f, window->Size.y - scaled(kMargin) * 2.0f};
    ImGui::SetNextWindowPos(window->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(scaled(kWidth), room.x), std::min(scaled(kHeight), room.y)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, scaled(1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, kGreyed);
    UpdateChoice choice = UpdateChoice::none;
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    if (ImGui::BeginPopupModal(kName, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove)) {
        choice = drawContent(panel, texts);
        if (!panel.open) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    return choice;
}

}  // namespace dtvr::launcher
