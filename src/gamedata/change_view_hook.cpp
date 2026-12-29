// change_view_hook.cpp - a MinHook hook on the game's function that does an action the player pressed a key for.
#include "gamedata/change_view_hook.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/reader_hook.h"
#include "gamedata/view_controls.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0x9669f0): what an action works on, its number in the low byte, and whether a gamepad's
// button did it in the low byte.
using Dispatch = void (*)(void *context, std::uint32_t action, std::uint32_t fromPad);

// Written and read on the game's render thread only, so there is no lock.
struct State {
    Dispatch original = nullptr;  // set once, before the hook is on
    std::uint8_t action = 0;
    bool pressed = false;
};

State &state() {
    static State instance;
    return instance;
}

// In the place of the game's, once for each press of a control that does an action: a few a second at most.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
void doAction(void *context, std::uint32_t action, std::uint32_t fromPad) {
    State &now = state();
    now.pressed = now.pressed || static_cast<std::uint8_t>(action) == now.action;
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
    now.original(context, action, fromPad);
}

}  // namespace

void hookChangeView() {
    State &now = state();
    if (now.original != nullptr) {
        return;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<ChangeView> view = findChangeView(program);
    if (!view) {
        log::write("the game's Change view was not found in its code; the mod's menu switches first person on foot");
        return;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[view->dispatch]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&doAction), &original);
    if (status == MH_OK) {
        now.action = view->action;  // before the hook is on: the game may call it at once
        now.original = reinterpret_cast<Dispatch>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        now.original = nullptr;
        log::info("the game's Change view could not be hooked ({}); the mod's menu switches first person on foot",
                  MH_StatusToString(status));
        return;
    }
    log::info("the game's Change view switches first person on foot too (action {}, done by the function at {:#x})",
              static_cast<int>(view->action), view->dispatch);
}

bool takeChangeView() {
    return std::exchange(state().pressed, false);
}

}  // namespace dtvr::gamedata
