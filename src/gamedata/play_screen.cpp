// play_screen.cpp - finding the play screen's stack frame among the callers of the game's renderer, and reading it.
#include "gamedata/play_screen.h"
#include <atomic>
#include <cstdint>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/caller_frame.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {

namespace {

// Windows x64, build 27535554. The play screen, action byte and source flag. The callers ignore the result.
using Dispatch = void (*)(void *, std::uint32_t, std::uint32_t);

struct ViewActions {
    Dispatch original = nullptr;
    std::uint8_t camera = 0;
    std::atomic<bool> pending{false};
};

ViewActions &actions() {
    static ViewActions state;
    return state;
}

// Game input thread. The game has already resolved the binding and the press, including controller layers.
// NOLINTNEXTLINE(misc-const-correctness): the game owns and changes the play screen
void dispatchAction(void *screen, std::uint32_t action, std::uint32_t source) {
    ViewActions &state = actions();
    if (static_cast<std::uint8_t>(action) == state.camera) {
        state.pending.store(true);
    }
    if (state.original != nullptr) {
        state.original(screen, action, source);
    }
}

void hookChangeView() {
    ViewActions &state = actions();
    state.pending.store(false);
    if (state.original != nullptr) {
        return;
    }
    const Program program = gameProgram();
    const auto view = findChangeView(program);
    if (!view) {
        log::write("Change View action unavailable; use First Person View in the mod menu");
        return;
    }
    auto *function = const_cast<std::byte *>(&program.bytes[view->dispatch]);
    void *original = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(&dispatchAction), &original);
    if (status == MH_OK) {
        state.camera = view->action;
        state.original = reinterpret_cast<Dispatch>(original);
        status = MH_EnableHook(function);
    }
    if (status != MH_OK) {
        state.original = nullptr;
        log::info("Change View hook failed ({}); use First Person View in the mod menu", MH_StatusToString(status));
        return;
    }
    log::info("Change View: player.camera action {} at {:#x}", static_cast<int>(view->action), view->dispatch);
}

}  // namespace

bool takeChangeView() {
    auto &pending = actions().pending;
    return pending.load() && pending.exchange(false);
}

void PlayScreen::find() {
    hookChangeView();
    constexpr std::string_view kNotFound = "the game's action wheel was not found in its code; the mouse and the stick "
                                           "look around while it is open";
    places_ = findActionWheel(gameProgram());
    if (!places_) {
        log::write(kNotFound);
        return;
    }
    // The function that code is in, from the table Windows unwinds the stack with.
    const auto *image = reinterpret_cast<const std::byte *>(GetModuleHandleW(nullptr));
    DWORD64 found = 0;
    const RUNTIME_FUNCTION *function =
        RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(image + places_->code), &found, nullptr);
    if (function == nullptr || found != reinterpret_cast<DWORD64>(image)) {
        log::write(kNotFound);
        places_.reset();
        return;
    }
    begin_ = image + function->BeginAddress;
    end_ = image + function->EndAddress;
    log::info("the game's action wheel is at {:#x} in the stack frame of its play screen, {:#x} to {:#x}",
              places_->wheel, function->BeginAddress, function->EndAddress);
}

bool PlayScreen::wheelOpen(const void *world, const void *stack) {
    if (!places_) {
        return false;
    }
    if (!looked_ || world != world_ || stack != stack_) {
        look(world, stack, places_->wheel);
    }
    if (wheel_ == nullptr) {
        return false;
    }
    const auto open = std::to_integer<unsigned>(*wheel_);
    if (open > 1) {
        log::info("the game's action wheel is not as the mod expects ({}); the mouse and the stick look around while "
                  "it is open",
                  open);
        places_.reset();
        return false;
    }
    return open == 1;
}

// The wheel's byte for this call of the renderer and those like it: in the play screen's frame, when the play screen
// is among the callers.
void PlayScreen::look(const void *world, const void *stack, std::size_t wheelAt) {
    const bool wasFound = wheel_ != nullptr;
    const bool first = !looked_;
    looked_ = true;
    world_ = world;
    stack_ = stack;
    const std::byte *frame = callerFrame(begin_, end_);
    ULONG_PTR low = 0;
    ULONG_PTR high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    // The frame is on this thread's stack; so must the byte be.
    const bool inStack = frame != nullptr && reinterpret_cast<ULONG_PTR>(frame) + wheelAt < high;
    wheel_ = inStack ? frame + wheelAt : nullptr;
    // A line when the player gets to a site or leaves it; not without end, should the callers change in each frame.
    constexpr int kMostLines = 40;
    if (lines_ >= kMostLines || (wheel_ == nullptr && !wasFound && !first)) {
        return;
    }
    ++lines_;
    if (wheel_ != nullptr) {
        log::info("the game's play screen calls its renderer, its stack frame at {:#x}; the action wheel is read there",
                  reinterpret_cast<std::uintptr_t>(frame));
    } else {
        log::write("the game's play screen is not among the callers of its renderer (a menu); no action wheel");
    }
}

}  // namespace dtvr::gamedata
