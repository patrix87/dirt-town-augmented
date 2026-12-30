// panel_window.cpp - the frame of a panel over the launcher's window, drawn with Dear ImGui.
#include "launcher/panel_window.h"
#include <algorithm>
#include "settings_ui/style.h"

namespace dtvr::launcher {
namespace {

using namespace settings_ui;

constexpr float kMargin = 24.0f;  // pixels at 100 %, from the window's edges, when it is too small for the panel

}  // namespace

void drawPanelWindow(const char *name, ImVec2 size, const bool &open, const std::function<void()> &content) {
    if (!open) {
        return;
    }
    if (!ImGui::IsPopupOpen(name)) {
        ImGui::OpenPopup(name);
    }
    const ImGuiViewport *const window = ImGui::GetMainViewport();
    const ImVec2 room{window->Size.x - scaled(kMargin) * 2.0f, window->Size.y - scaled(kMargin) * 2.0f};
    ImGui::SetNextWindowPos(window->GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSizeConstraints({0.0f, 0.0f}, room);
    ImGui::SetNextWindowSize({std::min(scaled(size.x), room.x), std::min(scaled(size.y), room.y)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, scaled(1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, kGreyed);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
    if (ImGui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove)) {
        content();
        if (!open) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

}  // namespace dtvr::launcher
