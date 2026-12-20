// common_test.cpp - the pure helpers of src/common: log lines and SDL version numbers.
#include "test.h"
#include <string>
#include <string_view>
#include "common/eye_offsets.h"
#include "common/frame_times.h"
#include "common/settings.h"
#include "common/log_line.h"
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
    CHECK(dtvr::gameUses(dtvr::key::kF1) && !dtvr::gameUses(dtvr::key::kF5));
}

TEST(mod_keys_and_new_options_survive_their_file) {
    dtvr::Settings changed;
    changed.keys.set(dtvr::KeyAction::recenter, dtvr::key::kHome);
    changed.keys.set(dtvr::KeyAction::eyesUp, dtvr::key::kLetterA);
    changed.lookUpOnFoot = true;
    changed.launcherStaysOpen = true;
    changed.rightEyeDominant = false;
    changed.language = "pt-BR";
    const dtvr::Settings read = dtvr::parseSettings(dtvr::formatSettings(changed));
    CHECK(read.keys.of(dtvr::KeyAction::recenter) == dtvr::key::kHome);
    CHECK(read.keys.of(dtvr::KeyAction::eyesUp) == dtvr::key::kLetterA);
    CHECK(read.keys.of(dtvr::KeyAction::horizon) == dtvr::key::kF6);  // unchanged
    CHECK(read.lookUpOnFoot && read.launcherStaysOpen && !read.rightEyeDominant && read.language == "pt-BR");
    CHECK(dtvr::parseSettings(dtvr::formatSettings({})).language.empty());  // "auto"
    CHECK(dtvr::parseSettings("language = ../../x").language.empty());      // not a language's code
    CHECK(dtvr::parseSettings("dominant_eye = both").rightEyeDominant);     // not a value: the default
    // An unknown name keeps the key it had; a file of an older version has none and keeps the defaults.
    CHECK(dtvr::parseSettings("key_horizon = Escape").keys.of(dtvr::KeyAction::horizon) == dtvr::key::kF6);
    CHECK(dtvr::parseSettings("").keys.of(dtvr::KeyAction::firstPerson) == dtvr::key::kF7);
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
