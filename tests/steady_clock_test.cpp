// steady_clock_test.cpp - the game's clock in the headset's rhythm (src/common/steady_clock.h): steady steps whatever
// the real time between frames, dropped frames, hitches resynced, never far from the real clock nor going back, and
// the setting that turns it on.
#include "test.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include "common/live_settings.h"
#include "common/settings.h"
#include "common/steady_clock.h"

namespace {

using dtvr::SteadySteps;
using Step = SteadySteps::Step;

constexpr std::int64_t kPeriodNs = 13'888'889;  // 72 Hz
constexpr std::int64_t kMicrosecondNs = 1'000;
constexpr std::int64_t kMillisecondNs = 1'000'000;
constexpr int kFrames = 200;     // over many turns of the jitter below
constexpr int kToTheLimit = 20;  // frames: enough to reach the 30 ms limit either way

// Frames whose starts come at real times and whose display times the headset predicted, as the mod sees them; the
// game's clock at each start, which is the real one and the offset.
struct Frames {
    SteadySteps steps;
    std::int64_t real = 5'000'000'000;  // nanoseconds since SDL started: any
    std::int64_t display = 77'000'000'000;
    std::int64_t game = 0;  // at the last start
    Step step = Step::real;

    // The next frame starts realStep after the last, to be shown displayStep after it; or not shown. The game's
    // clock's step.
    std::int64_t next(std::int64_t realStep, std::optional<std::int64_t> displayStep) {
        real += realStep;
        std::optional<std::int64_t> shown;
        if (displayStep) {
            display += *displayStep;
            shown = display;
        }
        step = steps.frameStarts(real, shown);
        const std::int64_t before = game;
        game = real + steps.offsetNs();
        return game - before;
    }
};

// The real time between the starts of frames at 72 Hz, as the wait for the headset and the work around it shift them:
// up to 1.5 ms either way, as on a slower PC.
constexpr std::array<std::int64_t, 8> kJitterUs{400, -1500, 900, -200, 1500, -800, 0, -300};

}  // namespace

TEST(steady_clock_steps_by_the_display_whatever_the_real_time) {
    Frames frames;
    frames.next(kPeriodNs, kPeriodNs);  // the first frame: from here on
    CHECK(frames.step == Step::resynced);
    for (int i = 0; i < kFrames; i++) {
        const std::int64_t jitter = kJitterUs.at(static_cast<std::size_t>(i) % kJitterUs.size()) * kMicrosecondNs;
        const std::int64_t step = frames.next(kPeriodNs + jitter, kPeriodNs);
        CHECK(frames.step == Step::steady);
        // One period, less the pull back to the real clock: a few microseconds.
        CHECK(std::abs(step - kPeriodNs) < 50 * kMicrosecondNs);
        CHECK(std::abs(frames.steps.offsetNs()) <= 3 * kMillisecondNs);
    }
}

TEST(steady_clock_steps_over_dropped_frames_by_their_periods) {
    Frames frames;
    frames.next(kPeriodNs, kPeriodNs);
    frames.next(kPeriodNs, kPeriodNs);
    // The headset showed the frame before twice: this one two periods on, and the wait for it took about as long.
    const std::int64_t step = frames.next(2 * kPeriodNs + 700 * kMicrosecondNs, 2 * kPeriodNs);
    CHECK(frames.step == Step::steady);
    CHECK(std::abs(step - 2 * kPeriodNs) < 50 * kMicrosecondNs);
}

TEST(steady_clock_goes_on_at_real_speed_over_a_hitch) {
    Frames frames;
    frames.next(kPeriodNs, kPeriodNs);
    frames.next(kPeriodNs + kMillisecondNs, kPeriodNs);
    const std::int64_t offset = frames.steps.offsetNs();
    constexpr std::int64_t kHitchNs = 150 * kMillisecondNs;  // over SteadySteps::kMostStepNs
    const std::int64_t step = frames.next(kHitchNs, kHitchNs);
    CHECK(frames.step == Step::resynced);
    CHECK(step == kHitchNs);  // real speed: the offset stays
    CHECK(frames.steps.offsetNs() == offset);
    frames.next(kPeriodNs, 0);  // a display time that did not move on
    CHECK(frames.step == Step::resynced);
    frames.next(kPeriodNs, kPeriodNs);
    CHECK(frames.step == Step::steady);
}

TEST(steady_clock_never_strays_beyond_its_limit) {
    // Frames that come much faster than the headset's display times step: the game's clock would run ahead, and is
    // held at the limit, where it goes on at real speed.
    Frames frames;
    frames.next(kPeriodNs, kPeriodNs);
    for (int i = 0; i < kToTheLimit; i++) {
        frames.next(2 * kMillisecondNs, kPeriodNs);
        CHECK(frames.steps.offsetNs() <= SteadySteps::kMostOffsetNs);
    }
    CHECK(frames.steps.offsetNs() == SteadySteps::kMostOffsetNs);
    CHECK(frames.step == Step::resynced);
    CHECK(frames.next(2 * kMillisecondNs, kPeriodNs) == 2 * kMillisecondNs);
    // And the other way: frames slower than the display steps.
    Frames slow;
    slow.next(kPeriodNs, kPeriodNs);
    for (int i = 0; i < kToTheLimit; i++) {
        slow.next(3 * kPeriodNs, kPeriodNs);
    }
    CHECK(slow.steps.offsetNs() == -SteadySteps::kMostOffsetNs);
}

TEST(steady_clock_comes_back_to_the_real_one) {
    // In steady frames, by 2 % of the distance a frame; then, with no display time (the headset taken off, the
    // setting off), by at most 1 ms a frame until it is the real one.
    Frames frames;
    frames.next(kPeriodNs, kPeriodNs);
    constexpr std::int64_t kAheadNs = 10 * kMillisecondNs;
    frames.next(kPeriodNs - kAheadNs, kPeriodNs);  // a frame that started early: the game's clock is 10 ms ahead
    const std::int64_t ahead = frames.steps.offsetNs();
    CHECK(ahead == kAheadNs);
    frames.next(kPeriodNs, kPeriodNs);
    CHECK(frames.steps.offsetNs() == ahead - ahead / SteadySteps::kPullDivisor);
    constexpr int kWholeMilliseconds = 9;  // of the 9.8 ms it is ahead then
    for (int i = 0; i < kWholeMilliseconds; i++) {
        const std::int64_t step = frames.next(kPeriodNs, std::nullopt);
        CHECK(frames.step == Step::real);
        CHECK(step == kPeriodNs - SteadySteps::kSlewNs);  // a little slower, never back
    }
    frames.next(kPeriodNs, std::nullopt);
    frames.next(kPeriodNs, std::nullopt);
    CHECK(frames.steps.offsetNs() == 0);
    // Behind, the same way.
    Frames behind;
    behind.next(kPeriodNs, kPeriodNs);
    constexpr std::int64_t kBehindNs = 2'500'000;  // 2.5 ms
    behind.next(kPeriodNs + kBehindNs, kPeriodNs);
    CHECK(behind.steps.offsetNs() < 0);
    for (int i = 0; i < 3; i++) {
        behind.next(kPeriodNs, std::nullopt);
    }
    CHECK(behind.steps.offsetNs() == 0);
}

TEST(steady_clock_readings_never_go_back) {
    std::atomic<std::uint64_t> last = 0;
    CHECK(dtvr::neverBack(last, 100) == 100);
    CHECK(dtvr::neverBack(last, 90) == 100);  // the offset came back between two readings
    CHECK(dtvr::neverBack(last, 100) == 100);
    CHECK(dtvr::neverBack(last, 130) == 130);
    CHECK(last.load() == 130);
}

TEST(steady_clock_is_a_setting_on_by_default_taken_in_play) {
    CHECK(dtvr::Settings{}.steadyClock);
    CHECK(dtvr::parseSettings("").steadyClock);  // a new file
    dtvr::Settings own;
    own.steadyClock = false;
    CHECK(!dtvr::parseSettings(dtvr::formatSettings(own)).steadyClock);
    CHECK(!dtvr::parseSettings("steady_game_clock = off\n").steadyClock);
    CHECK(!dtvr::runningSettings(dtvr::Settings{}, own).steadyClock);
}
