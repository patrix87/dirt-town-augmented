// menu_test.cpp - the pure parts of the mod's settings menu: what the game still gets while it is open, its pointer,
// and its place on the flat game's window.
#include "test.h"
#include <cmath>
#include "common/menu_input.h"
#include "settings_ui/settings_tabs.h"
#include "ui/panel_layout.h"

namespace {

using dtvr::menu_input::Input;

constexpr double kTolerance = 1e-9;

}  // namespace

TEST(menu_lets_the_game_have_what_lets_go_and_what_is_not_input) {
    CHECK(dtvr::menu_input::gameKeeps(Input::keyUp) && dtvr::menu_input::gameKeeps(Input::mouseButtonUp));
    CHECK(dtvr::menu_input::gameKeeps(Input::padButtonUp) && dtvr::menu_input::gameKeeps(Input::joystickButtonUp));
    CHECK(dtvr::menu_input::gameKeeps(Input::other));  // quitting, the window, devices
    for (const Input taken :
         {Input::keyDown, Input::text, Input::mouseMotion, Input::mouseButtonDown, Input::mouseWheel,
          Input::padButtonDown, Input::padAxis, Input::joystickButtonDown, Input::joystickMotion}) {
        CHECK(!dtvr::menu_input::gameKeeps(taken));
    }
}

TEST(menu_pointer_stays_in_the_menu) {
    constexpr double kWidth = 900.0;
    constexpr double kHeight = 800.0;
    const dtvr::menu_input::Pointer middle{.x = kWidth * 0.5, .y = kHeight * 0.5};
    const dtvr::menu_input::Pointer moved = dtvr::menu_input::moved(middle, 10.0, -20.0, kWidth, kHeight);
    CHECK_NEAR(moved.x, 460.0, kTolerance);
    CHECK_NEAR(moved.y, 380.0, kTolerance);
    const dtvr::menu_input::Pointer far = dtvr::menu_input::moved(middle, 5000.0, -5000.0, kWidth, kHeight);
    CHECK_NEAR(far.x, kWidth - 1.0, kTolerance);
    CHECK_NEAR(far.y, 0.0, kTolerance);
    // Windows' cursor at 100 points from the window's corner, at 150 %, over a menu 60 pixels in.
    const dtvr::menu_input::Pointer under = dtvr::menu_input::under(100.0, 100.0, 1.5, 60.0, 30.0);
    CHECK_NEAR(under.x, 90.0, kTolerance);
    CHECK_NEAR(under.y, 120.0, kTolerance);
}

TEST(menu_on_the_window_is_in_the_middle_whole_and_in_shape) {
    constexpr double kAspect = 900.0 / 800.0;
    constexpr double kHeight = 1080.0;
    const dtvr::ui::WindowRect full = dtvr::ui::windowMenuPlace(1920.0, kHeight, kAspect);
    CHECK_NEAR(full.height, 972.0, kTolerance);  // 0.9 of the height
    CHECK_NEAR(full.width, std::floor(972.0 * kAspect), kTolerance);
    CHECK_NEAR(full.x + full.width * 0.5, 960.0, 0.5);
    CHECK_NEAR(full.y + full.height * 0.5, 540.0, 0.5);
    // A narrow window: as wide as 0.9 of it, still in shape.
    const dtvr::ui::WindowRect narrow = dtvr::ui::windowMenuPlace(600.0, kHeight, kAspect);
    CHECK_NEAR(narrow.width, 540.0, kTolerance);
    CHECK(narrow.x >= 0.0 && narrow.y >= 0.0 && narrow.height < kHeight);
    CHECK_NEAR(narrow.width / narrow.height, kAspect, 0.01);
}

TEST(menu_in_the_headset_hangs_ahead_of_where_the_player_looked) {
    constexpr double kAspect = 900.0 / 800.0;
    constexpr double kQuarterTurn = 1.5707963267948966;  // radians, to the left
    const dtvr::TrackingOrigin head{.position = {1.0, 1.7, 2.0}, .heading = kQuarterTurn};
    const dtvr::Panel menu = dtvr::ui::menuPanel(head, kAspect);
    CHECK_NEAR(menu.center.x, 0.0, 1e-9);  // 1 m ahead, to the left
    CHECK_NEAR(menu.center.y, 1.6, 1e-9);  // a little below the eyes
    CHECK_NEAR(menu.center.z, 2.0, 1e-9);
    CHECK_NEAR(menu.width, 1.0, kTolerance);
    CHECK_NEAR(menu.width / menu.height, kAspect, kTolerance);
    const dtvr::Vector3 facing = dtvr::rotate(menu.orientation, dtvr::kForward);
    CHECK_NEAR(facing.x, -1.0, 1e-9);       // facing the way the player looked
    CHECK_NEAR(facing.y, 0.0, kTolerance);  // upright
}

TEST(menu_keypad_goes_through_the_settings_and_the_tabs) {
    using dtvr::menu_input::Step;
    constexpr int kKeypad1 = 89;  // SDL's scancodes
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 7) == Step::up);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 1) == Step::down);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 3) == Step::left);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 5) == Step::right);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 4) == Step::act);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 6) == Step::previousTab);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 8) == Step::nextTab);
    CHECK(dtvr::menu_input::keypadStep(kKeypad1) == Step::none);  // 1, and the keys that are not the keypad's
    CHECK(dtvr::menu_input::keypadStep(kKeypad1 + 9) == Step::none);
    CHECK(dtvr::menu_input::keypadStep(4) == Step::none);
}

TEST(menu_tabs_go_round) {
    using dtvr::settings_ui::SettingsTab;
    CHECK(dtvr::settings_ui::tabAfter(SettingsTab::comfort, 1) == SettingsTab::camera);
    CHECK(dtvr::settings_ui::tabAfter(SettingsTab::keybinds, 1) == SettingsTab::qualityOfLife);
    CHECK(dtvr::settings_ui::tabAfter(SettingsTab::qualityOfLife, 1) == SettingsTab::comfort);
    CHECK(dtvr::settings_ui::tabAfter(SettingsTab::comfort, -1) == SettingsTab::qualityOfLife);
    CHECK(dtvr::settings_ui::tabAfter(SettingsTab::graphics, -4) == SettingsTab::keybinds);
}
