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

// The size of the game's executable in memory, all of it readable, from its headers.
std::size_t gameImageBytes() {
    const auto *const start = reinterpret_cast<const IMAGE_DOS_HEADER *>(gameImage());
    return reinterpret_cast<const IMAGE_NT_HEADERS *>(gameImage() + start->e_lfanew)->OptionalHeader.SizeOfImage;
}

// A compiler may split a function into pieces with an entry each. The unwind data of the later ones then ends with the
// entry of the one before (Microsoft's "x64 exception handling": chained unwind info).
const RUNTIME_FUNCTION *pieceBefore(const RUNTIME_FUNCTION &piece) {
    constexpr std::size_t kHeaderBytes = 4;  // the flags are in the first byte, the number of codes in the third
    constexpr std::size_t kCodeBytes = 2;
    constexpr unsigned int kFlagsShift = 3;
    constexpr unsigned int kChained = UNW_FLAG_CHAININFO;
    const std::byte *data = gameImage() + piece.UnwindData;
    const auto flags = std::to_integer<unsigned int>(data[0]) >> kFlagsShift;
    if ((flags & kChained) == 0) {
        return nullptr;
    }
    const auto codes = std::to_integer<std::size_t>(data[2]);
    const std::size_t evenCodes = codes + codes % 2;
    return reinterpret_cast<const RUNTIME_FUNCTION *>(data + kHeaderBytes + evenCodes * kCodeBytes);
}

// The table's entry for the function an address in the game's executable is in.
const RUNTIME_FUNCTION *entryFor(const void *address) {
    constexpr int kMostPieces = 32;
    DWORD64 image = 0;
    const RUNTIME_FUNCTION *entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &image, nullptr);
    if (entry == nullptr || image != reinterpret_cast<DWORD64>(gameImage())) {
        return nullptr;
    }
    for (int i = 0; i < kMostPieces; i++) {
        const RUNTIME_FUNCTION *before = pieceBefore(*entry);
        if (before == nullptr) {
            return entry;
        }
        entry = before;
    }
    return nullptr;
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
    if (start == nullptr || start > address) {  // a piece can also be before the function's start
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

bool usesText(const void *address, std::string_view beginning) {
    constexpr std::byte kLoadAddress{0x8D};  // lea, after a byte of prefix: then which register, and the distance
    constexpr std::byte kFromHere{0x05};     // to the text from the next instruction, whatever the register
    constexpr std::byte kAnyRegister{0xC7};
    constexpr std::size_t kBytes = 6;
    const auto *start = static_cast<const std::byte *>(gameFunctionAt(address));
    DWORD64 image = 0;
    const RUNTIME_FUNCTION *piece = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &image, nullptr);
    if (start == nullptr || piece == nullptr || start > address) {
        return false;
    }
    const std::span program(gameImage(), gameImageBytes());
    const std::span code(start, gameImage() + piece->EndAddress);
    for (std::size_t place = 0; place + kBytes <= code.size(); place++) {
        if (code[place] != kLoadAddress || (code[place + 1] & kAnyRegister) != kFromHere) {
            continue;
        }
        std::int32_t distance = 0;
        std::memcpy(&distance, &code[place + 2], sizeof distance);
        const std::ptrdiff_t text = code.data() + place + kBytes + distance - program.data();
        // The bytes can also be part of another instruction: only what lies in the program is read.
        if (text >= 0 && text + std::ssize(beginning) <= std::ssize(program) &&
            std::memcmp(program.data() + text, beginning.data(), beginning.size()) == 0) {
            return true;
        }
    }
    return false;
}

}  // namespace dtvr::stereo
