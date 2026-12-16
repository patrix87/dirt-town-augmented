// hook_test.cpp - MinHook on a function like the game's, with an AVX instruction right after the bytes it moves.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <windows.h>
#include <MinHook.h>

namespace {

using Function = int (*)(int);

int addTen(int value) {
    constexpr int kTen = 10;
    return value + kTen;
}

template <class... Values>
constexpr auto bytes(Values... values) {
    return std::array{static_cast<std::byte>(values)...};
}

}  // namespace

TEST(functions_with_avx_can_be_hooked) {
    constexpr auto kCode = bytes(0x56,                    // push rsi
                                 0x53,                    // push rbx
                                 0x48, 0x83, 0xEC, 0x48,  // sub rsp, 0x48: six bytes so far, enough for the jump
                                 0xC5, 0xC8, 0x57, 0xF6,  // vxorps xmm6, xmm6, xmm6
                                 0x8D, 0x41, 0x01,        // lea eax, [rcx + 1]
                                 0x48, 0x83, 0xC4, 0x48,  // add rsp, 0x48
                                 0x5B, 0x5E, 0xC3);       // pop rbx; pop rsi; ret
    constexpr std::size_t kPage = 4096;
    auto *memory =
        static_cast<std::byte *>(VirtualAlloc(nullptr, kPage, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(memory != nullptr);
    if (memory == nullptr) {
        return;
    }
    std::ranges::copy(kCode, memory);
    const auto function = reinterpret_cast<Function>(memory);
    void *original = nullptr;
    CHECK(MH_Initialize() == MH_OK);
    CHECK(MH_CreateHook(memory, reinterpret_cast<void *>(&addTen), &original) == MH_OK);
    CHECK(MH_EnableHook(memory) == MH_OK);
    CHECK(function(1) == 11);
    CHECK(original != nullptr && reinterpret_cast<Function>(original)(1) == 2);  // through the trampoline
    MH_Uninitialize();
    VirtualFree(memory, 0, MEM_RELEASE);
}
