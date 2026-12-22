// caller_frame_test.cpp - finding the stack frame of a caller, as the mod finds the game's play screen from its hook
// on the game's renderer.
#include "test.h"
#include <array>
#include <cstddef>
#include <intrin.h>
#include <windows.h>
#include "gamedata/caller_frame.h"

namespace {

struct Found {
    const std::byte *frame = nullptr;     // what the search gave
    const std::byte *expected = nullptr;  // the caller's stack pointer at its call
    const std::byte *stranger = nullptr;  // what it gave for a place no caller's code is in
    bool readsLocal = false;              // a local variable of the caller was read from the frame found
};

// The code of the function an address is in, from the table Windows unwinds the stack with.
struct Code {
    const std::byte *begin = nullptr;
    const std::byte *end = nullptr;
};

Code codeAround(const void *address) {
    DWORD64 image = 0;
    const RUNTIME_FUNCTION *function = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &image, nullptr);
    if (function == nullptr) {
        return {};
    }
    // NOLINTNEXTLINE(performance-no-int-to-ptr): where Windows says the program is
    const auto *base = reinterpret_cast<const std::byte *>(image);
    return {.begin = base + function->BeginAddress, .end = base + function->EndAddress};
}

// The deepest: asks for the frame of the function two calls up.
__declspec(noinline) void renderer(const Code &screen, Found &found) {
    found.frame = dtvr::gamedata::callerFrame(screen.begin, screen.end);
    static constexpr std::array<std::byte, 16> kNoCode{};  // no function is here: every caller is passed by
    found.stranger = dtvr::gamedata::callerFrame(kNoCode.data(), kNoCode.data() + kNoCode.size());
}

// Between the two, with a frame of its own, as the game's functions between its play screen and its renderer.
__declspec(noinline) void between(const Code &screen, Found &found) {
    constexpr std::size_t kRoom = 200;
    volatile char room[kRoom] = {};
    room[0] = 1;
    renderer(screen, found);
    room[1] = room[0];
}

// Called by the function looked for: the address it returns to is in that function, and that function's stack pointer
// at the call is just above where the address is kept.
__declspec(noinline) void called(Found &found) {
    const Code screen = codeAround(_ReturnAddress());
    found.expected = static_cast<const std::byte *>(_AddressOfReturnAddress()) + sizeof(void *);
    between(screen, found);
}

// Stands for the play screen: a large frame, and a local variable the search must lead to, read from the frame found
// as the game's code reads it: [rsp + place].
__declspec(noinline) Found screen() {
    constexpr std::size_t kLocals = 5000;
    constexpr std::size_t kWheelAt = 4000;
    volatile unsigned char locals[kLocals] = {};
    locals[kWheelAt] = 1;
    Found found;
    called(found);
    const std::ptrdiff_t place = &locals[kWheelAt] - reinterpret_cast<const volatile unsigned char *>(found.expected);
    constexpr std::ptrdiff_t kFrameBytes = 8192;
    found.readsLocal = found.frame != nullptr && place >= 0 && place < kFrameBytes &&
                       std::to_integer<int>(found.frame[place]) == locals[kWheelAt];
    return found;
}

}  // namespace

TEST(a_callers_stack_frame_is_found_by_its_code) {
    const Found found = screen();
    CHECK(found.expected != nullptr);
    CHECK(found.frame == found.expected);
    CHECK(found.readsLocal);
    CHECK(found.stranger == nullptr);  // not among the callers
}
