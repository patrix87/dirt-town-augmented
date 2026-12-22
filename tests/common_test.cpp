// common_test.cpp - the pure helpers of src/common: log lines and SDL version numbers.
#include "test.h"
#include <array>
#include <string>
#include <string_view>
#include "common/eye_offsets.h"
#include "common/frame_times.h"
#include "common/settings.h"
#include "common/log_line.h"
#include "common/mod_input.h"
#include "common/sdl_version.h"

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
    const dtvr::Settings changed{.levelHorizon = true,
                                 .seatTravel = true,
                                 .mouseLook = false,
                                 .hideDriver = false,
                                 .firstPerson = false,
                                 .viewKey = 'V',
                                 .resolution = 70,
                                 .debug = !dtvr::kDebugBuild};
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.levelHorizon && read.seatTravel && !read.mouseLook);
    CHECK(!read.hideDriver && !read.firstPerson && read.viewKey == 'V' && read.resolution == 70);
    CHECK(read.debug == !dtvr::kDebugBuild);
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
    CHECK(dtvr::padButtonsUsed(keys) == (kViewBit | kUpBit) && dtvr::padButtonsUsed({}) == 0);
    CHECK(dtvr::hiddenFromGame(keys, kDPadUp, kViewBit | kUpBit) && !dtvr::hiddenFromGame(keys, kDPadUp, kUpBit));
    CHECK(!dtvr::hiddenFromGame(keys, kView, kViewBit | kUpBit));  // the held one: the game sees it
}

TEST(smoothing_is_off_until_the_player_chooses_smaa) {
    CHECK(dtvr::Settings().smoothing == dtvr::Smoothing::off);
    CHECK(dtvr::parseSettings(dtvr::formatSettings({})).smoothing == dtvr::Smoothing::off);
    dtvr::Settings chosen;
    chosen.smoothing = dtvr::Smoothing::smaa;
    CHECK(dtvr::formatSettings(chosen).find("smoothing = smaa\n") != std::string::npos);
    CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).smoothing == dtvr::Smoothing::smaa);
    CHECK(dtvr::parseSettings("smoothing = smaa\nsmoothing = off").smoothing == dtvr::Smoothing::off);
    // Not a way of smoothing the mod has: what was chosen stays.
    CHECK(dtvr::parseSettings("smoothing = smaa\nsmoothing = on").smoothing == dtvr::Smoothing::smaa);
    CHECK(dtvr::parseSettings("smoothing = taa").smoothing == dtvr::Smoothing::off);
}

TEST(the_view_of_smaas_edges_is_a_setting_and_comes_after_smaa_with_the_debug_setting) {
    using dtvr::Smoothing;
    dtvr::Settings chosen;
    chosen.smoothing = Smoothing::edges;
    CHECK(dtvr::formatSettings(chosen).find("smoothing = edges\n") != std::string::npos);
    CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).smoothing == Smoothing::edges);
    // The key: on and off, and with the debug setting the edges between them.
    CHECK(dtvr::nextSmoothing(Smoothing::off, false, false) == Smoothing::smaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, false, false) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::edges, false, false) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::off, true, false) == Smoothing::smaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, true, false) == Smoothing::edges);
    CHECK(dtvr::nextSmoothing(Smoothing::edges, true, false) == Smoothing::off);
}

// DLAA only runs on an NVIDIA RTX graphics card: the key gets to it where it works, after SMAA and its edges.
TEST(dlaa_is_a_choice_and_the_key_reaches_it_where_it_works) {
    using dtvr::Smoothing;
    dtvr::Settings chosen;
    chosen.smoothing = Smoothing::dlaa;
    CHECK(dtvr::formatSettings(chosen).find("smoothing = dlaa\n") != std::string::npos);
    CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).smoothing == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, false, true) == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, true, true) == Smoothing::edges);
    CHECK(dtvr::nextSmoothing(Smoothing::edges, true, true) == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, false, true) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, true, false) == Smoothing::off);
}

// DLSS is a choice the game starts with: the key gets to the one it started with, after DLAA, and to no other.
TEST(dlss_is_a_choice_and_the_key_reaches_the_one_the_game_started_with) {
    using dtvr::Smoothing;
    for (const Smoothing dlss : {Smoothing::dlssQuality, Smoothing::dlssBalanced, Smoothing::dlssPerformance}) {
        dtvr::Settings chosen;
        chosen.smoothing = dlss;
        CHECK(dtvr::parseSettings(dtvr::formatSettings(chosen)).smoothing == dlss);
        CHECK(dtvr::isDlss(dlss));
        CHECK(dtvr::nextSmoothing(Smoothing::dlaa, false, true, dlss) == dlss);
        CHECK(dtvr::nextSmoothing(dlss, false, true, dlss) == Smoothing::off);
        CHECK(dtvr::nextSmoothing(dlss, true, true) == Smoothing::off);
    }
    CHECK(dtvr::parseSettings("smoothing = dlss_quality").smoothing == Smoothing::dlssQuality);
    CHECK(dtvr::parseSettings("smoothing = dlss_balanced").smoothing == Smoothing::dlssBalanced);
    CHECK(dtvr::parseSettings("smoothing = dlss_performance").smoothing == Smoothing::dlssPerformance);
    CHECK(!dtvr::isDlss(Smoothing::dlaa) && !dtvr::isDlss(Smoothing::smaa) && !dtvr::isDlss(Smoothing::off));
    // The whole round with the debug setting, and without DLSS on the graphics card.
    CHECK(dtvr::nextSmoothing(Smoothing::off, true, true, Smoothing::dlssBalanced) == Smoothing::smaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, true, true, Smoothing::dlssBalanced) == Smoothing::edges);
    CHECK(dtvr::nextSmoothing(Smoothing::edges, true, true, Smoothing::dlssBalanced) == Smoothing::dlaa);
    CHECK(dtvr::nextSmoothing(Smoothing::smaa, false, false, Smoothing::dlssBalanced) == Smoothing::off);
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, false, false, Smoothing::dlssBalanced) == Smoothing::off);
    // The game started with another choice: the key does not get to DLSS.
    CHECK(dtvr::nextSmoothing(Smoothing::dlaa, false, true, Smoothing::smaa) == Smoothing::off);
}

TEST(mod_keys_and_new_options_survive_their_file) {
    dtvr::Settings changed;
    changed.keys.set(dtvr::KeyAction::recenter, dtvr::KeyCombo{.key = dtvr::key::kHome, .modifiers = 4});  // Alt
    changed.keys.set(dtvr::KeyAction::eyesUp, dtvr::KeyCombo{.key = dtvr::key::kLetterA});
    changed.keys.set(dtvr::KeyAction::horizon, dtvr::PadCombo{.held = dtvr::pad::kLB, .button = dtvr::pad::kButtonA});
    changed.lookUpOnFoot = true;
    changed.launcherStaysOpen = true;
    changed.rightEyeDominant = false;
    changed.language = "pt-BR";
    changed.lensMask = false;
    constexpr int kOutline = 60;
    changed.outlinePercent = kOutline;
    changed.anisotropic = false;
    changed.aimFromEye = true;
    changed.walkWhereYouLook = true;
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.keys == changed.keys);
    CHECK(read.keys.of(dtvr::KeyAction::horizon).key == dtvr::key::kF6);  // unchanged
    CHECK(!read.keys.padOf(dtvr::KeyAction::eyesUp).isSet());             // none by default
    CHECK(read.lookUpOnFoot && read.launcherStaysOpen && !read.rightEyeDominant && read.language == "pt-BR");
    CHECK(!read.lensMask && read.aimFromEye);
    CHECK(read.outlinePercent == kOutline && !read.anisotropic);
    CHECK(dtvr::parseSettings("outline_width = -5").outlinePercent == dtvr::kLeastOutline);
    CHECK(dtvr::parseSettings("outline_width = 0").outlinePercent == 0);        // none
    CHECK(!dtvr::parseSettings("").aimFromEye);                                 // off until the player asks for it
    CHECK(read.walkWhereYouLook && !dtvr::parseSettings("").walkWhereYouLook);  // the same
    CHECK(dtvr::parseSettings(dtvr::formatSettings({})).language.empty());      // "auto"
    CHECK(dtvr::parseSettings("language = ../../x").language.empty());          // not a language's code
    CHECK(dtvr::parseSettings("dominant_eye = both").rightEyeDominant);         // not a value: the default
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

TEST(damaged_settings_keep_their_defaults) {
    const dtvr::Settings read =
        dtvr::parseSettings("level_horizon = maybe\nno equals sign\n = on\nother = on\r\n\tseat_travel=on \r\n");
    CHECK(!read.levelHorizon);
    CHECK(read.seatTravel);
    CHECK(read.mouseLook);  // not in the file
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
        times.addGraphics(i % kSlowEvery == 0 ? kSlow : kUsual);
        if (const auto report = times.endFrame(i * kPeriod, kPeriod)) {
            line = *report;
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
    constexpr double kSeat = 1.5;
    dtvr::FrameTimes times;
    times.keepRows();
    for (int i = 0; i <= 2; i++) {
        times.add(dtvr::FrameTimes::Part::headset, kWaiting);
        times.add(dtvr::FrameTimes::Part::seat, kSeat);
        static_cast<void>(times.endFrame(i * kPeriod, kPeriod, kDay + i * kPeriod));
    }
    const std::string rows = times.takeRows();
    CHECK(rows == "1700000000010,10.000,7.000,3.000,0.000,0.000,1.500,0.000\n"
                  "1700000000020,10.000,7.000,3.000,0.000,0.000,1.500,0.000\n");
    CHECK(times.takeRows().empty());
    CHECK(dtvr::FrameTimes::kRowsHeader.starts_with("day_ms,frame_ms,processor_ms"));
}

TEST(view_is_moved_in_each_cab_apart) {
    constexpr std::string_view kLoader = "large_loader";
    constexpr std::string_view kExcavator = "excavator";
    constexpr dtvr::Vector3 kMoved{0.05, 0.0, -0.1};
    dtvr::Settings settings;
    settings.eyes.set(kLoader, kMoved);
    settings.eyes.set("walker", kMoved);
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(settings));
    CHECK(read.eyes.at(kLoader).x == kMoved.x && read.eyes.at(kLoader).z == kMoved.z);
    CHECK(read.eyes.at("walker").z == kMoved.z);
    CHECK(read.eyes.at(kExcavator).x == 0.0);
    settings.eyes.set(kLoader, {});
    settings.eyes.set("walker", {});
    CHECK(settings.eyes.text().empty());  // back at the driver's eyes
    // An older version's lines, a key that is no key, and an offset that is no place in a cab.
    const std::string kOthers =
        "eyes 0.000 1.097 0.039 = 0 0.1 0\neyes 4932 4932 600 = 0 0.1 0\neyes A = 1 2 3\neyes walker = 0 99 0\n";
    CHECK(dtvr::parseSettings(kOthers).eyes.text().empty());
}
