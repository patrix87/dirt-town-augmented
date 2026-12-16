// call_inspector.cpp - MinHook hooks that count the calls of game functions and look at their arguments.
#include "stereo/call_inspector.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <utility>
#include <windows.h>
#include <MinHook.h>
#include "mod/log.h"
#include "stereo/game_code.h"

extern "C" {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): call_thunks.asm jumps through this table
void *dtvr_inspect_trampolines[dtvr::stereo::kMostInspected] = {};
void dtvr_inspect_thunk_0();
void dtvr_inspect_thunk_1();
void dtvr_inspect_thunk_2();
void dtvr_inspect_thunk_3();
void dtvr_inspect_thunk_4();
void dtvr_inspect_thunk_5();
void dtvr_inspect_call(std::uint64_t slot, const dtvr::stereo::Arguments *arguments);
}

namespace dtvr::stereo {
namespace {

using Thunk = void (*)();
constexpr std::array<Thunk, kMostInspected> kThunks = {dtvr_inspect_thunk_0, dtvr_inspect_thunk_1,
                                                       dtvr_inspect_thunk_2, dtvr_inspect_thunk_3,
                                                       dtvr_inspect_thunk_4, dtvr_inspect_thunk_5};

struct Slot {
    void *function = nullptr;
    std::atomic<std::uint32_t> calls{0};  // the game may call the functions from several threads
    std::atomic<std::uint32_t> matching{0};
};

struct Inspection {
    std::array<Slot, kMostInspected> slots;
    ArgumentTest test;  // set while no function is hooked
};

Inspection &inspection() {
    static Inspection instance;
    return instance;
}

}  // namespace

bool startInspecting(std::span<void *const> functions, ArgumentTest test) {
    inspection().test = std::move(test);
    bool any = false;
    for (std::size_t i = 0; i < std::min(functions.size(), kMostInspected); i++) {
        Slot &slot = inspection().slots.at(i);
        slot.calls = 0;
        slot.matching = 0;
        const MH_STATUS status =
            MH_CreateHook(functions[i], reinterpret_cast<void *>(kThunks.at(i)), &dtvr_inspect_trampolines[i]);
        if (status == MH_OK && MH_EnableHook(functions[i]) == MH_OK) {
            slot.function = functions[i];
            any = true;
        } else {
            log::info("stereo: candidate {} could not be hooked ({})", i, MH_StatusToString(status));
        }
    }
    return any;
}

void stopInspecting() {
    for (Slot &slot : inspection().slots) {
        if (slot.function != nullptr) {
            MH_RemoveHook(slot.function);
            slot.function = nullptr;
        }
    }
}

std::vector<std::size_t> matchingFunctions(std::span<void *const> functions, std::uint32_t frames) {
    constexpr std::uint32_t kMostCallsPerFrame = 4;  // once, or twice with a preview; what runs per object is more
    constexpr std::uint32_t kLeastMatching = 95;     // percent of the calls
    constexpr std::uint32_t kPercent = 100;
    std::vector<std::size_t> places;
    for (std::size_t i = 0; i < std::min(functions.size(), kMostInspected); i++) {
        const Slot &slot = inspection().slots.at(i);
        const std::uint32_t calls = slot.calls;
        const std::uint32_t matching = slot.matching;
        log::info("stereo: game+0x{:x}: {} calls in {} frames, {} with the right arguments", gameOffset(functions[i]),
                  calls, frames, matching);
        if (calls != 0 && calls <= frames * kMostCallsPerFrame && matching * kPercent >= calls * kLeastMatching) {
            places.push_back(i);
        }
    }
    return places;
}

}  // namespace dtvr::stereo

// From call_thunks.asm, at each call of an inspected function, before it runs.
extern "C" void dtvr_inspect_call(std::uint64_t slot, const dtvr::stereo::Arguments *arguments) {
    dtvr::stereo::Inspection &inspection = dtvr::stereo::inspection();
    dtvr::stereo::Slot &inspected = inspection.slots.at(slot);
    inspected.calls++;
    if (inspection.test(*arguments)) {
        inspected.matching++;
    }
}
