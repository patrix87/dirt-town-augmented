// common_test.cpp - the pure helpers of src/common: log lines and SDL version numbers.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <string_view>
#include "common/machine_values.h"
#include "common/frame_times.h"
#include "common/settings.h"
#include "common/slider_steps.h"
#include "common/log_line.h"
#include "common/mod_input.h"
#include "common/performance_stats.h"
#include "common/sdl_version.h"

namespace {

// VR's settings, which a file's line without a mode gives both modes.
dtvr::ModeSettings inVr(const dtvr::Settings &settings) {
    return settings.modes[dtvr::PlayMode::vr];
}

}  // namespace

TEST(log_line_has_aligned_seconds) {
    constexpr double kAnHourIn = 3723.4567;
    CHECK(dtvr::logLine(0.0, "loaded") == "[    0.000] loaded");
    CHECK(dtvr::logLine(kAnHourIn, "an hour in") == "[ 3723.457] an hour in");
}

TEST(sdl_version_from_packed_number) {
    CHECK(dtvr::sdlVersionText(3004022) == "3.4.22");
    CHECK(dtvr::sdlVersionText(3010000) == "3.10.0");
}

TEST(settings_survive_their_file) {
    constexpr int kResolution = 70;  // percent
    dtvr::Settings changed{.viewKey = 'V', .resolution = kResolution, .debug = !dtvr::kDebugBuild};
    changed.modes[dtvr::PlayMode::vr] = {
        .firstPerson = false, .levelHorizon = true, .mouseLook = false, .hideDriver = false, .seatTravel = true};
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(inVr(read).levelHorizon && inVr(read).seatTravel && !inVr(read).mouseLook);
    CHECK(!inVr(read).hideDriver && !inVr(read).firstPerson && read.viewKey == 'V' && read.resolution == kResolution);
    CHECK(read.debug == !dtvr::kDebugBuild);
}

// Each mode keeps its own: what the player chose for VR stays VR's, and the desktop's the desktop's, each on lines of
// its own (product owner, 2026-12-24). A file from before the modes gives its one choice to both, and a mode's own
// line wins over it, before or after it.
TEST(settings_are_kept_for_each_mode) {
    using dtvr::PlayMode;
    constexpr int kMirrors = 300;
    constexpr int kSticks = 20;
    dtvr::Settings changed;
    changed.modes[PlayMode::vr].smoothing = dtvr::Smoothing::dlssQuality;
    changed.modes[PlayMode::desktop].smoothing = dtvr::Smoothing::taa;
    changed.modes[PlayMode::desktop].firstPerson = false;
    changed.modes[PlayMode::vr].mirrorView = kMirrors;
    changed.modes[PlayMode::desktop].outlineSticks = kSticks;
    changed.modes[PlayMode::desktop].seatCamera = false;  // the game's own cab camera
    const std::string text = dtvr::formatSettings(changed);
    CHECK(text.find("cab_camera_vr = seat\n") != std::string::npos);
    CHECK(text.find("cab_camera_desktop = game\n") != std::string::npos);
    CHECK(text.find("smoothing_vr = dlss_quality\n") != std::string::npos);
    CHECK(text.find("smoothing_desktop = taa\n") != std::string::npos);
    CHECK(text.find("first_person_vr = on\nlevel_horizon_vr") != std::string::npos);
    CHECK(text.find("first_person_desktop = off\n") != std::string::npos);
    CHECK(text.find("\nsmoothing = ") == std::string::npos && text.find("\nfirst_person = ") == std::string::npos);
    const dtvr::Settings read = dtvr::parseSettings(text);
    CHECK(read.modes[PlayMode::vr].smoothing == dtvr::Smoothing::dlssQuality);
    CHECK(read.modes[PlayMode::desktop].smoothing == dtvr::Smoothing::taa);
    CHECK(read.modes[PlayMode::vr].firstPerson && !read.modes[PlayMode::desktop].firstPerson);
    CHECK(read.modes[PlayMode::vr].mirrorView == kMirrors);
    CHECK(read.modes[PlayMode::desktop].mirrorView == dtvr::kDefaultMirrorView);
    CHECK(read.modes[PlayMode::desktop].outlineSticks == kSticks);
    CHECK(read.modes[PlayMode::vr].outlineSticks == dtvr::kLeastOutline);
    CHECK(read.modes[PlayMode::vr].seatCamera && !read.modes[PlayMode::desktop].seatCamera);
    CHECK(inVr(dtvr::parseSettings("cab_camera_vr = sideways\n")).seatCamera);  // not a camera: the mod's
    CHECK(dtvr::formatSettings(read) == text);
    const dtvr::Settings older = dtvr::parseSettings("smoothing_desktop = smaa\nsmoothing = taa\nlevel_horizon = on\n"
                                                     "outline_width = 50\nlevel_horizon_vr = off\n");
    CHECK(older.modes[PlayMode::vr].smoothing == dtvr::Smoothing::taa);
    CHECK(older.modes[PlayMode::desktop].smoothing == dtvr::Smoothing::smaa);
    CHECK(!older.modes[PlayMode::vr].levelHorizon && older.modes[PlayMode::desktop].levelHorizon);
    constexpr int kHalf = 50;  // percent, as the older line has it
    CHECK(older.modes[PlayMode::vr].outlineMachines == kHalf && older.modes[PlayMode::desktop].outlineNature == kHalf);
}

TEST(keys_have_names_both_ways) {
    for (int code = 0; code < 256; code++) {
        const std::string_view name = dtvr::keyName(code);
        CHECK(name.empty() || dtvr::keyCode(name) == code);
    }
    CHECK(dtvr::keyName(dtvr::key::kF5) == "F5");
    CHECK(dtvr::keyName(dtvr::key::kPageDown) == "PageDown");
    CHECK(dtvr::keyName(dtvr::key::kLetterA) == "A");
    CHECK(dtvr::keyName(dtvr::key::kDigit0) == "0");
    CHECK(dtvr::keyName(dtvr::key::kKeypad0) == "Keypad0");
    CHECK(!dtvr::keyCode("Escape"));  // the game's menu
    CHECK(!dtvr::keyCode(""));
    CHECK(dtvr::gameUses({.key = dtvr::key::kF1}) && !dtvr::gameUses({.key = dtvr::key::kF5}));
    CHECK((dtvr::gameUses({.key = 43, .modifiers = dtvr::modifier::kShift}) && !dtvr::gameUses({.key = 43})));  // Tab
}

TEST(the_key_between_vr_and_the_desktop_is_free_in_the_game_and_the_mod) {
    const dtvr::ModKeys keys;
    const dtvr::KeyCombo &combo = keys.of(dtvr::KeyAction::switchVr);
    CHECK(dtvr::comboText(combo) == "F10" && !dtvr::gameUses(combo));
    CHECK(std::ranges::count(keys.keys, combo) == 1);
    CHECK(!keys.padOf(dtvr::KeyAction::switchVr).isSet());
    // It can be bound on the gamepad, and both are kept.
    dtvr::Settings chosen;
    chosen.keys.set(dtvr::KeyAction::switchVr, dtvr::PadCombo{.held = dtvr::pad::kLB, .button = dtvr::pad::kButtonY});
    CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).keys == chosen.keys);
}

// Every key of a European (ISO) keyboard can be chosen, by where it is, with a name the settings file keeps: the
// tester's could not choose some (2026-12-23). The launcher took keys from Dear ImGui, which knows some by what they
// type and has no name for a German keyboard's Ü, Ö, Ä, ß or < keys.
TEST(every_key_of_a_european_keyboard_has_a_name) {
    constexpr int kFirstSign = 45;  // Minus, the ß key of a German keyboard
    constexpr int kLastSign = 57;   // CapsLock
    for (int code = kFirstSign; code <= kLastSign; code++) {
        CHECK(!dtvr::keyName(code).empty());
    }
    constexpr int kIsoKey = 100;  // beside the left Shift: < > on a German or French keyboard
    constexpr int kIsoHash = 50;  // beside Enter: # ' on a German keyboard
    CHECK(dtvr::keyName(kIsoKey) == "NonUSBackslash" && dtvr::keyCode("NonUSBackslash") == kIsoKey);
    CHECK(dtvr::keyName(kIsoHash) == "NonUSHash");
    constexpr int kF24 = 115;
    constexpr int kLang5 = 148;
    CHECK(dtvr::keyName(kF24) == "F24" && !dtvr::keyName(kLang5).empty());
    // The names of the first release stay.
    CHECK(dtvr::keyCode("KeypadEnter") == std::optional<int>(88) && dtvr::keyCode("Up") == std::optional<int>(82));
    CHECK(dtvr::keyCombo(dtvr::comboText({.key = kIsoKey, .modifiers = dtvr::modifier::kCtrl})) ==
          std::optional<dtvr::KeyCombo>(dtvr::KeyCombo{.key = kIsoKey, .modifiers = dtvr::modifier::kCtrl}));
}

// A key is chosen as it goes down, with the modifiers held; a modifier alone, as for Crouch, as it comes up.
TEST(the_player_chooses_a_key_with_its_modifiers_or_a_modifier_alone) {
    using dtvr::key::kF5;
    using dtvr::key::kLeftCtrl;
    using dtvr::modifier::kCtrl;
    dtvr::KeyChooser chooser;
    CHECK(!chooser.stroke({.key = kLeftCtrl, .down = true, .modifiers = kCtrl}));
    CHECK(chooser.stroke({.key = kF5, .down = true, .modifiers = kCtrl}) ==
          std::optional(dtvr::KeyCombo{.key = kF5, .modifiers = kCtrl}));
    CHECK(!chooser.stroke({.key = kF5, .modifiers = kCtrl}));
    CHECK(!chooser.stroke({.key = kLeftCtrl}));  // it was F5's
    CHECK(!chooser.stroke({.key = kLeftCtrl, .down = true, .modifiers = kCtrl}));
    CHECK(chooser.stroke({.key = kLeftCtrl}) == std::optional(dtvr::KeyCombo{.key = kLeftCtrl}));
    CHECK(!chooser.stroke({.key = kLeftCtrl}));
    constexpr int kEscape = 41;
    constexpr int kNoName = 200;
    constexpr int kWindows = 227;  // Windows' own key
    for (const int code : {kEscape, kNoName, kWindows}) {
        CHECK(!chooser.stroke({.key = code, .down = true}) && !chooser.stroke({.key = code}));
    }
}

TEST(crouch_is_held_with_a_key_of_its_own) {
    const dtvr::ModKeys keys;
    const dtvr::KeyCombo &combo = keys.of(dtvr::KeyAction::crouch);
    CHECK(dtvr::comboText(combo) == "LeftCtrl" && dtvr::keyCombo("LeftCtrl") == combo && !dtvr::gameUses(combo));
    std::array<bool, 512> state{};
    state[dtvr::key::kLeftCtrl] = true;
    CHECK(dtvr::actionsDown(keys, {.keys = state.data()}).has(dtvr::KeyAction::crouch));
    state[dtvr::key::kLeftShift] = true;  // held to run
    CHECK(dtvr::actionsDown(keys, {.keys = state.data()}).has(dtvr::KeyAction::crouch));
}

TEST(key_and_pad_combos_have_names_both_ways) {
    const dtvr::KeyCombo ctrlShiftF5{.key = dtvr::key::kF5,
                                     .modifiers = dtvr::modifier::kCtrl | dtvr::modifier::kShift};
    CHECK(dtvr::comboText(ctrlShiftF5) == "Ctrl+Shift+F5");
    CHECK(dtvr::keyCombo("Ctrl+Shift+F5") == ctrlShiftF5);
    CHECK(dtvr::keyCombo("Shift+Ctrl+F5") == ctrlShiftF5);  // in any order
    CHECK(dtvr::keyCombo("KeypadPlus") == dtvr::KeyCombo{.key = 87});
    CHECK(!dtvr::keyCombo("Win+F5") && !dtvr::keyCombo("Ctrl+") && !dtvr::keyCombo("Ctrl"));
    const dtvr::PadCombo viewUp{.held = 4, .button = 11};
    CHECK(dtvr::padText(viewUp) == "View+DPadUp" && dtvr::padCombo("View+DPadUp") == viewUp);
    CHECK(dtvr::padText({}) == "none" && dtvr::padCombo("none") == dtvr::PadCombo{});
    CHECK((dtvr::padCombo("A") == dtvr::PadCombo{.held = dtvr::pad::kNone, .button = 0}));
    CHECK(!dtvr::padCombo("A+A") && !dtvr::padCombo("Guide") && !dtvr::padCombo("+A") && !dtvr::padCombo(""));
}

TEST(actions_down_from_keys_and_buttons) {
    dtvr::ModKeys keys;  // F5 recenters, F6 levels the horizon
    keys.set(dtvr::KeyAction::firstPerson, dtvr::KeyCombo{.key = dtvr::key::kF5, .modifiers = dtvr::modifier::kCtrl});
    std::array<bool, 512> state{};
    const auto down = [&](std::uint32_t buttons = 0) {
        return dtvr::actionsDown(keys, {.keys = state.data(), .buttons = buttons});
    };
    state[dtvr::key::kF5] = true;
    CHECK(down().has(dtvr::KeyAction::recenter) && !down().has(dtvr::KeyAction::firstPerson));
    state[dtvr::key::kLeftShift] = true;  // held to run: F5 still recenters
    CHECK(down().has(dtvr::KeyAction::recenter));
    state[dtvr::key::kRightCtrl] = true;  // Ctrl+F5 has an action of its own: only that one
    CHECK(down().has(dtvr::KeyAction::firstPerson) && !down().has(dtvr::KeyAction::recenter));
    state = {};
    using namespace dtvr::pad;
    keys.set(dtvr::KeyAction::horizon, dtvr::PadCombo{.held = kNone, .button = kDPadUp});
    keys.set(dtvr::KeyAction::eyesUp, dtvr::PadCombo{.held = kView, .button = kDPadUp});
    constexpr std::uint32_t kViewBit = dtvr::mod_input::bit(kView);
    constexpr std::uint32_t kUpBit = dtvr::mod_input::bit(kDPadUp);
    CHECK(down(kUpBit).has(dtvr::KeyAction::horizon) && !down(kUpBit).has(dtvr::KeyAction::eyesUp));
    CHECK(down(kViewBit | kUpBit).has(dtvr::KeyAction::eyesUp) &&
          !down(kViewBit | kUpBit).has(dtvr::KeyAction::horizon));
    CHECK(down(kViewBit).bits == 0);
    CHECK(dtvr::padButtonsUsed(keys) == (kViewBit | kUpBit | dtvr::mod_input::bit(kLeftStick)));
    CHECK(dtvr::padButtonsUsed({}) == dtvr::mod_input::bit(kLeftStick));  // Recenter View's, by default
    CHECK(dtvr::hiddenFromGame(keys, kDPadUp, kViewBit | kUpBit) && !dtvr::hiddenFromGame(keys, kDPadUp, kUpBit));
    CHECK(!dtvr::hiddenFromGame(keys, kView, kViewBit | kUpBit));  // the held one: the game sees it
}

// Recenter View's button by default is the game's own to look ahead, the left stick pushed in: it recenters where the
// game looks ahead with it, once a push, and the game always sees it.
TEST(the_left_stick_recenters_where_the_game_looks_ahead_with_it_once_for_each_push) {
    constexpr std::uint32_t kStick = dtvr::mod_input::bit(dtvr::pad::kLeftStick);
    const dtvr::ModKeys keys;
    CHECK(keys.padOf(dtvr::KeyAction::recenter) == dtvr::kGameRecenter);
    dtvr::StickClick click;
    const auto recenters = [&](std::uint32_t buttons, bool looksAhead) {
        return dtvr::actionsDown(keys, {.buttons = buttons, .stickClicked = click.clicked(buttons, looksAhead)})
            .has(dtvr::KeyAction::recenter);
    };
    CHECK(recenters(kStick, true));
    CHECK(!recenters(kStick, true));  // still in: no hold, which would reset the camera offset
    CHECK(!recenters(0, true));
    CHECK(recenters(kStick, true));  // the next push
    CHECK(!recenters(0, false));
    CHECK(!recenters(kStick, false));  // on foot and outside a machine: the game's
    CHECK(!recenters(kStick, true));   // still in on getting into a cab
    CHECK(!dtvr::hiddenFromGame(keys, dtvr::pad::kLeftStick, kStick));
}

// Any other button acts as the key does, everywhere and held; the left stick is then the game's alone.
TEST(another_button_recenters_everywhere_as_the_key_does) {
    using dtvr::KeyAction;
    constexpr std::uint32_t kStick = dtvr::mod_input::bit(dtvr::pad::kLeftStick);
    constexpr std::uint32_t kYellow = dtvr::mod_input::bit(dtvr::pad::kButtonY);
    dtvr::ModKeys keys;
    keys.set(KeyAction::recenter, dtvr::PadCombo{.button = dtvr::pad::kButtonY});
    CHECK(dtvr::actionsDown(keys, {.buttons = kYellow}).has(KeyAction::recenter));
    CHECK(dtvr::actionsDown(keys, {.buttons = kStick, .stickClicked = true}).bits == 0);
    keys.set(KeyAction::recenter, dtvr::PadCombo{});
    CHECK(dtvr::actionsDown(keys, {.buttons = kStick, .stickClicked = true}).bits == 0);
    // The stick given to another action is that one's as any button is.
    keys.set(KeyAction::horizon, dtvr::kGameRecenter);
    CHECK(dtvr::actionsDown(keys, {.buttons = kStick}).has(KeyAction::horizon));
}

TEST(recenters_button_survives_the_file) {
    using dtvr::KeyAction;
    const auto readBack = [](dtvr::PadCombo combo) {
        dtvr::Settings chosen;
        chosen.keys.set(KeyAction::recenter, combo);
        return dtvr::parseSettings(dtvr::formatSettings(chosen)).keys.padOf(KeyAction::recenter);
    };
    CHECK(readBack(dtvr::kGameRecenter) == dtvr::kGameRecenter);
    CHECK(readBack({}) == dtvr::PadCombo{});  // taken away: not the default again
    const dtvr::PadCombo viewUp{.held = dtvr::pad::kView, .button = dtvr::pad::kDPadUp};
    CHECK(readBack(viewUp) == viewUp);
    // Files from before the default said "none" without the player's choice.
    CHECK(dtvr::parseSettings("pad_recenter = none").keys.padOf(KeyAction::recenter) == dtvr::kGameRecenter);
    CHECK(dtvr::parseSettings("pad_recenter = off").keys.padOf(KeyAction::recenter) == dtvr::PadCombo{});
    // The other actions have no button by default, and "none" as before.
    CHECK(dtvr::formatSettings({}).find("pad_horizon = none\n") != std::string::npos);
}

TEST(smoothing_is_off_until_the_player_chooses_smaa) {
    CHECK(inVr(dtvr::Settings()).smoothing == dtvr::Smoothing::off);
    CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings({}))).smoothing == dtvr::Smoothing::off);
    dtvr::Settings chosen;
    chosen.modes[dtvr::PlayMode::vr].smoothing = dtvr::Smoothing::smaa;
    CHECK(dtvr::formatSettings(chosen).find("smoothing_vr = smaa\n") != std::string::npos);
    CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings(chosen))).smoothing == dtvr::Smoothing::smaa);
    CHECK(inVr(dtvr::parseSettings("smoothing = smaa\nsmoothing = off")).smoothing == dtvr::Smoothing::off);
    // Not a way of smoothing the mod has: what was chosen stays.
    CHECK(inVr(dtvr::parseSettings("smoothing = smaa\nsmoothing = on")).smoothing == dtvr::Smoothing::smaa);
    CHECK(inVr(dtvr::parseSettings("smoothing = fxaa")).smoothing == dtvr::Smoothing::off);
}

// The view of SMAA's edges is gone (2026-12-23): a file that still chose it gets SMAA, and writes it so.
TEST(an_older_choice_of_smaas_edges_is_read_as_smaa) {
    using dtvr::Smoothing;
    const dtvr::Settings read = dtvr::parseSettings("smoothing = edges");
    CHECK(inVr(read).smoothing == Smoothing::smaa);
    CHECK(dtvr::formatSettings(read).find("smoothing_vr = smaa\n") != std::string::npos);
    CHECK(dtvr::nextSmoothing(Smoothing::off, {.taa = false, .dlss = false}) == Smoothing::smaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, {.taa = false, .dlss = false}) == Smoothing::off);
}

// The mod's own smoothing over frames runs on every graphics card: the key gets to it after SMAA, and
// from it to DLAA where that works.
TEST(taa_is_a_choice_and_the_key_reaches_it_after_smaa) {
    using dtvr::Smoothing;
    dtvr::Settings chosen;
    chosen.modes[dtvr::PlayMode::vr].smoothing = Smoothing::taa;
    CHECK(dtvr::formatSettings(chosen).find("smoothing_vr = taa\n") != std::string::npos);
    CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings(chosen))).smoothing == Smoothing::taa);
    CHECK(!dtvr::isDlss(Smoothing::taa));
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, {.taa = true, .dlss = false}) == Smoothing::taa);
    CHECK(dtvr::nextSmoothing(Smoothing::taa, {.taa = true, .dlss = false}) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::taa, {.taa = true, .dlss = true}) == Smoothing::dlaa);
    // Where its pass could not be made, the key leaves it out, and after a failure in play it goes on.
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, {.taa = false, .dlss = true}) == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::taa, {.taa = false, .dlss = false}) == Smoothing::off);
    // The whole round with everything: off, SMAA, TAA, DLAA, then every DLSS (below), off.
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, {.taa = true, .dlss = true}) == Smoothing::dlssUltra);
}

// DLAA only runs on an NVIDIA RTX graphics card: the key gets to it where it works, after SMAA.
TEST(dlaa_is_a_choice_and_the_key_reaches_it_where_it_works) {
    using dtvr::Smoothing;
    dtvr::Settings chosen;
    chosen.modes[dtvr::PlayMode::vr].smoothing = Smoothing::dlaa;
    CHECK(dtvr::formatSettings(chosen).find("smoothing_vr = dlaa\n") != std::string::npos);
    CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings(chosen))).smoothing == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, {.taa = false, .dlss = true}) == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, {.taa = false, .dlss = true}) == Smoothing::dlssUltra);
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, {.taa = false, .dlss = false}) == Smoothing::off);
}

// After DLAA, the key goes through every DLSS, from the sharpest to the fastest, where DLSS runs, then back to off.
TEST(the_key_goes_through_every_dlss_after_dlaa) {
    using dtvr::Smoothing;
    for (const Smoothing dlss :
         {Smoothing::dlssUltra, Smoothing::dlssQuality, Smoothing::dlssBalanced, Smoothing::dlssPerformance}) {
        dtvr::Settings chosen;
        chosen.modes[dtvr::PlayMode::vr].smoothing = dlss;
        CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings(chosen))).smoothing == dlss);
        CHECK(dtvr::isDlss(dlss));
        CHECK(dtvr::nextSmoothing(dlss, {.taa = true, .dlss = false}) == Smoothing::off);  // DLSS stopped working
    }
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, {.taa = true, .dlss = true}) == Smoothing::dlssUltra);
    CHECK(dtvr::nextSmoothing(Smoothing::dlssUltra, {.taa = true, .dlss = true}) == Smoothing::dlssQuality);
    CHECK(dtvr::nextSmoothing(Smoothing::dlssQuality, {.taa = true, .dlss = true}) == Smoothing::dlssBalanced);
    CHECK(dtvr::nextSmoothing(Smoothing::dlssBalanced, {.taa = true, .dlss = true}) == Smoothing::dlssPerformance);
    CHECK(dtvr::nextSmoothing(Smoothing::dlssPerformance, {.taa = true, .dlss = true}) == Smoothing::off);
    CHECK(!dtvr::isDlss(Smoothing::dlaa) && !dtvr::isDlss(Smoothing::smaa) && !dtvr::isDlss(Smoothing::off));
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, {.taa = false, .dlss = false}) == Smoothing::off);
}

// AMD's FSR runs on every graphics card: after the last DLSS, or after TAA where DLSS does not run, the key goes
// through Native AA and every FSR that enlarges, then back to off.
TEST(the_key_goes_through_every_fsr_after_dlss) {
    using dtvr::Smoothing;
    for (const Smoothing fsr :
         {Smoothing::fsrNative, Smoothing::fsrQuality, Smoothing::fsrBalanced, Smoothing::fsrPerformance}) {
        dtvr::Settings chosen;
        chosen.modes[dtvr::PlayMode::vr].smoothing = fsr;
        CHECK(inVr(dtvr::parseSettings(dtvr::formatSettings(chosen))).smoothing == fsr);
        CHECK(dtvr::isFsr(fsr) && !dtvr::isDlss(fsr) && dtvr::overFrames(fsr));
        CHECK(dtvr::enlarges(fsr) == (fsr != Smoothing::fsrNative));
    }
    CHECK(inVr(dtvr::parseSettings("smoothing = fsr_balanced")).smoothing == Smoothing::fsrBalanced);
    const dtvr::SmoothingWorks every{.taa = true, .dlss = true, .fsr = true};
    CHECK(dtvr::nextSmoothing(Smoothing::dlssPerformance, every) == Smoothing::fsrNative);
    CHECK(dtvr::nextSmoothing(Smoothing::fsrNative, every) == Smoothing::fsrQuality);
    CHECK(dtvr::nextSmoothing(Smoothing::fsrQuality, every) == Smoothing::fsrBalanced);
    CHECK(dtvr::nextSmoothing(Smoothing::fsrBalanced, every) == Smoothing::fsrPerformance);
    CHECK(dtvr::nextSmoothing(Smoothing::fsrPerformance, every) == Smoothing::off);
    // Without DLSS, from TAA straight to FSR; without FSR, from the last DLSS to off.
    CHECK(dtvr::nextSmoothing(Smoothing::taa, {.taa = true, .fsr = true}) == Smoothing::fsrNative);
    CHECK(dtvr::nextSmoothing(Smoothing::dlssPerformance, {.taa = true, .dlss = true}) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::fsrQuality, {.taa = true}) == Smoothing::off);  // FSR stopped working
    CHECK(!dtvr::isFsr(Smoothing::dlaa) && !dtvr::enlarges(Smoothing::dlaa) && dtvr::enlarges(Smoothing::dlssUltra));
}

TEST(mod_keys_and_new_options_survive_their_file) {
    dtvr::Settings changed;
    changed.keys.set(dtvr::KeyAction::recenter, dtvr::KeyCombo{.key = dtvr::key::kHome, .modifiers = 4});  // Alt
    changed.keys.set(dtvr::KeyAction::eyesUp, dtvr::KeyCombo{.key = dtvr::key::kLetterA});
    changed.keys.set(dtvr::KeyAction::horizon, dtvr::PadCombo{.held = dtvr::pad::kLB, .button = dtvr::pad::kButtonA});
    CHECK(!changed.modes[dtvr::PlayMode::vr].blockChainEntry);
    CHECK(!changed.modes[dtvr::PlayMode::desktop].blockChainEntry);
    changed.modes[dtvr::PlayMode::vr].blockChainEntry = true;
    changed.lookUpOnFoot = true;
    changed.launcherStaysOpen = true;
    changed.rightEyeDominant = false;
    changed.language = "pt-BR";
    changed.vrSoftware = "C:\\Program Files (x86)\\a = b\\été.json";
    changed.lensMask = false;
    changed.anisotropic = false;
    changed.monitorView = dtvr::MonitorView::both;
    constexpr int kMirrors = 150;
    changed.modes[dtvr::PlayMode::vr].mirrorView = kMirrors;
    changed.improvedMirrors = false;
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.keys == changed.keys);
    CHECK(read.keys.of(dtvr::KeyAction::horizon).key == dtvr::key::kF6);  // unchanged
    CHECK(!read.keys.padOf(dtvr::KeyAction::eyesUp).isSet());             // none by default
    CHECK(read.modes[dtvr::PlayMode::vr].blockChainEntry);
    CHECK(!read.modes[dtvr::PlayMode::desktop].blockChainEntry);
    CHECK(read.lookUpOnFoot && read.launcherStaysOpen && !read.rightEyeDominant && read.language == "pt-BR");
    CHECK(read.vrSoftware == changed.vrSoftware);
    CHECK(dtvr::parseSettings("").vrSoftware.empty() && dtvr::parseSettings("vr_software = auto").vrSoftware.empty());
    CHECK(dtvr::parseSettings("vr_software = a\tb.json").vrSoftware.empty());  // no path has a tab in it
    CHECK(!read.lensMask);
    CHECK(!read.anisotropic && inVr(read).mirrorView == kMirrors && !read.improvedMirrors);
    CHECK(read.monitorView == dtvr::MonitorView::both);
    CHECK(dtvr::parseSettings("").monitorView == dtvr::MonitorView::eye);
    CHECK(dtvr::parseSettings("monitor_view = full").monitorView == dtvr::MonitorView::full);
    CHECK(dtvr::parseSettings("monitor_view = streamer").monitorView == dtvr::MonitorView::streamer);
    CHECK(dtvr::parseSettings("monitor_view = none").monitorView == dtvr::MonitorView::none);
    CHECK(dtvr::parseSettings("monitor_view = sideways").monitorView == dtvr::MonitorView::eye);
    CHECK(!inVr(dtvr::parseSettings("")).sharperShadows);  // memory and time of the graphics card
    CHECK(inVr(dtvr::parseSettings("sharper_shadows_vr = on")).sharperShadows);
    CHECK(!dtvr::parseSettings("sharper_shadows_vr = on").modes[dtvr::PlayMode::desktop].sharperShadows);
    CHECK(!dtvr::parseSettings("").improvedMirrors);  // heavy, so the player's to turn on
}

TEST(the_streamer_views_smoothing_is_its_own) {
    dtvr::Settings changed;
    changed.streamerSmoothing = dtvr::Smoothing::smaa;
    changed.modes[dtvr::PlayMode::vr].smoothing = dtvr::Smoothing::dlaa;
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.streamerSmoothing == dtvr::Smoothing::smaa && inVr(read).smoothing == dtvr::Smoothing::dlaa);
    CHECK(dtvr::parseSettings("streamer_smoothing = off").streamerSmoothing == dtvr::Smoothing::off);
    // A vendor's is for the eyes only: the default stays.
    CHECK(dtvr::parseSettings("streamer_smoothing = dlaa").streamerSmoothing == dtvr::Smoothing::taa);
}

TEST(outline_widths_survive_their_file_and_older_ones) {
    constexpr int kOutline = 60;
    constexpr int kSticks = 30;
    dtvr::Settings changed;
    changed.modes[dtvr::PlayMode::vr].outlineInk = kOutline;
    changed.modes[dtvr::PlayMode::vr].outlineWhite = 0;
    changed.modes[dtvr::PlayMode::vr].outlineColour = dtvr::kMostOutline;
    changed.modes[dtvr::PlayMode::vr].outlineSticks = kSticks;
    changed.modes[dtvr::PlayMode::vr].outlineMachines = 0;
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(inVr(read).outlineInk == kOutline && inVr(read).outlineWhite == 0 &&
          inVr(read).outlineColour == dtvr::kMostOutline);
    CHECK(inVr(read).outlineSticks == kSticks && inVr(read).outlineMachines == 0 &&
          inVr(read).outlineNature == dtvr::kDefaultOutline);
    constexpr int kHalf = 50;  // percent
    // Every type as the game draws it, at the width that keeps thin sticks whole, and the ink around grade sticks.
    const dtvr::Settings byDefault = dtvr::parseSettings("");
    CHECK(inVr(byDefault).outlineInk == dtvr::kDefaultOutline && inVr(byDefault).outlineWhite == dtvr::kDefaultOutline);
    CHECK(inVr(byDefault).outlineColour == dtvr::kDefaultOutline &&
          inVr(byDefault).outlineSticks == dtvr::kLeastOutline);
    CHECK(inVr(byDefault).outlineMachines == dtvr::kDefaultOutline &&
          inVr(byDefault).outlineNature == dtvr::kDefaultOutline);
    // The boxes of 1.0.0's development builds: "off" is no black ink of that type; "on" keeps the default.
    const dtvr::Settings boxes =
        dtvr::parseSettings("outline_sticks = off\noutline_vehicles = on\noutline_nature = off\n");
    CHECK(inVr(boxes).outlineSticks == 0 && inVr(boxes).outlineMachines == dtvr::kDefaultOutline &&
          inVr(boxes).outlineNature == 0);
    CHECK(inVr(dtvr::parseSettings("outline_width = 0")).outlineInk == 0);  // none
    CHECK(inVr(dtvr::parseSettings("outline_white_width = -5")).outlineWhite == 0);
    CHECK(inVr(dtvr::parseSettings("outline_colour_width = 250")).outlineColour == dtvr::kMostOutline);
    // v0.4.0's "outline_ink = off" had no black ink at all: every type's width is 0; its "edge" and "around" are gone.
    const dtvr::Settings noInk = dtvr::parseSettings("outline_width = 80\noutline_ink = off\n");
    CHECK(inVr(noInk).outlineInk == 0 && inVr(noInk).outlineSticks == 0 && inVr(noInk).outlineMachines == 0 &&
          inVr(noInk).outlineNature == 0);
    CHECK(inVr(dtvr::parseSettings("outline_ink = edge")).outlineInk == dtvr::kDefaultOutline);
    // A file before the widths by type: its one ink width is every type's, and a box of 1.0.0's development builds
    // left off still leaves its type out.
    const dtvr::Settings older = dtvr::parseSettings("outline_width = 50\n");
    CHECK(inVr(older).outlineInk == kHalf && inVr(older).outlineSticks == kHalf &&
          inVr(older).outlineMachines == kHalf);
    CHECK(inVr(older).outlineNature == kHalf && inVr(older).outlineWhite == dtvr::kDefaultOutline);
    const dtvr::Settings olderBoxes = dtvr::parseSettings("outline_width = 50\noutline_vehicles = off\n");
    CHECK(inVr(olderBoxes).outlineMachines == 0 && inVr(olderBoxes).outlineSticks == kHalf &&
          inVr(olderBoxes).outlineNature == kHalf);
    // A file with the widths by type keeps them as they are.
    CHECK(inVr(dtvr::parseSettings("outline_width = 50\noutline_machines_width = 20\n")).outlineNature ==
          dtvr::kDefaultOutline);
    // The aim and the walk on foot follow the head always: an older file's lines for them are left out.
    CHECK(dtvr::formatSettings(dtvr::parseSettings("aim_from_eye = off\nwalk_where_you_look = off\n"))
              .find("aim_from_eye") == std::string::npos);
    CHECK(dtvr::parseSettings(dtvr::formatSettings({})).language.empty());  // "auto"
    CHECK(dtvr::parseSettings("language = ../../x").language.empty());      // not a language's code
    CHECK(dtvr::parseSettings("dominant_eye = both").rightEyeDominant);     // not a value: the default
    // An unknown name keeps the key it had; a file of an older version has none and keeps the defaults.
    CHECK(dtvr::parseSettings("key_horizon = Escape").keys.of(dtvr::KeyAction::horizon).key == dtvr::key::kF6);
    CHECK(dtvr::parseSettings("").keys.of(dtvr::KeyAction::firstPerson).key == dtvr::key::kF7);
    CHECK(dtvr::parseSettings("pad_horizon = B+B").keys.padOf(dtvr::KeyAction::horizon) == dtvr::PadCombo{});
}

TEST(resolution_is_a_share_of_the_pixels) {
    constexpr std::uint32_t kSide = 2468;
    CHECK(dtvr::sideAt(100, kSide) == kSide);
    CHECK(dtvr::sideAt(50, kSide) == 1746);  // half of the pixels, not half of the side
    CHECK(dtvr::sideAt(1, kSide) == dtvr::sideAt(dtvr::kLeastResolution, kSide));
    CHECK(dtvr::parseSettings("resolution = 1000").resolution == dtvr::kMostResolution);
    CHECK(dtvr::parseSettings("resolution = 80 %").resolution == 100);  // not a number
}

TEST(mirrors_are_a_share_of_the_games_widening) {
    constexpr float kOutside = 3.0f;  // the game's machine.mirror_wide
    constexpr float kCab = 2.0f;      // and machine.cab_mirror_wide
    constexpr float kHalfOfCab = 1.5f;
    constexpr float kMostOutside = 9.0f;  // four times the game's widening
    CHECK(inVr(dtvr::parseSettings("")).mirrorView == dtvr::kDefaultMirrorView);
    CHECK(dtvr::mirrorWidth(kOutside, dtvr::kGameMirrorView) == kOutside);  // the game's own
    CHECK(dtvr::mirrorWidth(kOutside, 0) == 1.0f);                          // flat
    CHECK(dtvr::mirrorWidth(kCab, 50) == kHalfOfCab);
    CHECK(dtvr::mirrorWidth(kOutside, dtvr::kMostMirrorView) == kMostOutside);
    CHECK(dtvr::mirrorWidth(kOutside, 1000) == kMostOutside);       // the most
    CHECK(dtvr::mirrorWidth(0.5f, dtvr::kMostMirrorView) == 1.0f);  // never narrower than flat
    CHECK(inVr(dtvr::parseSettings("mirror_view = -3")).mirrorView == 0);
}

TEST(mirror_turns_are_kept_for_each_machine_and_mode) {
    using dtvr::PlayMode;
    // The player's turn of the mirrors, for each kind of machine and apart in VR and on the desktop, beside the eyes'
    // offsets.
    constexpr dtvr::Vector3 kTurned{5.5, -2.0, 0.0};  // degrees out and up
    constexpr dtvr::Vector3 kOnDesktop{-3.0, 1.5, 0.0};
    dtvr::Settings settings;
    settings.mirrors[PlayMode::vr].set("large_loader_left", kTurned);
    settings.mirrors[PlayMode::desktop].set("large_loader_left", kOnDesktop);
    settings.mirrors[PlayMode::desktop].set("truck_right", kTurned);
    const std::string text = dtvr::formatSettings(settings);
    CHECK(text.find("mirrors_vr large_loader_left = 5.500 -2.000 0.000\n") != std::string::npos);
    CHECK(text.find("mirrors_desktop large_loader_left = -3.000 1.500 0.000\n") != std::string::npos);
    const dtvr::Settings read = dtvr::parseSettings(text);
    CHECK_NEAR(read.mirrors[PlayMode::vr].at("large_loader_left").x, kTurned.x, 1e-9);
    CHECK_NEAR(read.mirrors[PlayMode::vr].at("large_loader_left").y, kTurned.y, 1e-9);
    CHECK_NEAR(read.mirrors[PlayMode::desktop].at("large_loader_left").x, kOnDesktop.x, 1e-9);
    CHECK_NEAR(read.mirrors[PlayMode::desktop].at("truck_right").y, kTurned.y, 1e-9);
    CHECK(!read.mirrors[PlayMode::vr].has("truck_right"));  // turned on the desktop only
    CHECK(read.eyes[PlayMode::vr].at("large_loader_left").x == 0.0);
    CHECK(dtvr::formatSettings(read) == text);
    const dtvr::Settings far = dtvr::parseSettings("mirrors_vr large_loader_left = 90 0 0");
    CHECK(!far.mirrors[PlayMode::vr].has("large_loader_left"));  // too far
}

TEST(older_mirror_turns_start_both_modes) {
    using dtvr::PlayMode;
    // Before 1.0.0 one turn for both modes: each mode takes it where it has none of its own, before or after it.
    const dtvr::Settings read = dtvr::parseSettings("mirrors_vr truck_left = 1 2 0\nmirrors truck_left = 7 8 0\n"
                                                    "mirrors hauler_right = -4 3 0\n"
                                                    "mirrors_desktop hauler_right = 6 5 0\n");
    constexpr double kOwn = 1.0;    // VR's own truck_left
    constexpr double kOlder = 7.0;  // the older truck_left
    constexpr double kBoth = -4.0;  // the older hauler_right
    constexpr double kLater = 6.0;  // the desktop's own hauler_right
    CHECK(read.mirrors[PlayMode::vr].at("truck_left").x == kOwn);
    CHECK(read.mirrors[PlayMode::desktop].at("truck_left").x == kOlder);
    CHECK(read.mirrors[PlayMode::vr].at("hauler_right").x == kBoth);
    CHECK(read.mirrors[PlayMode::desktop].at("hauler_right").x == kLater);
    CHECK(dtvr::formatSettings(read).find("\nmirrors ") == std::string::npos);  // written per mode only
}

// The seat is still in VR and the game's own on the desktop (product owner, 2026-12-24), until the player chooses; an
// older file's one line is both modes' choice.
TEST(the_seat_moves_by_the_mode_the_game_starts_in) {
    using dtvr::PlayMode;
    const auto seats = [](const dtvr::Settings &settings) {
        return std::pair(settings.modes[PlayMode::vr].seatTravel, settings.modes[PlayMode::desktop].seatTravel);
    };
    CHECK(seats(dtvr::Settings{}) == std::pair(false, true));
    CHECK(seats(dtvr::parseSettings("")) == std::pair(false, true));
    CHECK(seats(dtvr::parseSettings("seat_travel = off\n")) == std::pair(false, false));
    CHECK(seats(dtvr::parseSettings("seat_travel = on\n")) == std::pair(true, true));
    CHECK(seats(dtvr::parseSettings("seat_travel_vr = on\nseat_travel = off\n")) == std::pair(true, false));
    dtvr::Settings chosen;
    chosen.modes[PlayMode::desktop].seatTravel = false;
    CHECK(seats(dtvr::parseSettings(dtvr::formatSettings(chosen))) == std::pair(false, false));
    // The hook is left out only where nothing can ask for a still seat.
    CHECK(dtvr::mayHoldSeat(dtvr::Settings{}, false) && !dtvr::mayHoldSeat(dtvr::Settings{}, true));
    CHECK(dtvr::mayHoldSeat(chosen, false) && dtvr::mayHoldSeat(chosen, true));
    chosen.modes[PlayMode::vr].seatTravel = true;
    CHECK(dtvr::mayHoldSeat(chosen, false));  // no headset may answer: then the desktop's
    chosen.modes[PlayMode::desktop].seatTravel = true;
    CHECK(!dtvr::mayHoldSeat(chosen, false));
}

TEST(damaged_settings_keep_their_defaults) {
    const dtvr::Settings read =
        dtvr::parseSettings("level_horizon = maybe\nno equals sign\n = on\nother = on\r\n\tseat_travel=on \r\n");
    CHECK(inVr(read).levelHorizon);
    CHECK(inVr(read).seatTravel);
    CHECK(!inVr(read).mouseLook);  // not in the file
}

TEST(frame_times_tell_where_the_time_goes) {
    constexpr double kPeriod = 10.0;  // milliseconds
    constexpr int kFrames = 1000;
    constexpr double kWaiting = 3.0;
    constexpr double kUsual = 5.95;
    constexpr double kSlow = 8.95;
    constexpr int kSlowEvery = 10;  // frames
    dtvr::FrameTimes times;
    std::string line;
    for (int i = 0; i <= kFrames; i++) {
        times.add(dtvr::FrameTimes::Part::headset, kWaiting);
        times.add(dtvr::FrameTimes::Part::drawing, 2.0);
        times.addGraphics({.parts = {}, .whole = i % kSlowEvery == 0 ? kSlow : kUsual, .queued = 0.0});
        if (const auto report = times.endFrame(i * kPeriod, kPeriod)) {
            line = report->whole;
        }
    }
    const auto says = [&line](std::string_view text) {
        return line.find(text) != std::string::npos;
    };
    CHECK(says("100 frames per second, the headset wants 100."));
    CHECK(says("Graphics card 6.3 ms, 9.0 in the slow ones."));
    CHECK(says("Processor 7.0 ms"));
    CHECK(says("2.0 drawing, 0.0 asking for the seat, 5.0 the game's own."));
    CHECK(says("Waiting for the headset 3.0 ms"));
}

TEST(frame_times_keep_each_frame_as_a_row) {
    constexpr double kPeriod = 10.0;  // milliseconds
    constexpr double kDay = 1'700'000'000'000.0;
    constexpr double kWaiting = 3.0;
    constexpr double kLimit = 1.0;  // the Frame Rate Limit's wait, also not the processor's work
    constexpr double kSeat = 1.5;
    dtvr::FrameTimes times;
    times.keepRows();
    for (int i = 0; i <= 2; i++) {
        times.add(dtvr::FrameTimes::Part::headset, kWaiting);
        times.add(dtvr::FrameTimes::Part::limit, kLimit);
        times.add(dtvr::FrameTimes::Part::seat, kSeat);
        static_cast<void>(times.endFrame(i * kPeriod, kPeriod, kDay + i * kPeriod));
    }
    const std::string rows = times.takeRows();
    // The day, the frame, the processor's share, 16 parts of the processor, the graphics card's whole time, its
    // wait and its idle time, and its 20 parts, the headset's rate, and no display time, headings, lead nor steps, and
    // no wait for the graphics card.
    const std::string zeros =
        ",0.000,0.000,0.000,0.000" + std::string(",0.000,0.000,0.000,0.000,0.000,0.000,0.000") +
        ",0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,100.0,nan,nan,nan,nan,nan" +
        ",nan,nan,nan,nan,nan,0.000\n";
    const std::string parts =
        ",3.000,0.000,1.000,0.000,1.500,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000,0.000";
    CHECK(rows == "1700000000010,10.000,6.000" + parts + zeros + "1700000000020,10.000,6.000" + parts + zeros);
    CHECK(times.takeRows().empty());
    const std::string header = dtvr::FrameTimes::rowsHeader();
    CHECK(header.starts_with(
        "day_ms,frame_ms,processor_ms,headset_ms,window_ms,limit_ms,drawing_ms,seat_ms,uniforms_ms"));
    CHECK(header.ends_with(",lead_ms,ticks,ticks_begun,step_first_ms,step_second_ms,step_between_ms,fence_ms\n"));
    CHECK(std::ranges::count(header, ',') == std::ranges::count(rows, ',') / 2);
}

// The game's steps in the frames' table: told for the frame they were set in only.
TEST(frame_times_rows_end_with_the_worlds_steps) {
    constexpr double kPeriod = 10.0;  // milliseconds
    dtvr::FrameTimes times;
    times.keepRows();
    static_cast<void>(times.endFrame(0.0, kPeriod));
    constexpr dtvr::FrameTimes::Steps kSteps{
        .ended = 1, .begun = 2, .firstMs = 1.5, .secondMs = 0.25, .betweenMs = 0.125};
    constexpr double kSecondWait = 0.25;  // milliseconds
    times.setSteps(kSteps);
    times.addFenceWait(0.5);
    times.addFenceWait(kSecondWait);
    static_cast<void>(times.endFrame(kPeriod, kPeriod));
    static_cast<void>(times.endFrame(2 * kPeriod, kPeriod));
    const std::string rows = times.takeRows();
    const std::size_t firstEnd = rows.find('\n');
    CHECK(firstEnd != std::string::npos &&
          std::string_view(rows).substr(0, firstEnd).ends_with(",nan,1,2,1.500,0.250,0.125,0.750"));
    CHECK(rows.ends_with(",nan,nan,nan,nan,nan,nan,0.000\n"));
}

// The log's lines on the parts: each part's average and what 95 of 100 frames stay under.
TEST(frame_times_tell_each_part) {
    constexpr int kFrames = 1000;
    constexpr double kPeriod = 10.0;  // milliseconds
    constexpr double kUniforms = 0.25;
    constexpr double kSmoothing = 0.1;
    constexpr double kSlowSmoothing = 1.0;
    constexpr int kSlowEvery = 10;  // frames
    constexpr double kDlss = 1.25;
    constexpr dtvr::GraphicsTimes kWhole{.parts = {}, .whole = 3.0, .queued = 0.5, .idle = 0.0};
    dtvr::FrameTimes times;
    dtvr::FrameTimes::Report lines;
    for (int i = 0; i <= kFrames; i++) {
        times.add(dtvr::FrameTimes::Part::uniforms, kUniforms);
        times.add(dtvr::FrameTimes::Part::smoothing, i % kSlowEvery == 0 ? kSlowSmoothing : kSmoothing);
        dtvr::GraphicsTimes graphics = kWhole;
        graphics.parts.at(static_cast<std::size_t>(dtvr::GraphicsPart::smoothedLeft)) = kDlss;
        times.addGraphics(graphics);
        if (const auto report = times.endFrame(i * kPeriod, kPeriod)) {
            lines = *report;
        }
    }
    CHECK(lines.processor.starts_with("timing, the mod on the processor, ms a frame (in the slow ones): the shader "
                                      "constants 0.25 (0."));
    CHECK(lines.processor.find("DLSS's commands 0.19 (1.") != std::string::npos);
    CHECK(lines.processor.find("waiting for the headset") == std::string::npos);
    CHECK(lines.graphics.find("the smoothing over frames of the left eye 1.25 (1.") != std::string::npos);
    CHECK(lines.graphics.find("; waiting on the queue 0.50 (0.5") != std::string::npos);
}

// The graphics card's time of each part of a frame, from the marks of time in the frame's commands.
TEST(graphics_times_are_between_the_marks) {
    using dtvr::GraphicsMark;
    using dtvr::GraphicsPart;

    struct Marked {
        GraphicsMark mark;
        std::uint64_t tick;
    };

    constexpr double kTicksPerMs = 1000.0;
    constexpr double kExact = 1e-9;
    constexpr std::array kMarked{
        Marked{GraphicsMark::frameBegin, 10'000},     Marked{GraphicsMark::beforeFirstEye, 10'500},
        Marked{GraphicsMark::firstEye, 12'500},       Marked{GraphicsMark::beforeLastEye, 12'500},
        Marked{GraphicsMark::lastEye, 14'000},        Marked{GraphicsMark::lastEyeSmoothed, 14'250},
        Marked{GraphicsMark::beforeInterface, 3'000},  // in commands the game dropped: an older frame's time
        Marked{GraphicsMark::rightSmoothed, 16'000},   // sent before the left eye's
        Marked{GraphicsMark::leftSmoothed, 17'250},
    };
    constexpr Marked kEnd{GraphicsMark::frameEnd, 17'500};
    // What each part then took, milliseconds; the others nothing.
    constexpr double kWhole = 7.5;
    constexpr double kBefore = 0.5;
    constexpr double kLastEye = 1.5;
    constexpr double kSmaa = 0.25;
    constexpr double kRightDlss = 1.75;
    constexpr double kLeftDlss = 1.25;
    constexpr double kHeadsetEnd = 0.25;
    std::array<std::uint64_t, dtvr::kGraphicsMarks> ticks{};
    std::uint64_t set = 0;
    const auto mark = [&](const Marked &marked) {
        ticks.at(static_cast<std::size_t>(marked.mark)) = marked.tick;
        set |= std::uint64_t{1} << static_cast<unsigned>(marked.mark);
    };
    CHECK(!dtvr::graphicsTimes(ticks, set, kTicksPerMs));  // no marks
    std::ranges::for_each(kMarked, mark);
    CHECK(!dtvr::graphicsTimes(ticks, set, kTicksPerMs));  // the frame's last mark is missing
    mark(kEnd);
    const dtvr::GraphicsTimes times = dtvr::graphicsTimes(ticks, set, kTicksPerMs).value_or(dtvr::GraphicsTimes{});
    const auto part = [&](GraphicsPart which) {
        return times.parts.at(static_cast<std::size_t>(which));
    };
    CHECK_NEAR(times.whole, kWhole, kExact);
    CHECK_NEAR(part(GraphicsPart::gameBefore), kBefore, kExact);
    CHECK_NEAR(part(GraphicsPart::firstEye), 2.0, kExact);
    CHECK_NEAR(part(GraphicsPart::lastEye), kLastEye, kExact);
    CHECK_NEAR(part(GraphicsPart::smaa), kSmaa, kExact);
    CHECK_NEAR(part(GraphicsPart::smoothedRight), kRightDlss, kExact);
    CHECK_NEAR(part(GraphicsPart::smoothedLeft), kLeftDlss, kExact);
    CHECK_NEAR(part(GraphicsPart::headsetEnd), kHeadsetEnd, kExact);
    CHECK_NEAR(part(GraphicsPart::gameRest), 0.0, kExact);
    double sum = 0.0;
    for (const double time : times.parts) {
        sum += time;
    }
    CHECK_NEAR(sum, times.whole, kExact);
    CHECK(dtvr::ofLastEye(GraphicsMark::firstEyeDepth) == GraphicsMark::lastEyeDepth);
    CHECK_NEAR(times.idle, 0.0, kExact);
}

// The game's loose dirt, as in the product owner's session of 2026-12-27: a small compute job at the frame's start and
// the eyes' drawing milliseconds later. The job counts, the wait after it does not, and the frame is not late.
TEST(graphics_times_leave_out_the_idle_gaps) {
    using dtvr::GraphicsMark;
    using dtvr::GraphicsPart;
    constexpr double kTicksPerMs = 1000.0;
    constexpr double kExact = 1e-9;
    constexpr double kBudget = 1000.0 / 90.0;
    // On the graphics card's clock.
    constexpr std::uint64_t kBegin = 10'000;
    constexpr std::uint64_t kFirstDone = 10'300;   // a job of 0.3 ms
    constexpr std::uint64_t kSecondSent = 12'000;  // another, of 0.2 ms
    constexpr std::uint64_t kSecondDone = 12'200;
    constexpr std::uint64_t kDrawingSent = 15'100;
    constexpr std::uint64_t kEyes = 15'110;
    constexpr std::uint64_t kEyesDone = 21'000;
    constexpr std::uint64_t kEnd = 21'880;
    constexpr std::uint64_t kOlder = 5'000;
    const auto msOf = [](std::uint64_t ticks) {
        return static_cast<double>(ticks) / kTicksPerMs;
    };
    std::array<std::uint64_t, dtvr::kGraphicsMarks> ticks{};
    std::uint64_t set = 0;
    const auto mark = [&](GraphicsMark which, std::uint64_t tick) {
        ticks.at(static_cast<std::size_t>(which)) = tick;
        set |= std::uint64_t{1} << static_cast<unsigned>(which);
    };
    // The idle time is so much, and the game's own before the eyes and the whole are the rest.
    const auto idleIs = [&](double idle) {
        const dtvr::GraphicsTimes times = dtvr::graphicsTimes(ticks, set, kTicksPerMs).value_or(dtvr::GraphicsTimes{});
        CHECK_NEAR(times.idle, idle, kExact);
        CHECK_NEAR(times.parts.at(static_cast<std::size_t>(GraphicsPart::gameBefore)), msOf(kEyes - kBegin) - idle,
                   kExact);
        CHECK_NEAR(times.whole, msOf(kEnd - kBegin) - idle, kExact);
        return dtvr::isLate(0.0, dtvr::workOf(times), kBudget);
    };
    mark(GraphicsMark::frameBegin, kBegin);
    mark(GraphicsMark::beforeFirstEye, kEyes);
    mark(GraphicsMark::firstEye, kEyesDone);
    mark(GraphicsMark::frameEnd, kEnd);
    CHECK(idleIs(0.0));  // nothing told of the gap: 11.88 ms from the first commands to the last
    mark(dtvr::idleBeginOf(0), kFirstDone);
    mark(dtvr::idleEndOf(0), kDrawingSent);
    CHECK(!idleIs(msOf(kDrawingSent - kFirstDone)));  // 7.08 ms
    mark(dtvr::idleEndOf(0), kSecondSent);
    mark(dtvr::idleBeginOf(1), kSecondDone);
    mark(dtvr::idleEndOf(1), kDrawingSent);
    CHECK(!idleIs(msOf(kSecondSent - kFirstDone + kDrawingSent - kSecondDone)));
    // The second job was on the queue before the first was done: no gap between them.
    mark(dtvr::idleEndOf(0), kFirstDone);
    CHECK(!idleIs(msOf(kDrawingSent - kSecondDone)));
    // A begin that never ran, with an older frame's time: nothing says that the card had nothing to do.
    mark(dtvr::idleBeginOf(1), kOlder);
    CHECK(idleIs(0.0));
    CHECK(dtvr::idleEndOf(dtvr::kIdleGaps - 1) < GraphicsMark::beforeSeat);
}

// The idle time is in the frames' table and in none of the frame's times.
TEST(frame_times_tell_the_idle_time_apart) {
    constexpr double kPeriod = 10.0;  // milliseconds
    constexpr dtvr::GraphicsTimes kCard{.parts = {}, .whole = 7.0, .queued = 0.5, .idle = 4.5};
    dtvr::FrameTimes times;
    times.keepRows();
    static_cast<void>(times.endFrame(0.0, kPeriod));
    times.addGraphics(kCard);
    times.addGraphics(kCard);  // two frames' times came together: their average
    static_cast<void>(times.endFrame(kPeriod, kPeriod));
    CHECK(times.takeRows().find(",7.000,0.500,4.500,") != std::string::npos);
    CHECK(dtvr::FrameTimes::rowsHeader().find(",graphics_ms,queue_ms,gpu_idle_ms,gpu_game_before_ms,") !=
          std::string::npos);
    CHECK_NEAR(times.last().value_or(dtvr::FrameTimes::Last{}).graphics.value_or(0.0), kCard.whole, 1e-9);
}

TEST(view_is_moved_in_each_cab_apart) {
    constexpr std::string_view kLoader = "large_loader";
    constexpr std::string_view kExcavator = "excavator";
    constexpr dtvr::Vector3 kMoved{0.05, 0.0, -0.1};
    dtvr::Settings settings;
    dtvr::MachineValues &inVr = settings.eyes[dtvr::PlayMode::vr];
    inVr.set(kLoader, kMoved);
    inVr.set("walker", kMoved);
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(settings));
    const dtvr::MachineValues &readInVr = read.eyes[dtvr::PlayMode::vr];
    CHECK(readInVr.at(kLoader).x == kMoved.x && readInVr.at(kLoader).z == kMoved.z);
    CHECK(readInVr.at("walker").z == kMoved.z);
    CHECK(readInVr.at(kExcavator).x == 0.0);
    CHECK(read.eyes[dtvr::PlayMode::desktop].text().empty());  // moved in VR only
    inVr.set(kLoader, {});
    inVr.set("walker", {});
    CHECK(inVr.text().empty());  // back at the driver's eyes
    // An older version's lines, a key that is no key, and an offset that is no place in a cab.
    const std::string kOthers =
        "eyes 0.000 1.097 0.039 = 0 0.1 0\neyes 4932 4932 600 = 0 0.1 0\neyes A = 1 2 3\neyes walker = 0 99 0\n";
    CHECK(dtvr::parseSettings(kOthers).eyes[dtvr::PlayMode::vr].text().empty());
}

// Before 1.2.3 a view had one place for both modes. Each mode takes it where it has none of its own; not the dirt
// bike's, whose eyes were elsewhere then.
TEST(older_places_of_the_view_start_both_modes) {
    using dtvr::PlayMode;
    constexpr double kOwn = 0.2;     // metres
    constexpr double kOlder = -0.1;  // metres
    const dtvr::Settings read = dtvr::parseSettings("eyes_vr truck = 0 0.2 0\neyes truck = 0 -0.1 0\n"
                                                    "eyes dirtbike = 0 0.24 -0.09\neyes_desktop dirtbike = 0 0.2 0\n");
    CHECK_NEAR(read.eyes[PlayMode::vr].at("truck").y, kOwn, 1e-9);
    CHECK_NEAR(read.eyes[PlayMode::desktop].at("truck").y, kOlder, 1e-9);
    CHECK(!read.eyes[PlayMode::vr].has("dirtbike"));
    CHECK_NEAR(read.eyes[PlayMode::desktop].at("dirtbike").y, kOwn, 1e-9);
}

// A slider left at 500 can be put back to 500 (product owner, 2026-12-27).
TEST(a_slider_stops_at_round_values) {
    constexpr std::pair<int, int> kTime{0, 1500};
    constexpr std::pair<int, int> kShare{40, 150};
    constexpr int kStep = 25;
    constexpr int kFive = 5;
    CHECK(dtvr::nearestStop(503, kStep, kTime) == 500 && dtvr::nearestStop(489, kStep, kTime) == 500);
    CHECK(dtvr::nearestStop(4, kStep, kTime) == 0 && dtvr::nearestStop(1498, kStep, kTime) == 1500);
    CHECK(dtvr::nearestStop(101, kFive, kShare) == 100 && dtvr::nearestStop(41, kFive, kShare) == 40);
    // By the arrow keys: always on to the next stop, also from a typed value, and not past the ends.
    CHECK(dtvr::nextStop(500, true, kStep, kTime) == 525 && dtvr::nextStop(500, false, kStep, kTime) == 475);
    CHECK(dtvr::nextStop(503, true, kStep, kTime) == 525 && dtvr::nextStop(503, false, kStep, kTime) == 500);
    CHECK(dtvr::nextStop(1500, true, kStep, kTime) == 1500 && dtvr::nextStop(0, false, kStep, kTime) == 0);
    // Every default can be dragged to.
    for (const dtvr::ModeSettings &mode : {dtvr::ModeSettings{}, dtvr::kDesktopDefaults}) {
        for (std::size_t i = 0; i < dtvr::kDampings.size(); i++) {
            const dtvr::DampingSetting &damping = dtvr::kDampings.at(i);
            const int value = mode.*damping.field;
            CHECK(dtvr::nearestStop(value, i % 2 == 0 ? 10 : kStep, {0, damping.most}) == value);
        }
        CHECK(dtvr::nearestStop(mode.mirrorView, kFive, {dtvr::kLeastMirrorView, dtvr::kMostMirrorView}) ==
              mode.mirrorView);
    }
}
