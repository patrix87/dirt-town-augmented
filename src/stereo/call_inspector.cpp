// call_inspector.cpp - MinHook hooks that count the calls of game functions and look at their fourth argument.
#include "stereo/call_inspector.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <windows.h>
#include <MinHook.h>
#include "mod/log.h"
#include "stereo/game_camera.h"

extern "C" {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables): call_thunks.asm jumps through this table
void *dtvr_inspect_trampolines[dtvr::stereo::kMostInspected] = {};
void dtvr_inspect_thunk_0();
void dtvr_inspect_thunk_1();
void dtvr_inspect_thunk_2();
void dtvr_inspect_thunk_3();
void dtvr_inspect_thunk_4();
void dtvr_inspect_thunk_5();
void dtvr_inspect_call(std::uint64_t slot, std::uint64_t fourthArgument);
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
    std::atomic<std::uint32_t> withCamera{0};
};

std::array<Slot, kMostInspected> &slots() {
    static std::array<Slot, kMostInspected> instance;
    return instance;
}

// Whether the value is the address of a camera. It can be anything, so the memory is read with a function that fails
// instead of crashing.
bool isCamera(std::uint64_t value) {
    GameCamera camera;
    SIZE_T copied = 0;
    return value % sizeof(void *) == 0 &&
           // NOLINTNEXTLINE(performance-no-int-to-ptr): an argument register of unknown type
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(value), &camera, kGameCameraBytes,
                             &copied) != 0 &&
           copied == kGameCameraBytes && plausible(camera);
}

}  // namespace

bool startInspecting(std::span<void *const> functions) {
    bool any = false;
    for (std::size_t i = 0; i < std::min(functions.size(), kMostInspected); i++) {
        Slot &slot = slots().at(i);
        slot.calls = 0;
        slot.withCamera = 0;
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

CallCount inspected(std::size_t index) {
    const Slot &slot = slots().at(index);
    return {.calls = slot.calls, .withCamera = slot.withCamera};
}

void stopInspecting() {
    for (Slot &slot : slots()) {
        if (slot.function != nullptr) {
            MH_RemoveHook(slot.function);
            slot.function = nullptr;
        }
    }
}

}  // namespace dtvr::stereo

// From call_thunks.asm, at each call of an inspected function, before it runs.
extern "C" void dtvr_inspect_call(std::uint64_t slot, std::uint64_t fourthArgument) {
    dtvr::stereo::Slot &inspected = dtvr::stereo::slots().at(slot);
    inspected.calls++;
    if (dtvr::stereo::isCamera(fourthArgument)) {
        inspected.withCamera++;
    }
}
