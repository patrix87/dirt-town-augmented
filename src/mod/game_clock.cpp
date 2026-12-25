// game_clock.cpp - the hooks on the game's three clocks, the offset they add to SDL's, set at each frame's start, and
// what the log says of them.
// Cost: off, one branch a frame and nothing in the game's calls. On, in each of the game's readings of a clock (some
// 150 a frame, by DirtTownVR's count in the game: SDL_GetTicksNS about 145 times, SDL_GetTicks 3, the counter once)
// SDL's own reading and three relaxed atomic operations, some 10 ns more; at each frame's start three readings of
// SDL's clocks and a few stores.
#include "mod/game_clock.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>
#include "common/steady_clock.h"
#include "mod/log.h"

namespace dtvr::game_clock {
namespace {

using Clock = Uint64(SDLCALL *)();

// The game's clocks, as their places in the counts below.
enum Reading : std::uint8_t {
    kTicksNs,
    kTicksMs,
    kCounter,
    kReadings,
};

constexpr auto kRelaxed = std::memory_order_relaxed;
constexpr std::int64_t kFirstReportNs = 10'000'000'000;  // after the clock is hooked: 10 s
constexpr std::int64_t kReportEveryNs = 60'000'000'000;  // then once a minute
constexpr std::size_t kMostReports = 30;                 // half an hour's worth in a session
constexpr double kMsPerNs = 1e-6;
constexpr double kNsPerSecond = 1e9;
constexpr double kLeastTicksPerNs = 1e-9;  // a counter of 1 Hz, for a division that cannot be by 0

struct ClockState {
    SdlTable *game = nullptr;  // the game's own table, which its every SDL call goes through
    // What the game's table had: SDL's own.
    Clock ticksNs = nullptr;
    Clock ticksMs = nullptr;
    Clock counter = nullptr;
    Clock counterPerSecond = nullptr;

    // Read by the hooks, on any thread: the game's clock less SDL's, in nanoseconds and in the counter's ticks, set at
    // each frame's start.
    std::atomic<std::int64_t> offsetNs = 0;
    std::atomic<std::int64_t> offsetTicks = 0;
    // The last value of each clock handed to the game, which the next one never goes below.
    std::array<std::atomic<std::uint64_t>, kReadings> last{};
    // The game's readings of each since the last report.
    std::array<std::atomic<std::uint64_t>, kReadings> calls{};
    // SDL's counter at the last frame's start, and the ticks from it to each of the game's readings of the counter, its
    // frame timer (once a frame, by DirtTownVR's count), summed: when in its frame the game reads it.
    std::atomic<std::uint64_t> frameStartTicks = 0;
    std::atomic<std::uint64_t> timerTicks = 0;

    // The render thread's own.
    double ticksPerNs = 0.0;
    SteadySteps steps;
    bool hooked = false;
    std::int64_t lastOffsetNs = 0;  // in the frame before
    std::uint64_t frames = 0;       // since the last report
    std::uint64_t steady = 0;
    std::uint64_t resynced = 0;
    std::int64_t farthestNs = 0;  // from SDL's clock, either way
    std::int64_t nextReportNs = 0;
    std::size_t reports = 0;
};

ClockState &state() {
    // Never destroyed: the game may read its clocks on another thread as the process ends.
    static ClockState *const instance = std::make_unique<ClockState>().release();
    return *instance;
}

// A reading for the game: SDL's, on by the offset, never before 0 nor before the last one handed out.
Uint64 handOut(Reading reading, std::int64_t real, std::int64_t offset) {
    ClockState &clock = state();
    clock.calls.at(reading).fetch_add(1, kRelaxed);
    return neverBack(clock.last.at(reading), static_cast<std::uint64_t>(std::max<std::int64_t>(real + offset, 0)));
}

// The hooks, on any of the game's threads.
Uint64 SDLCALL ticksNs() {
    const ClockState &clock = state();
    return handOut(kTicksNs, static_cast<std::int64_t>(clock.ticksNs()), clock.offsetNs.load(kRelaxed));
}

Uint64 SDLCALL ticksMs() {
    const ClockState &clock = state();
    const auto now = static_cast<std::int64_t>(clock.ticksNs()) + clock.offsetNs.load(kRelaxed);
    return handOut(kTicksMs, now / static_cast<std::int64_t>(SDL_NS_PER_MS), 0);
}

Uint64 SDLCALL counter() {
    ClockState &clock = state();
    const Uint64 real = clock.counter();
    const Uint64 start = clock.frameStartTicks.load(kRelaxed);
    clock.timerTicks.fetch_add(real > start ? real - start : 0, kRelaxed);
    return handOut(kCounter, static_cast<std::int64_t>(real), clock.offsetTicks.load(kRelaxed));
}

// The game's table gets these clocks; another thread may be reading them, so each is stored whole.
void putInTable(SdlTable &game, Clock nanoseconds, Clock milliseconds, Clock ticks) {
    std::atomic_ref(game.SDL_GetTicksNS).store(nanoseconds);
    std::atomic_ref(game.SDL_GetTicks).store(milliseconds);
    std::atomic_ref(game.SDL_GetPerformanceCounter).store(ticks);
}

// Whether no reading handed to the game is later than SDL's clocks now: then the game's own may take over.
bool backOnReal(const ClockState &clock) {
    const Uint64 now = clock.ticksNs();
    return clock.last.at(kTicksNs).load(kRelaxed) <= now &&
           clock.last.at(kTicksMs).load(kRelaxed) <= now / SDL_NS_PER_MS &&
           clock.last.at(kCounter).load(kRelaxed) <= clock.counter();
}

void writeReport(ClockState &clock) {
    const double frames = static_cast<double>(std::max<std::uint64_t>(clock.frames, 1));
    const auto perFrame = [&clock, frames](Reading reading) {
        return static_cast<double>(clock.calls.at(reading).exchange(0, kRelaxed)) / frames;
    };
    const double nanoseconds = perFrame(kTicksNs);
    const double milliseconds = perFrame(kTicksMs);
    const double timer = perFrame(kCounter);
    const double timerAfter = static_cast<double>(clock.timerTicks.exchange(0, kRelaxed)) /
                              std::max(timer * frames, 1.0) / std::max(clock.ticksPerNs, kLeastTicksPerNs) * kMsPerNs;
    log::info("game clock: in {} frames, {} steady steps, {} resynced; the game read SDL_GetTicksNS {:.1f}, "
              "SDL_GetTicks {:.1f} and SDL_GetPerformanceCounter {:.2f} times a frame, the counter {:.2f} ms after the "
              "frame's start on average; its clock at most {:.2f} ms from SDL's",
              clock.frames, clock.steady, clock.resynced, nanoseconds, milliseconds, timer, timerAfter,
              static_cast<double>(clock.farthestNs) * kMsPerNs);
    clock.frames = 0;
    clock.steady = 0;
    clock.resynced = 0;
    clock.farthestNs = 0;
}

void hook(ClockState &clock, std::int64_t realNs) {
    clock.ticksPerNs = static_cast<double>(clock.counterPerSecond()) / kNsPerSecond;
    clock.nextReportNs = realNs + kFirstReportNs;
    clock.frames = 0;
    for (std::atomic<std::uint64_t> &calls : clock.calls) {
        calls.store(0, kRelaxed);
    }
    clock.timerTicks.store(0, kRelaxed);
    putInTable(*clock.game, &ticksNs, &ticksMs, &counter);
    clock.hooked = true;
    log::write("game clock: steady (Steady Game Clock on): at each frame's start the game's clock moves on by the "
               "headset's display step");
}

void unhook(ClockState &clock) {
    putInTable(*clock.game, clock.ticksNs, clock.ticksMs, clock.counter);
    clock.hooked = false;
    writeReport(clock);
    log::write("game clock: the game's own again (Steady Game Clock off)");
}

// The step's count, and the log's line now and then.
void note(ClockState &clock, SteadySteps::Step step, std::int64_t realNs) {
    clock.frames++;
    clock.steady += step == SteadySteps::Step::steady ? 1U : 0U;
    clock.resynced += step == SteadySteps::Step::resynced ? 1U : 0U;
    clock.farthestNs = std::max(clock.farthestNs, std::abs(clock.steps.offsetNs()));
    if (realNs >= clock.nextReportNs && clock.reports < kMostReports) {
        clock.reports++;
        clock.nextReportNs = realNs + kReportEveryNs;
        writeReport(clock);
    }
}

}  // namespace

void prepare(SdlTable &game) {
    ClockState &clock = state();
    clock.game = &game;
    clock.ticksNs = game.SDL_GetTicksNS;
    clock.ticksMs = game.SDL_GetTicks;
    clock.counter = game.SDL_GetPerformanceCounter;
    clock.counterPerSecond = game.SDL_GetPerformanceFrequency;
}

void frameStarts(bool steady, std::optional<std::int64_t> displayNs) {
    ClockState &clock = state();
    if ((!steady && !clock.hooked) || clock.game == nullptr || clock.ticksNs == nullptr || clock.ticksMs == nullptr ||
        clock.counter == nullptr || clock.counterPerSecond == nullptr) {
        return;
    }
    const auto realNs = static_cast<std::int64_t>(clock.ticksNs());
    if (steady && !clock.hooked) {
        hook(clock, realNs);
    }
    const SteadySteps::Step step = clock.steps.frameStarts(realNs, steady ? displayNs : std::nullopt);
    const std::int64_t offset = clock.steps.offsetNs();
    clock.offsetNs.store(offset, kRelaxed);
    clock.offsetTicks.store(std::llround(static_cast<double>(offset) * clock.ticksPerNs), kRelaxed);
    clock.frameStartTicks.store(clock.counter(), kRelaxed);
    note(clock, step, realNs);
    // The game's clock has been SDL's for a whole frame, and no reading handed out is later than SDL's now.
    if (!steady && offset == 0 && clock.lastOffsetNs == 0 && backOnReal(clock)) {
        unhook(clock);
    }
    clock.lastOffsetNs = offset;
}

void report() {
    ClockState &clock = state();
    if (clock.hooked && clock.frames != 0) {
        writeReport(clock);
    }
}

}  // namespace dtvr::game_clock
