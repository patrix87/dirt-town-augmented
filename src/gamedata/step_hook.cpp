// step_hook.cpp - MinHook hooks on the game's functions that make a step of its world, which time them.
#include "gamedata/step_hook.h"
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's three (build 27535554: 0x11b3e80, 0x11ae400, 0xe85e30): each takes the world in rcx and nothing else,
// and no caller uses a result; what rax holds is handed back all the same.
using WorldFunction = void *(*)(void *world);

enum class Which : std::uint8_t {
    first,
    second,
    between
};
constexpr std::size_t kFunctions = 3;

// The time goes to the innermost of the functions that is running, so none is counted twice: the first part calls the
// second, and the mod's own end of the frame, with its wait for the headset, runs within the first, in the game's call
// that sends its commands (StepPause). All but the flag is touched on one thread only, the first caller's, which is the
// one the game's renderer runs on.
struct State {
    std::array<WorldFunction, kFunctions> originals{};  // set once, before the hooks are on
    std::atomic<DWORD> thread = 0;                      // the first call's
    std::atomic<bool> otherThread = false;
    std::optional<Which> running;
    std::int64_t since = 0;                        // the counter as that one began or went on
    std::array<std::int64_t, kFunctions> ticks{};  // of the performance counter, since last taken
    int firsts = 0;
    int seconds = 0;
    std::optional<std::size_t> begun;  // where the world marks a step begun
    double msPerTick = 0.0;
};

State &state() {
    static State instance;
    return instance;
}

// Whether this is the thread the times are kept on: the first one that asks.
bool isTheirThread(State &now) {
    const DWORD here = GetCurrentThreadId();
    DWORD first = 0;
    if (now.thread.compare_exchange_strong(first, here, std::memory_order_relaxed) || first == here) {
        return true;
    }
    now.otherThread.store(true, std::memory_order_relaxed);
    return false;
}

// From here on the time is this one's, or nobody's. Whose it was.
std::optional<Which> goOnWith(State &now, std::optional<Which> which) {
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);  // cannot fail on Windows XP and later
    if (now.running) {
        now.ticks.at(static_cast<std::size_t>(*now.running)) += counter.QuadPart - now.since;
    }
    now.since = counter.QuadPart;
    return std::exchange(now.running, which);
}

// Calls the game's own, timed.
void *timed(Which which, void *world) {
    State &now = state();
    const WorldFunction original = now.originals.at(static_cast<std::size_t>(which));
    if (original == nullptr) {
        return nullptr;  // never: it is set before the hook is on
    }
    if (!isTheirThread(now)) {
        return original(world);
    }
    const std::optional<Which> outer = goOnWith(now, which);
    void *const result = original(world);
    goOnWith(now, outer);
    return result;
}

// On the game's main thread, for each step. It begins by calling the second part for the step before, if that is not
// ended yet.
void *firstPart(void *world) {
    state().firsts += isTheirThread(state()) ? 1 : 0;
    return timed(Which::first, world);
}

// On the game's main thread: once the ground is back from the graphics card, before the next step at the latest, and
// by every first part. It returns at once where no step is begun.
void *secondPart(void *world) {
    State &now = state();
    if (now.begun && world != nullptr && isTheirThread(now) &&
        *(static_cast<const std::byte *>(world) + *now.begun) != std::byte{0}) {
        now.seconds++;
    }
    return timed(Which::second, world);
}

// On the game's main thread, for each frame it draws.
void *betweenSteps(void *world) {
    return timed(Which::between, world);
}

bool hook(const Program &program, std::size_t place, Which which, WorldFunction ours) {
    auto *function = const_cast<std::byte *>(&program.bytes[place]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(ours), &original);
    WorldFunction &kept = state().originals.at(static_cast<std::size_t>(which));
    if (status == MH_OK) {
        kept = reinterpret_cast<WorldFunction>(original);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        kept = nullptr;
        log::info("the game's function at {:#x} could not be hooked ({}); its time is not told", place,
                  MH_StatusToString(status));
        return false;
    }
    return true;
}

}  // namespace

bool timeSteps() {
    State &now = state();
    if (now.originals.at(0) != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<StepFunctions> functions = findStepFunctions(program);
    LARGE_INTEGER frequency{};
    if (!functions || QueryPerformanceFrequency(&frequency) == 0 || frequency.QuadPart <= 0) {
        log::write("the game's functions for a step of its world were not found; their times are not told");
        return false;
    }
    constexpr double kMsPerSecond = 1000.0;
    now.msPerTick = kMsPerSecond / static_cast<double>(frequency.QuadPart);
    now.begun = functions->begun;
    // The second first: the first calls it.
    if (!hook(program, functions->second, Which::second, &secondPart) ||
        !hook(program, functions->first, Which::first, &firstPart)) {
        return false;
    }
    const std::size_t between = functions->between.value_or(0);  // 0: none
    const bool betweenTimed = between != 0 && hook(program, between, Which::between, &betweenSteps);
    log::info("debug: the game's steps of its world are timed (its functions at {:#x} and {:#x}, between steps {:#x})",
              functions->first, functions->second, betweenTimed ? between : 0);
    return true;
}

StepPause::StepPause() {
    State &now = state();
    paused_ = now.originals.at(0) != nullptr && now.running && isTheirThread(now);
    if (paused_) {
        running_ = static_cast<std::size_t>(goOnWith(now, std::nullopt).value_or(Which::first));  // one is running
    }
}

StepPause::~StepPause() {
    if (paused_) {
        goOnWith(state(), static_cast<Which>(running_));
    }
}

StepTimes takeStepTimes() {
    State &now = state();
    if (now.originals.at(0) == nullptr || !isTheirThread(now)) {
        return {.otherThread = now.otherThread.load(std::memory_order_relaxed)};
    }
    const std::array<std::int64_t, kFunctions> ticks = std::exchange(now.ticks, {});
    const auto taken = [&](Which which) {
        return static_cast<double>(ticks.at(static_cast<std::size_t>(which))) * now.msPerTick;
    };
    return {.first = taken(Which::first),
            .second = taken(Which::second),
            .between = taken(Which::between),
            .firsts = std::exchange(now.firsts, 0),
            .seconds = std::exchange(now.seconds, 0),
            .otherThread = now.otherThread.load(std::memory_order_relaxed)};
}

}  // namespace dtvr::gamedata
