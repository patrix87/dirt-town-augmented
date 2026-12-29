// play_screen.cpp - finding the play screen's stack frame among the callers of the game's renderer, and reading it.
#include "gamedata/play_screen.h"
#include <cstdint>
#include <windows.h>
#include "gamedata/caller_frame.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {

void PlayScreen::find() {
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
