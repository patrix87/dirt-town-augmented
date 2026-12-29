// look_behind_hook.cpp - a MinHook hook on the game's function that says whether a control is down.
#include "gamedata/look_behind_hook.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/look_behind.h"
#include "gamedata/reader_hook.h"
#include "gamedata/view_controls.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0x10c30): the player's keys and buttons, the control's number in the low byte, which of
// their sets counts in the low byte, and what was pressed.
using ControlDown = bool (*)(const void *bindings, std::uint32_t control, std::uint32_t set, void *pressed);

// Written and read on the game's render thread only, so there is no lock.
struct State {
    ControlDown original = nullptr;  // set once, before the hook is on
    std::uint8_t control = 0;
    LookBehindNow player;  // but the time, which is read as the game asks for this control
    TapOrHold press;
};

State &state() {
    static State instance;
    return instance;
}

// Windows' clock of some 15 ms a step: close enough to tell a tap of a quarter of a second.
double secondsNow() {
    constexpr double kSecondsPerMs = 1e-3;
    return static_cast<double>(GetTickCount64()) * kSecondsPerMs;
}

// In the place of the game's, some 8 times in each frame: for every other control one comparison.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
bool controlDown(const void *bindings, std::uint32_t control, std::uint32_t set, void *pressed) {
    State &now = state();
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
    const bool down = now.original(bindings, control, set, pressed);
    if (static_cast<std::uint8_t>(control) != now.control) {
        return down;
    }
    now.player.seconds = secondsNow();
    return now.press.read(down, now.player);
}

}  // namespace

void hookLookBehind() {
    State &now = state();
    if (now.original != nullptr) {
        return;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<LookBehind> behind = findLookBehind(program);
    if (!behind) {
        log::write("the game's Look behind was not found in its code; the mod's own Recenter View recenters");
        return;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[behind->reader]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&controlDown), &original);
    if (status == MH_OK) {
        now.control = behind->control;  // before the hook is on: the game may call it at once
        now.press = TapOrHold(behind->limit);
        now.original = reinterpret_cast<ControlDown>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        now.original = nullptr;
        log::info("the game's Look behind could not be hooked ({}); the mod's own Recenter View recenters",
                  MH_StatusToString(status));
        return;
    }
    log::info("a tap of the game's Look behind recenters, and in VR holding it does nothing (control {}, read by the "
              "function at {:#x}, a tap up to {:.2f} s)",
              static_cast<int>(behind->control), behind->reader, behind->limit);
}

void lookBehindPlayed(bool inHeadset, bool menuOpen) {
    state().player = {.inHeadset = inHeadset, .menuOpen = menuOpen};
}

bool takeLookBehindTap() {
    return state().press.takeTap();
}

}  // namespace dtvr::gamedata
