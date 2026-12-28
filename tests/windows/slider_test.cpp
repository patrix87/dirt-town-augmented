// slider_test.cpp - the settings' sliders under the mouse and the keyboard, in the Camera tab as the launcher draws it,
// with Dear ImGui and nothing that shows it.
#include "test.h"
#include <optional>
#include <set>
#include <imgui.h>
#include "common/settings.h"
#include "launcher/language_files.h"
#include "settings_ui/settings_tabs.h"

namespace {

using dtvr::settings_ui::SettingsView;

constexpr float kWidth = 900.0f;
constexpr float kHeight = 1000.0f;

// The Camera tab in a window over the whole display, a frame at a time.
class CameraTab {
  public:
    CameraTab() {
        ImGui::CreateContext();
        ImGuiIO &input = ImGui::GetIO();
        input.IniFilename = nullptr;
        input.DisplaySize = {kWidth, kHeight};
        // NOLINTNEXTLINE(bugprone-signed-bitwise): Dear ImGui defines its flags as int
        input.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        view.tab = dtvr::settings_ui::SettingsTab::camera;
        // Dear ImGui tells the rows apart by their names.
        view.texts = dtvr::launcher::englishTexts();
    }

    ~CameraTab() {
        ImGui::DestroyContext();
    }

    CameraTab(const CameraTab &) = delete;
    CameraTab &operator=(const CameraTab &) = delete;
    CameraTab(CameraTab &&) = delete;
    CameraTab &operator=(CameraTab &&) = delete;

    void frame() {
        constexpr float kFrameTime = 1.0f / 60.0f;
        ImGui::GetIO().DeltaTime = kFrameTime;
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0.0f, 0.0f});
        ImGui::SetNextWindowSize({kWidth, kHeight});
        ImGui::Begin("tab", nullptr, ImGuiWindowFlags_NoDecoration);
        dtvr::settings_ui::drawTab(view);
        ImGui::End();
        ImGui::Render();
    }

    void pointAt(ImVec2 place) {
        ImGui::GetIO().AddMousePosEvent(place.x, place.y);
        frame();
    }

    void press(bool down) {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, down);
        frame();
    }

    int &bump() {
        return view.settings.modes[dtvr::PlayMode::vr].driveBump;
    }

    // Where VR's slider of the bumps when driving is: the row a press in VR's column changes it from.
    std::optional<ImVec2> findBump() {
        constexpr float kInColumn = 400.0f;
        constexpr float kApart = 6.0f;
        const int before = bump();
        for (ImVec2 place{kInColumn, 0.0f}; place.y < kHeight; place.y += kApart) {
            pointAt(place);
            press(true);
            frame();
            press(false);
            if (bump() != before) {
                return place;
            }
        }
        return std::nullopt;
    }

    SettingsView view;
};

void ctrlClickAndType(CameraTab &tab, const char *typed) {
    ImGuiIO &input = ImGui::GetIO();
    input.AddKeyEvent(ImGuiMod_Ctrl, true);
    tab.frame();
    tab.press(true);
    tab.press(false);
    input.AddKeyEvent(ImGuiMod_Ctrl, false);
    tab.frame();
    input.AddInputCharactersUTF8(typed);
    tab.frame();
    tab.frame();
    input.AddKeyEvent(ImGuiKey_Enter, true);
    tab.frame();
    input.AddKeyEvent(ImGuiKey_Enter, false);
    tab.frame();
}

}  // namespace

TEST(a_dragged_slider_passes_every_round_value_and_no_other) {
    constexpr int kStep = 25;
    constexpr int kUsual = 500;
    CameraTab tab;
    tab.bump() = kUsual + 3;
    for (int i = 0; i < 3; i++) {
        tab.frame();
    }
    CHECK(tab.bump() == kUsual + 3);  // a typed value stays until its slider is moved
    const std::optional<ImVec2> slider = tab.findBump();
    CHECK(slider.has_value());
    if (!slider) {
        return;
    }
    tab.pointAt(*slider);
    tab.press(true);
    std::set<int> passed;
    for (int column = 0; column < static_cast<int>(kWidth); column++) {
        tab.pointAt({static_cast<float>(column), slider->y});
        passed.insert(tab.bump());
    }
    CHECK(passed.size() == dtvr::kMostBumpDamping / kStep + 1);
    for (const int value : passed) {
        CHECK(value % kStep == 0);
    }
    tab.press(false);
    CHECK(tab.bump() == dtvr::kMostBumpDamping);
}

TEST(any_value_can_be_typed_into_a_slider) {
    CameraTab tab;
    tab.frame();
    const std::optional<ImVec2> slider = tab.findBump();
    CHECK(slider.has_value());
    if (!slider) {
        return;
    }
    tab.pointAt(*slider);
    constexpr int kTyped = 503;
    ctrlClickAndType(tab, "503");
    CHECK(tab.bump() == kTyped);
    ctrlClickAndType(tab, "9999");
    CHECK(tab.bump() == dtvr::kMostBumpDamping);  // never more than the slider's own
    // Not in the mod's menu over the game, which takes no typed text then: a click there moves the slider.
    tab.view.started = tab.view.settings;
    ctrlClickAndType(tab, "503");
    CHECK(tab.bump() != kTyped && tab.bump() != dtvr::kMostBumpDamping);
}
