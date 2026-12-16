// game_code.cpp - the game's function table, which Windows uses to unwind its stack, and its call instructions.
#include "stereo/game_code.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <windows.h>

namespace dtvr::stereo {
namespace {

const std::byte *gameImage() {
    return reinterpret_cast<const std::byte *>(GetModuleHandleW(nullptr));
}

// The table's entry for an address in the game's executable.
const RUNTIME_FUNCTION *entryFor(const void *address) {
    DWORD64 image = 0;
    const RUNTIME_FUNCTION *entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &image, nullptr);
    return image == reinterpret_cast<DWORD64>(gameImage()) ? entry : nullptr;
}

}  // namespace

void *gameFunctionAt(const void *address) {
    const RUNTIME_FUNCTION *entry = entryFor(address);
    return entry == nullptr ? nullptr : const_cast<std::byte *>(gameImage() + entry->BeginAddress);
}

std::ptrdiff_t gameOffset(const void *function) {
    return static_cast<const std::byte *>(function) - gameImage();
}

std::vector<void *> callsBefore(const void *address) {
    constexpr std::byte kCall{0xE8};  // call, with the distance to the function from the next instruction
    constexpr std::ptrdiff_t kCallBytes = 5;
    std::vector<void *> called;
    const auto *start = static_cast<const std::byte *>(gameFunctionAt(address));
    if (start == nullptr) {
        return called;
    }
    const std::span code(start, static_cast<const std::byte *>(address));
    for (std::ptrdiff_t place = std::ssize(code) - 2 * kCallBytes; place >= 0; place--) {  // not the call that returns
        const std::span instruction = code.subspan(static_cast<std::size_t>(place), kCallBytes);
        if (instruction.front() != kCall) {
            continue;
        }
        std::int32_t distance = 0;
        std::memcpy(&distance, &instruction[1], sizeof distance);
        const std::byte *target = instruction.data() + kCallBytes + distance;
        // The byte can also be part of another instruction: only the start of a function counts.
        void *function = gameFunctionAt(target);
        if (function == target && std::ranges::find(called, function) == called.end()) {
            called.push_back(function);
        }
    }
    return called;
}

}  // namespace dtvr::stereo
