// walk_hook.cpp - a MinHook hook on the game's function that reads a control, for the two the player walks with.
#include "gamedata/walk_hook.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's: its bindings, the control's number in the low byte, the gamepad's layer in the low byte, and one more
// pointer; how far the control is pushed, 1 for all the way. Read in the game's code, build 27535554, at 0x10b90: it
// uses the four as they come and nothing from the stack, and adds up what the keyboard, the mouse and the gamepad
// give.
using ControlReader = float (*)(void *bindings, std::uint32_t control, std::uint32_t layer, void *more);

constexpr std::uint32_t kLowByte = 0xFF;

using Clock = std::chrono::steady_clock;

// How long a head's turn counts when no frame follows it: frames come 72 to 144 times a second, so this is many of
// them, and short enough that a view that stopped does not steer for the player.
constexpr std::chrono::milliseconds kTurnLasts{250};

// The render thread writes the head's turn; the game reads its controls on the thread its play screen runs on, which
// may be another one. Both hold the lock for a few copies only.
struct Shared {
    std::mutex lock;
    std::optional<double> turn;  // the head's from the game's camera: radians, positive to the right
    Clock::time_point turnAt;
    WalkNotes notes;
    DWORD caller = 0;  // the thread of the last reading
    // Set once, before the hook is on, and only read after.
    ControlReader original = nullptr;
    WalkControls controls;
};

Shared &shared() {
    static Shared instance;
    return instance;
}

// The head's turn now, when there is a fresh one; a reading counted for the log.
std::optional<double> turnNow() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.notes.reads++;
    state.caller = GetCurrentThreadId();
    if (!state.turn || Clock::now() - state.turnAt > kTurnLasts) {
        return std::nullopt;
    }
    return state.turn;
}

void note(const WalkPush &pushed, const WalkPush &given, double turn) {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.notes.turned++;
    state.notes.pushed = pushed;
    state.notes.given = given;
    state.notes.turn = turn;
}

// On the game's thread, for every control its play screen and its menus read this way: a dozen in a frame.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
float readControl(void *bindings, std::uint32_t control, std::uint32_t layer, void *more) {
    const Shared &state = shared();
    const ControlReader original = state.original;
    if (original == nullptr) {
        return 0.0f;  // cannot be: it is set before the hook is on
    }
    const std::uint32_t number = control & kLowByte;
    const bool isAhead = number == state.controls.ahead;
    if (!isAhead && number != state.controls.right) {
        return original(bindings, control, layer, more);
    }
    const std::optional<double> turn = turnNow();
    if (!turn) {
        return original(bindings, control, layer, more);
    }
    // The game asks for one control at a time, and the turned one needs both: the other is read here, as the game
    // does a moment before or after, the rest of what it asked with kept.
    const std::uint32_t rest = control & ~kLowByte;
    const WalkPush pushed{.ahead = original(bindings, rest | state.controls.ahead, layer, more),
                          .right = original(bindings, rest | state.controls.right, layer, more)};
    const WalkPush given = turnedPush(pushed, *turn);
    note(pushed, given, *turn);
    return isAhead ? given.ahead : given.right;
}

}  // namespace

bool hookWalk() {
    Shared &state = shared();
    if (state.original != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<WalkControls> controls = findWalkControls(program);
    if (!controls) {
        log::write("the game's code that reads the walk's controls was not found; the walker walks as in the game");
        return false;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[controls->reader]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&readControl), &original);
    if (status == MH_OK) {
        // Before the hook is on: the game may call it at once.
        state.controls = *controls;
        state.original = reinterpret_cast<ControlReader>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        state.original = nullptr;
        log::info("the game's function that reads the walk's controls could not be hooked ({}); the walker walks as "
                  "in the game",
                  MH_StatusToString(status));
        return false;
    }
    log::info("in first person on foot the walker walks where the player looks (the game's function at {:#x}, "
              "controls {} and {})",
              controls->reader, static_cast<int>(controls->ahead), static_cast<int>(controls->right));
    return true;
}

void walkTurned(double turn) {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.turn = turn;
    state.turnAt = Clock::now();
}

void walkAsGame() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    state.turn.reset();
}

WalkNotes takeWalkNotes() {
    Shared &state = shared();
    const std::scoped_lock held(state.lock);
    WalkNotes notes = state.notes;
    notes.otherThread = state.caller != 0 && state.caller != GetCurrentThreadId();
    state.notes = {};
    return notes;
}

}  // namespace dtvr::gamedata
