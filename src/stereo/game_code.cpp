// game_code.cpp - the game's function table, which Windows uses to unwind its stack, and its call instructions.
#include "stereo/game_code.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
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

// The parts of the game's executable that hold its program.
std::vector<std::span<const std::byte>> programCode() {
    const auto *const start = reinterpret_cast<const IMAGE_DOS_HEADER *>(gameImage());
    const auto *const headers = reinterpret_cast<const IMAGE_NT_HEADERS *>(gameImage() + start->e_lfanew);
    std::vector<std::span<const std::byte>> parts;
    for (const IMAGE_SECTION_HEADER &section :
         std::span(IMAGE_FIRST_SECTION(headers), headers->FileHeader.NumberOfSections)) {
        if ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            parts.emplace_back(gameImage() + section.VirtualAddress, section.Misc.VirtualSize);
        }
    }
    return parts;
}

constexpr std::byte kCall{0xE8};  // call, with the distance to the function from the next instruction
constexpr std::ptrdiff_t kCallBytes = 5;

// What a call instruction at this place calls. The byte can also be part of another instruction: then anything.
const std::byte *calledAt(const std::byte *place) {
    std::int32_t distance = 0;
    std::memcpy(&distance, place + 1, sizeof distance);
    return place + kCallBytes + distance;
}

// The game function called directly last before this call, in the function the call is in; nullptr when there is none.
void *callBefore(const std::byte *call) {
    const auto *start = static_cast<const std::byte *>(gameFunctionAt(call));
    if (start == nullptr || start > call) {  // a piece can also be before the function's start
        return nullptr;
    }
    for (const std::byte *place = call - kCallBytes; place >= start; place--) {
        if (*place != kCall) {
            continue;
        }
        const std::byte *target = calledAt(place);
        void *function = gameFunctionAt(target);  // only the start of one counts
        if (function != nullptr && function == target) {
            return function;
        }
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

std::vector<void *> callsBefore(const void *function) {
    struct Before {
        void *function = nullptr;
        int places = 0;
    };

    std::vector<Before> found;
    for (const std::span<const std::byte> code : programCode()) {
        const std::byte *const end = code.data() + code.size();
        for (const std::byte *place = code.data(); end - place >= kCallBytes; place++) {
            place = std::find(place, end - kCallBytes + 1, kCall);
            if (end - place < kCallBytes || calledAt(place) != function) {
                continue;
            }
            void *before = callBefore(place);
            if (before == nullptr) {
                continue;
            }
            const auto known = std::ranges::find(found, before, &Before::function);
            if (known == found.end()) {
                found.push_back({.function = before, .places = 1});
            } else {
                known->places++;
            }
        }
    }
    std::ranges::stable_sort(found, std::ranges::greater{}, &Before::places);
    std::vector<void *> functions;
    std::ranges::transform(found, std::back_inserter(functions), &Before::function);
    return functions;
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
