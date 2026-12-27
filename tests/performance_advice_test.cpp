// performance_advice_test.cpp - the recommendations: counting a session's work, the file it is kept in, SteamVR's
// settings, the advice for sessions like the recorded ones, and its words.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "common/advice_words.h"
#include "common/performance_advice.h"
#include "common/play_record.h"
#include "common/steamvr_settings.h"
#include "common/work_history.h"
#include "launcher/language_files.h"

namespace {

using dtvr::Advice;
using dtvr::AdviceContext;
using dtvr::Limit;
using dtvr::PlayRecord;
using dtvr::PlaySetup;
using dtvr::Remedy;
using dtvr::Smoothing;
using dtvr::WorkHistory;
using dtvr::WorkSpread;

constexpr double kTolerance = 1e-9;
constexpr double kFrameMs = 10.0;
constexpr double kEnoughMs = 200'000.0;
constexpr int kFast = 144;
constexpr double kSecondMs = 1000.0;
constexpr double kSettlingMs = 2000.0;  // after a hitch or a restart

// So many in a hundred frames with these milliseconds of work.
struct Share {
    int percent = 0;
    double processorMs = 0.0;
    double graphicsMs = 0.0;
};

// Every frame alike, such as 90 Hz fits.
constexpr Share kFor90{.percent = 100, .processorMs = 4.0, .graphicsMs = 9.0};

PlaySetup usualSetup() {
    const PlaySetup usual{.eyeWidth = 2468,
                          .eyeHeight = 2740,
                          .steamVrScale = 150,
                          .resolution = 100,
                          .smoothing = Smoothing::smaa,
                          .eyeDrawing = dtvr::EyeDrawing::twoRuns,
                          .lensMask = true,
                          .improvedMirrors = true,
                          .mirrorPercent = 50};
    return usual;
}

// An Index at 144 Hz, played long enough.
PlayRecord sessionOf(const std::vector<Share> &shares) {
    PlayRecord record{.setup = usualSetup(), .headsetHz = kFast, .steamVr = true, .valveIndex = true, .work = {}};
    record.work.playedMs = kEnoughMs;
    for (const Share &share : shares) {
        for (int i = 0; i < share.percent; i++) {
            record.work.processor.add(share.processorMs);
            record.work.graphics.add(share.graphicsMs);
            record.work.longer.add(std::max(share.processorMs, share.graphicsMs));
        }
    }
    return record;
}

Advice adviceFor(const PlayRecord &record, int headsetHz = 0) {
    return dtvr::adviceOf(&record, {.setup = record.setup, .headsetHz = headsetHz, .dlss = true, .fsr = true});
}

// The first or the second suggestion; without it, one that no test expects.
dtvr::Suggestion suggested(const Advice &advice, std::size_t which) {
    constexpr int kNone = -1;
    CHECK(advice.suggestions.at(which).has_value());
    return advice.suggestions.at(which).value_or(dtvr::Suggestion{.from = kNone});
}

Remedy remedyOf(const Advice &advice, std::size_t which) {
    return suggested(advice, which).remedy;
}

std::vector<std::string> wordsOf(const Advice &advice) {
    return dtvr::adviceLines(advice, dtvr::launcher::englishTexts());
}

WorkHistory::Frame frameOf(double intervalMs, bool counts = true) {
    constexpr double kProcessorMs = 4.0;
    constexpr double kGraphicsMs = 6.0;
    return {.intervalMs = intervalMs, .processorMs = kProcessorMs, .graphicsMs = kGraphicsMs, .counts = counts};
}

// Frames for so long.
void play(WorkHistory &history, double timeMs, bool counts = true) {
    const auto frames = static_cast<int>(timeMs / kFrameMs);
    for (int i = 0; i < frames; i++) {
        history.add(frameOf(kFrameMs, counts));
    }
}

}  // namespace

TEST(a_spread_tells_the_share_of_times_within_a_limit) {
    constexpr std::array<double, 4> kTimes{1.0, 1.1, 5.0, 1000.0};  // milliseconds; the longest in the last step
    WorkSpread times;
    CHECK(times.shareWithin(kFrameMs) == 0.0);
    for (const double time : kTimes) {
        times.add(time);
    }
    CHECK(times.total() == 4);
    CHECK_NEAR(times.shareWithin(1.25), 0.5, kTolerance);
    CHECK_NEAR(times.shareWithin(1.125), 0.25, kTolerance);  // half of the step
    CHECK_NEAR(times.shareWithin(kFrameMs), 0.75, kTolerance);
    CHECK_NEAR(times.shareWithin(5000.0), 0.75, kTolerance);  // no limit has what is off the scale
    CHECK(times.shareWithin(0.0) == 0.0);
    times.add(-1.0);
    CHECK(times.counts().front() == 1);
    CHECK(WorkSpread(times.counts()) == times);
}

TEST(a_hitch_and_the_two_seconds_after_it_do_not_count) {
    WorkHistory history;
    play(history, kSecondMs);
    CHECK_NEAR(history.work().playedMs, 1000.0, kTolerance);
    constexpr double kHitchMs = 101.0;
    history.add(frameOf(kHitchMs));
    play(history, kSettlingMs);
    CHECK_NEAR(history.work().playedMs, 1000.0, kTolerance);
    history.add(frameOf(kFrameMs));
    CHECK_NEAR(history.work().playedMs, 1010.0, kTolerance);
    CHECK(history.work().longer.total() == 101);
}

TEST(only_frames_shown_in_play_count_and_a_restart_forgets_them) {
    constexpr double kGraphicsMs = 6.0;  // as frameOf has it
    WorkHistory history;
    play(history, kSecondMs, false);
    CHECK(history.work().playedMs == 0.0 && history.work().processor.total() == 0);
    WorkHistory::Frame untimed = frameOf(kFrameMs);
    untimed.graphicsMs.reset();
    history.add(untimed);
    CHECK(history.work().processor.total() == 1 && history.work().longer.total() == 0);
    history.add(frameOf(kFrameMs));
    CHECK(history.work().longer.shareWithin(kGraphicsMs - WorkSpread::kStepMs) ==
          0.0);  // the graphics card's 6 ms, not the processor's 4
    CHECK(history.work().longer.shareWithin(kGraphicsMs + WorkSpread::kStepMs) == 1.0);
    history.restart();
    CHECK(history.work() == dtvr::PlayWork{});
    play(history, kSettlingMs);
    CHECK(history.work().playedMs == 0.0);
    play(history, kSecondMs);
    CHECK_NEAR(history.work().playedMs, kSecondMs, kTolerance);
}

TEST(one_frame_in_ten_is_sampled_at_uneven_distances) {
    dtvr::FrameSampler sampler;
    constexpr int kFrames = 100'000;
    constexpr std::size_t kLeast = 5;  // frames from one to the next
    constexpr std::size_t kMost = 15;
    std::array<int, kMost + 2> distances{};
    int taken = 0;
    int since = 0;
    for (int i = 0; i < kFrames; i++) {
        since++;
        if (sampler.next()) {
            if (taken != 0) {
                distances.at(static_cast<std::size_t>(std::min(since, 16)))++;
            }
            taken++;
            since = 0;
        }
    }
    CHECK_NEAR(taken, kFrames / 10.0, 300.0);
    CHECK(distances[4] == 0 && distances[16] == 0);
    for (std::size_t i = kLeast; i <= kMost; i++) {
        CHECK(distances.at(i) > taken / 20);
    }
}

TEST(the_headsets_rate_is_told_from_steamvrs_slowed_down_one) {
    dtvr::HeadsetRate rate;
    CHECK(rate.hz() == 0);
    rate.isSetTo(kFast);
    for (const double seen : {144.0, 72.0, 48.0, 36.0}) {
        rate.sees(kSecondMs / seen);
        CHECK(rate.hz() == kFast);
    }
    rate.sees(0.0);
    CHECK(rate.hz() == kFast);
    for (const int chosen : {90, 120, 80, 144}) {
        rate.sees(kSecondMs / chosen);
        CHECK(rate.hz() == chosen);
    }
    constexpr double kHalf = 45.0;
    dtvr::HeadsetRate unknown;  // first seen slowed down: right once the game keeps up
    unknown.sees(kSecondMs / kHalf);
    unknown.sees(kSecondMs / (2.0 * kHalf));
    CHECK(unknown.hz() == 90);
}

TEST(a_session_comes_back_from_its_file_as_it_was) {
    const PlayRecord record = sessionOf({{.percent = 90, .processorMs = 4.0, .graphicsMs = 7.0},
                                         {.percent = 10, .processorMs = 60.0, .graphicsMs = 9.0}});
    const std::string text = dtvr::formatPlayRecord(record);
    CHECK(dtvr::parsePlayRecord(text) == record);
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "dtvr_performance_test.txt";
    CHECK(dtvr::savePlayRecord(file, record));
    CHECK(dtvr::savePlayRecord(file, record));  // over the one before
    CHECK(dtvr::loadPlayRecord(file) == record);
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    CHECK(!dtvr::loadPlayRecord(file));
    CHECK(!dtvr::savePlayRecord(file / "no such folder" / "file.txt", record));
}

TEST(a_damaged_or_older_file_is_no_session) {
    const std::string text =
        dtvr::formatPlayRecord(sessionOf({{.percent = 100, .processorMs = 1.0, .graphicsMs = 2.0}}));
    const auto with = [&text](std::string_view words, std::string_view others) {
        std::string changed = text;
        const std::size_t place = changed.find(words);
        CHECK(place != std::string::npos);
        changed.replace(place, words.size(), others);
        return dtvr::parsePlayRecord(changed).has_value();
    };
    CHECK(with("version = 1", "version = 1"));
    CHECK(with("\n", "\r\n"));
    CHECK(!with("version = 1", "version = 2"));
    CHECK(!with("eye_width = 2468", "eye_width = -1"));
    CHECK(!with("eye_width = 2468", "eye_width = 24x"));
    CHECK(!with("smoothing = smaa", "smoothing = other"));
    CHECK(!with("resolution = 100", "resolution = 100000"));
    CHECK(!with("resolution = 100", "resolution = 99999999999999"));
    CHECK(!with("played_ms", "played"));
    CHECK(!with(" 100\n", " 100 many\n"));
    CHECK(!with(" 100\n", " -100\n"));
    CHECK(!with("longer = 0", "longer = 5"));  // not as many as the graphics card's
    CHECK(!dtvr::parsePlayRecord(""));
    CHECK(!dtvr::parsePlayRecord(std::string(100, '\0')));
    constexpr std::size_t kStep = 7;
    for (std::size_t length = 0; length + 1 < text.size(); length += kStep) {  // cut short anywhere: read as none
        const auto read = dtvr::parsePlayRecord(text.substr(0, length));
        CHECK(!read || read->work.longer.total() == read->work.graphics.total());
    }
}

TEST(steamvrs_settings_are_read_from_its_file) {
    constexpr std::string_view kFile = R"({
       "LastKnown" : { "HMDManufacturer" : "Valve", "HMDModel" : "Index" },
       "list" : [ 1, { "a" : [] }, "x\"y" ],
       "steamvr" : {
          "preferredRefreshRate" : 144,
          "supersampleManualOverride" : true,
          "supersampleScale" : 1.4999999999999998
       }
    })";
    CHECK((dtvr::parseSteamVrSettings(kFile) ==
           dtvr::SteamVrSettings{.renderScale = 150, .refreshHz = kFast, .valveIndex = true}));
    // For the game alone, percent, on top of that.
    CHECK(dtvr::parseSteamVrSettings(R"({"steamvr":{"supersampleManualOverride":true,"supersampleScale":1.5},)"
                                     R"("steam.app.5275590":{"resolutionScale":80}})")
              .renderScale == 120);
    // Chosen by SteamVR: not known.
    CHECK(dtvr::parseSteamVrSettings(R"({"steamvr":{"supersampleScale":1.5}})").renderScale == 0);
    CHECK(dtvr::parseSteamVrSettings(R"({"steamvr":{"supersampleManualOverride":false,"supersampleScale":1.5}})")
              .renderScale == 0);
    const std::string deep(1000, '[');
    for (const std::string_view damaged :
         {std::string_view(), std::string_view("{"), kFile.substr(0, kFile.size() / 2), std::string_view(deep),
          std::string_view("{} {}"), std::string_view(R"({"steamvr":{"preferredRefreshRate":"\)"),
          std::string_view(R"({"steamvr":{"preferredRefreshRate":-5}})"),
          std::string_view(R"({"steamvr":{"preferredRefreshRate":"fast"}})")}) {
        CHECK(dtvr::parseSteamVrSettings(damaged) == dtvr::SteamVrSettings{});
    }
}

TEST(advice_needs_three_minutes_of_play_with_the_settings_of_now) {
    CHECK(dtvr::adviceOf(nullptr, {}).state == Advice::State::nothing);
    PlayRecord record = sessionOf({kFor90});
    CHECK(adviceFor(record).state == Advice::State::ready);
    constexpr double kTwoLeftMs = 65'000.0;
    constexpr double kLittleLeftMs = 179'999.0;
    record.work.playedMs = kTwoLeftMs;
    CHECK(adviceFor(record).state == Advice::State::measuring && adviceFor(record).minutesLeft == 2);
    record.work.playedMs = kLittleLeftMs;
    CHECK(adviceFor(record).minutesLeft == 1);
    record.work.playedMs = kEnoughMs;
    AdviceContext now{.setup = record.setup};
    now.setup.eyeWidth = 0;  // not known in the launcher
    now.setup.eyeHeight = 0;
    CHECK(dtvr::adviceOf(&record, now).state == Advice::State::ready);
    constexpr int kOtherScale = 100;
    now.setup.steamVrScale = kOtherScale;
    CHECK(dtvr::adviceOf(&record, now).state == Advice::State::changed);
    now.setup.steamVrScale = 0;
    CHECK(dtvr::adviceOf(&record, now).state == Advice::State::ready);
    now.setup.smoothing = Smoothing::dlssQuality;
    CHECK(dtvr::adviceOf(&record, now).state == Advice::State::changed);
}

TEST(the_fastest_rate_nearly_every_frame_makes_is_recommended) {
    // 99 % within 90 Hz's 11.1 ms, 11 % within 144 Hz's 6.9 ms.
    const PlayRecord record = sessionOf({{.percent = 11, .processorMs = 4.0, .graphicsMs = 6.0},
                                         {.percent = 88, .processorMs = 4.0, .graphicsMs = 9.0},
                                         {.percent = 1, .processorMs = 4.0, .graphicsMs = 13.0}});
    const Advice advice = adviceFor(record);
    CHECK(advice.pace == Advice::Pace::full && advice.rateHz == 90 && !advice.isSet);
    CHECK(advice.heldPercent == 99 && advice.tooHighHz == kFast && advice.tooHighPercent == 11);
    CHECK(advice.targetHz == kFast && advice.limit == Limit::graphics);
    CHECK(remedyOf(advice, 0) == Remedy::steamVrScale);
    CHECK(suggested(advice, 1).smoothing == Smoothing::dlssQuality);
    const std::vector<std::string> expected{
        "144 Hz is too high: 11% of frames on time.", "Bottleneck: GPU.",
        "To reach 144 Hz, try: lower SteamVR resolution to 100% (now 150%), set Anti-Aliasing & Upscaling to NVIDIA DLSS "
        "Quality.",
        "Or set the headset to 90 Hz in SteamVR: 99% of frames on time."};
    CHECK(wordsOf(advice) == expected);
    const Advice set = adviceFor(record, 90);
    CHECK(set.isSet && set.tooHighHz == 0 && set.targetHz == 120);
    CHECK(wordsOf(set).front() == "90 Hz runs well: 99% of frames on time." && wordsOf(set).size() == 3);
}

TEST(a_faster_rate_than_the_headsets_needs_more_room) {
    // 7.7 ms: within 120 Hz's 8.33 ms less 5 % (7.92), not less 10 % (7.5).
    const PlayRecord close = sessionOf({{.percent = 100, .processorMs = 3.0, .graphicsMs = 7.6}});
    CHECK(adviceFor(close, 90).rateHz == 90 && adviceFor(close, 90).isSet);
    CHECK(adviceFor(close, 120).rateHz == 120 && adviceFor(close, 120).isSet);
    CHECK(adviceFor(close, kFast).rateHz == 120);
    const PlayRecord room = sessionOf({{.percent = 100, .processorMs = 3.0, .graphicsMs = 7.0}});
    const Advice faster = adviceFor(room, 90);
    CHECK(faster.rateHz == 120 && faster.tooHighHz == 0);
    CHECK(wordsOf(faster).at(0) == "Your PC can run 120 Hz: 100% of frames on time.");
    CHECK(wordsOf(faster).at(1) == "Set the headset to 120 Hz in SteamVR." && wordsOf(faster).size() == 4);
}

TEST(two_missed_frames_in_a_hundred_are_as_many_as_fit) {
    const auto missing = [](int percent) {
        const std::vector<Share> shares{{.percent = 100 - percent, .processorMs = 4.0, .graphicsMs = 9.0},
                                        {.percent = percent, .processorMs = 4.0, .graphicsMs = 11.5}};
        return sessionOf(shares);
    };
    CHECK(adviceFor(missing(2), 90).rateHz == 90);
    CHECK(adviceFor(missing(3), 90).rateHz == 80);
}

TEST(a_slow_pc_gets_the_rate_whose_half_it_holds) {
    const Advice half = adviceFor(sessionOf({{.percent = 100, .processorMs = 8.0, .graphicsMs = 22.0}}));
    CHECK(half.pace == Advice::Pace::half && half.rateHz == 80 && half.targetHz == 80);
    CHECK(wordsOf(half).at(0) == "144 Hz is too high: 0% of frames on time.");
    CHECK(wordsOf(half).back() == "Or set the headset to 80 Hz in SteamVR: steady 40 FPS.");
    const Advice set = adviceFor(sessionOf({{.percent = 100, .processorMs = 8.0, .graphicsMs = 22.0}}), 80);
    CHECK(wordsOf(set).at(0) == "80 Hz runs at half rate: steady 40 FPS." && wordsOf(set).size() == 3);
    const Advice none = adviceFor(sessionOf({{.percent = 100, .processorMs = 8.0, .graphicsMs = 40.0}}));
    CHECK(none.pace == Advice::Pace::none && none.rateHz == 0 && none.suggestions[0]);
    CHECK(wordsOf(none).front() == "These settings are too heavy for your PC.");
    CHECK(wordsOf(none).size() == 3);
}

TEST(other_headsets_get_72_and_the_nearest_rate) {
    constexpr Share kFor72{.percent = 100, .processorMs = 4.0, .graphicsMs = 12.6};
    constexpr Share kNearly90{.percent = 100, .processorMs = 4.0, .graphicsMs = 9.5};
    constexpr Share kForEvery{.percent = 100, .processorMs = 4.0, .graphicsMs = 5.0};
    PlayRecord record = sessionOf({kFor72});
    CHECK(adviceFor(record).pace == Advice::Pace::half);  // an Index has no 72
    record.valveIndex = false;
    const Advice advice = adviceFor(record);
    CHECK(advice.rateHz == 72 && advice.pace == Advice::Pace::full && advice.anyRate);
    CHECK(wordsOf(advice).back() ==
          "Or set the headset to 72 Hz (or the closest lower rate) in SteamVR: 100% of frames on time.");
    record.steamVr = false;
    CHECK(wordsOf(adviceFor(record)).back() ==
          "Or set the headset to 72 Hz (or the closest lower rate) in your headset's app: 100% of frames on time.");
    // The rate the headset is set to is one it has.
    record = sessionOf({kNearly90});
    CHECK(adviceFor(record, 75).rateHz == 90 && adviceFor(record, 95).rateHz == 95);
    record = sessionOf({kForEvery});
    const Advice fastest = adviceFor(record, 165);
    CHECK(fastest.rateHz == 165 && fastest.isSet && fastest.targetHz == 0 && wordsOf(fastest).size() == 1);
}

TEST(a_slow_processor_is_never_told_to_lower_the_resolution) {
    constexpr Share kSlowProcessor{.percent = 100, .processorMs = 10.0, .graphicsMs = 5.0};
    PlayRecord record = sessionOf({kSlowProcessor});
    Advice advice = adviceFor(record);
    CHECK(advice.rateHz == 90 && advice.limit == Limit::processor);
    CHECK(remedyOf(advice, 0) == Remedy::oneRun && remedyOf(advice, 1) == Remedy::mirrorsOff);
    CHECK(wordsOf(advice).at(1) == "Bottleneck: CPU.");
    CHECK(wordsOf(advice).at(2) ==
          "To reach 144 Hz, try: set Eye Drawing to One Run, turn off Enhanced Mirrors (GPU-heavy).");
    record.setup.eyeDrawing = dtvr::EyeDrawing::oneRun;
    record.setup.improvedMirrors = false;
    advice = adviceFor(record);
    CHECK(!advice.suggestions[0] && !advice.suggestions[1]);
    CHECK(wordsOf(advice).at(1) == "Bottleneck: CPU." && wordsOf(advice).size() == 3);
}

// It costs the most, and the headset's own picture loses nothing without it.
TEST(the_streamer_view_is_the_first_thing_to_turn_off) {
    PlayRecord record = sessionOf({kFor90});
    record.setup.streamerView = true;
    const Advice advice = adviceFor(record);
    CHECK(remedyOf(advice, 0) == Remedy::spectatorView && remedyOf(advice, 1) == Remedy::steamVrScale);
    const auto says = [](const std::string &line) {
        return line.find("set Spectator View to Dominant Eye") != std::string::npos;
    };
    CHECK(std::ranges::any_of(wordsOf(advice), says));
    CHECK(dtvr::parsePlayRecord(dtvr::formatPlayRecord(record)) == record);
    // A file written before there was one.
    std::string old = dtvr::formatPlayRecord(sessionOf({kFor90}));
    constexpr std::string_view kLine = "streamer_view = 0\n";
    const std::size_t line = old.find(kLine);
    CHECK(line != std::string::npos);
    CHECK(dtvr::parsePlayRecord(old.erase(std::min(line, old.size()), kLine.size())) == sessionOf({kFor90}));
}

TEST(when_both_limit_each_gets_one_suggestion) {
    const Advice advice = adviceFor(sessionOf({{.percent = 50, .processorMs = 10.0, .graphicsMs = 5.0},
                                               {.percent = 50, .processorMs = 10.0, .graphicsMs = 10.0}}));
    CHECK(advice.limit == Limit::both);
    CHECK(remedyOf(advice, 0) == Remedy::oneRun && remedyOf(advice, 1) == Remedy::steamVrScale);
}

TEST(only_what_is_not_chosen_already_is_suggested) {
    constexpr int kWhole = 100;  // percent
    constexpr int kMore = 120;
    constexpr int kLess = 90;
    PlayRecord record = sessionOf({kFor90});
    record.setup.steamVrScale = kWhole;
    record.setup.resolution = kMore;
    record.setup.lensMask = false;
    AdviceContext now{.setup = record.setup, .headsetHz = 0, .dlss = false, .fsr = true};
    Advice advice = dtvr::adviceOf(&record, now);
    CHECK(remedyOf(advice, 0) == Remedy::renderScale && suggested(advice, 0).from == kMore);
    CHECK(suggested(advice, 1).smoothing == Smoothing::fsrQuality);
    record.setup.resolution = kLess;
    now.setup.resolution = kLess;
    now.fsr = false;
    advice = dtvr::adviceOf(&record, now);
    CHECK(remedyOf(advice, 0) == Remedy::lensMask && remedyOf(advice, 1) == Remedy::mirrorsOff);
    CHECK(dtvr::advice::fasterUpscaler(Smoothing::fsrBalanced, true, true) == Smoothing::fsrPerformance);
    CHECK(!dtvr::advice::fasterUpscaler(Smoothing::dlssPerformance, true, true));
    CHECK(dtvr::advice::fasterUpscaler(Smoothing::dlaa, true, true) == Smoothing::dlssQuality);
}

TEST(without_a_session_one_line_says_what_is_needed) {
    CHECK(wordsOf({}).size() == 1);
    CHECK(wordsOf({.state = Advice::State::measuring, .minutesLeft = 2}).front() == "Measuring: 2 min of play left.");
    CHECK(wordsOf({.state = Advice::State::changed}).size() == 1);
}
