// controller_button_test.cpp - the buttons of any controller for the mod's actions: their names in the settings file
// and for the player, combos over two controllers, what the game must not see, and the choice beside switches that stay
// on.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include "common/button_words.h"
#include "common/controller_button.h"
#include "common/keys.h"
#include "common/mod_input.h"
#include "common/pad_capture.h"
#include "common/settings.h"
#include "launcher/language_files.h"

namespace {

using dtvr::ControllerButton;
using dtvr::KeyAction;
using dtvr::PadCombo;

constexpr dtvr::JoystickModel kRight{.vendor = 0x231D, .product = 0x0200};
constexpr dtvr::JoystickModel kLeft{.vendor = 0x231D, .product = 0x0201};
constexpr int kUp = 0;  // the ways of a hat
constexpr int kWayRight = 1;

// The player's number, from 1.
constexpr ControllerButton button(const dtvr::JoystickModel &model, int number) {
    return {.number = number - 1, .joystick = model};
}

constexpr ControllerButton hat(const dtvr::JoystickModel &model, int number, int way) {
    return {.number = dtvr::joystick::hatNumber(number - 1, way), .joystick = model};
}

constexpr ControllerButton kFive = button(kRight, 5);
constexpr ControllerButton kTwelve = button(kLeft, 12);
constexpr ControllerButton kHatUp = hat(kRight, 1, kUp);

}  // namespace

TEST(joystick_buttons_have_names_that_read_back) {
    CHECK(dtvr::buttonText(kFive) == "231D:0200/Button5");
    CHECK(dtvr::buttonText(kHatUp) == "231D:0200/Hat1Up");
    for (const dtvr::JoystickModel &model : {kRight, dtvr::JoystickModel{}, dtvr::JoystickModel{0xFFFF, 0xABCD}}) {
        for (int number = 0; number < dtvr::joystick::kNumbers; number++) {
            const ControllerButton one{.number = number, .joystick = model};
            CHECK(dtvr::controllerButton(dtvr::buttonText(one)) == one);
        }
        CHECK(dtvr::buttonText({.number = dtvr::joystick::kNumbers, .joystick = model}).empty());
    }
    CHECK(dtvr::controllerButton("231d:0200/Button5") == kFive);  // by hand, in small letters
    for (const PadCombo &combo : {PadCombo{.held = kFive, .button = kTwelve}, PadCombo{.button = kHatUp},
                                  PadCombo{.held = {dtvr::pad::kView}, .button = kHatUp}}) {
        CHECK(dtvr::padCombo(dtvr::padText(combo)) == combo);
    }
    CHECK(dtvr::padText({.held = kFive, .button = kTwelve}) == "231D:0200/Button5+231D:0201/Button12");
}

TEST(names_that_are_no_button_of_a_joystick_are_refused) {
    for (const char *name : {"231D:0200/Button0",
                             "231D:0200/Button257",
                             "231D:0200/Button05",
                             "231D:0200/Button",
                             "231D:0200/Button-5",
                             "231D:0200/Button 5",
                             "231D:0200/Button5x",
                             "231D:0200/Button99999999999",
                             "231D:0200/Hat0Up",
                             "231D:0200/Hat5Up",
                             "231D:0200/Hat1",
                             "231D:0200/HatUp",
                             "231D:0200/Hat1Over",
                             "231D:0200/",
                             "231D:0200",
                             "231D0200/Button5",
                             "231D:200/Button5",
                             "231D:02000/Button5",
                             "231G:0200/Button5",
                             "/Button5",
                             ":/Button5",
                             "231D:0200/A",
                             "Button5",
                             "231D:0200/Button5+",
                             "+231D:0200/Button5",
                             "231D:0200/Button5+231d:0200/Button5"}) {
        CHECK(!dtvr::padCombo(name));
    }
}

TEST(joystick_buttons_survive_the_file_and_an_unknown_name_changes_nothing) {
    dtvr::Settings chosen;
    chosen.keys.set(KeyAction::recenter, PadCombo{.button = kFive});
    chosen.keys.set(KeyAction::menu, PadCombo{.held = kTwelve, .button = {dtvr::pad::kButtonA}});
    const std::string file = dtvr::formatSettings(chosen);
    CHECK(file.find("pad_recenter = 231D:0200/Button5\n") != std::string::npos);
    CHECK(file.find("pad_menu = 231D:0201/Button12+A\n") != std::string::npos);
    CHECK(dtvr::parseSettings(file).keys == chosen.keys);
    const dtvr::ModKeys unread = dtvr::parseSettings("pad_recenter = 231D:0200/Slider1\npad_menu = 9/Button1\n").keys;
    CHECK(unread == dtvr::ModKeys{});
    // A file from before joysticks reads and is written as it was.
    const std::string old = "pad_recenter = off\npad_horizon = View+DPadUp\npad_menu = Menu\n";
    const std::string again = dtvr::formatSettings(dtvr::parseSettings(old));
    for (const char *line : {"pad_recenter = off\n", "pad_horizon = View+DPadUp\n", "pad_menu = Menu\n"}) {
        CHECK(again.find(line) != std::string::npos);
    }
}

TEST(a_held_combo_wins_over_the_plain_button_on_any_two_controllers) {
    dtvr::ModKeys keys;
    keys.set(KeyAction::horizon, PadCombo{.button = kFive});
    keys.set(KeyAction::menu, PadCombo{.held = kTwelve, .button = kFive});
    keys.set(KeyAction::crouch, PadCombo{.held = {dtvr::pad::kLB}, .button = kHatUp});
    const auto down = [&keys](const std::vector<ControllerButton> &joysticks, std::uint32_t gamepad = 0) {
        return dtvr::actionsDown(keys, {.buttons = {.gamepad = gamepad, .joysticks = joysticks}});
    };
    CHECK(down({kFive}).has(KeyAction::horizon) && !down({kFive}).has(KeyAction::menu));
    CHECK(down({kTwelve, kFive}).has(KeyAction::menu) && !down({kTwelve, kFive}).has(KeyAction::horizon));
    CHECK(down({kTwelve}).bits == 0 && down({kHatUp}).bits == 0);
    CHECK(down({kHatUp}, dtvr::mod_input::bit(dtvr::pad::kLB)).has(KeyAction::crouch));
    CHECK(down({button(kLeft, 5)}).bits == 0);  // another model's button of that number
    // To read in play: each once, and the gamepad's apart.
    const std::vector<dtvr::BoundButton> used{{.button = kHatUp}, {.button = kTwelve, .held = true}, {.button = kFive}};
    CHECK(std::ranges::is_permutation(dtvr::joystickButtonsUsed(keys), used));
    CHECK(dtvr::joystickButtonsUsed({}).empty() && !dtvr::hidesJoystickButtons({}));
    CHECK(dtvr::padButtonsUsed(keys) ==
          (dtvr::mod_input::bit(dtvr::pad::kLB) | dtvr::mod_input::bit(dtvr::pad::kLeftStick)));
}

TEST(the_game_does_not_see_a_combos_second_button_while_the_first_is_held) {
    dtvr::ModKeys keys;
    keys.set(KeyAction::horizon, PadCombo{.button = kFive});
    CHECK(!dtvr::hidesJoystickButtons(keys));  // alone, the game sees it
    keys.set(KeyAction::menu, PadCombo{.held = kTwelve, .button = kFive});
    keys.set(KeyAction::crouch, PadCombo{.held = kTwelve, .button = {dtvr::pad::kButtonA}});
    CHECK(dtvr::hidesJoystickButtons(keys));
    const std::array both{kTwelve, kFive};
    CHECK(dtvr::hiddenFromGame(keys, kFive, {.joysticks = both}));
    CHECK(!dtvr::hiddenFromGame(keys, kTwelve, {.joysticks = both}));
    CHECK(!dtvr::hiddenFromGame(keys, kFive, {.joysticks = std::span(both).last(1)}));
    CHECK(dtvr::hiddenFromGame(keys, {dtvr::pad::kButtonA}, {.gamepad = 1, .joysticks = both}));
    CHECK(!dtvr::hiddenFromGame(keys, {dtvr::pad::kButtonA}, {.gamepad = 1}));
    // The reverse: a gamepad's button held, a joystick's pressed.
    keys.set(KeyAction::menu, PadCombo{.held = {dtvr::pad::kLB}, .button = kFive});
    CHECK(dtvr::hiddenFromGame(keys, kFive, {.gamepad = dtvr::mod_input::bit(dtvr::pad::kLB), .joysticks = both}));
    CHECK(!dtvr::hiddenFromGame(keys, kFive, {.joysticks = both}));
}

TEST(only_the_gamepads_buttons_pressed_with_a_held_one_are_looked_at_to_hide) {
    dtvr::ModKeys keys;
    CHECK(dtvr::padButtonsToHide(keys) == 0);  // Recenter View's left stick, alone
    keys.set(KeyAction::horizon, PadCombo{.button = {dtvr::pad::kButtonY}});
    keys.set(KeyAction::crouch, PadCombo{.held = {dtvr::pad::kLB}, .button = kFive});
    CHECK(dtvr::padButtonsToHide(keys) == 0);
    keys.set(KeyAction::menu, PadCombo{.held = kTwelve, .button = {dtvr::pad::kButtonA}});
    CHECK(dtvr::padButtonsToHide(keys) == dtvr::mod_input::bit(dtvr::pad::kButtonA));
    keys.set(KeyAction::crouch, PadCombo{.held = {dtvr::pad::kLB}, .button = {dtvr::pad::kDPadUp}});
    CHECK(dtvr::padButtonsToHide(keys) ==
          (dtvr::mod_input::bit(dtvr::pad::kButtonA) | dtvr::mod_input::bit(dtvr::pad::kDPadUp)));
}

TEST(a_switch_that_stays_on_is_not_chosen_and_does_not_hold_up_the_choice) {
    const std::array switchedOn{kTwelve};
    const std::array onAndFive{kTwelve, kFive};
    const std::array onAndTwo{kTwelve, kFive, kHatUp};
    dtvr::PadCapture capture({.joysticks = switchedOn});
    CHECK(!capture.update({.joysticks = switchedOn}));
    CHECK(!capture.update({.joysticks = onAndFive}));
    CHECK((capture.update({.joysticks = switchedOn}) == PadCombo{.button = kFive}));
    // A combo of two others too.
    CHECK(!capture.update({.joysticks = onAndFive}));
    CHECK(!capture.update({.joysticks = onAndTwo}));
    CHECK(!capture.update({.joysticks = onAndFive}));
    CHECK((capture.update({.joysticks = switchedOn}) == PadCombo{.held = kFive, .button = kHatUp}));
    // Switched off and on again, it is chosen as any other, once it is off.
    CHECK(!capture.update({}));
    CHECK(!capture.update({.joysticks = switchedOn}));
    CHECK((capture.update({}) == PadCombo{.button = kTwelve}));
}

TEST(a_thumb_that_rolls_over_a_hat_chooses_one_direction) {
    const std::array upward{kHatUp};
    const std::array between{kHatUp, hat(kRight, 1, kWayRight)};
    const std::array other{hat(kRight, 1, kWayRight)};
    dtvr::PadCapture capture;
    CHECK(!capture.update({.joysticks = upward}));
    CHECK(!capture.update({.joysticks = between}));
    CHECK((capture.update({.joysticks = other}) == PadCombo{.button = kHatUp}));
    // A stick's button with a gamepad's is a combo.
    CHECK(!capture.update({.gamepad = 1, .joysticks = other}));
    CHECK(!capture.update({.gamepad = 1, .joysticks = upward}));
    CHECK((capture.update({}) == PadCombo{.held = {dtvr::pad::kButtonA}, .button = kHatUp}));
}

TEST(buttons_in_the_players_words) {
    const dtvr::Texts texts = dtvr::launcher::englishTexts();
    CHECK(dtvr::comboWords(texts, {.button = kFive}) == "Button 5");
    CHECK(dtvr::comboWords(texts, {.button = kHatUp}) == "Hat Up");
    CHECK(dtvr::comboWords(texts, {.button = hat(kRight, 2, kWayRight)}) == "Hat 2 Right");
    CHECK(dtvr::comboWords(texts, {.held = kFive, .button = kTwelve}) == "Btn 5+Btn 12");
    CHECK(dtvr::comboWords(texts, {.held = {dtvr::pad::kView}, .button = {dtvr::pad::kDPadUp}}) == "View+DPadUp");
    const std::array connected{dtvr::JoystickName{.model = kRight, .name = "Gladiator"}};
    CHECK(dtvr::comboTip(texts, {.held = kFive, .button = kTwelve}, connected) ==
          "Gladiator: Button 5\n231D:0201: Button 12");
    CHECK(dtvr::comboTip(texts, {.held = {dtvr::pad::kView}, .button = kHatUp}, connected) ==
          "View\nGladiator: Hat Up");
    CHECK(dtvr::comboTip(texts, {.button = {dtvr::pad::kView}}, connected).empty());
}
