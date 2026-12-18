// hotkey.cpp - asking Windows for the key, so the game does not have to pass it on.
#include "mod/hotkey.h"
#include <utility>
#include <windows.h>

namespace dtvr {

bool gameHasKeyboard() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

bool Hotkey::down() const {
    constexpr unsigned int kDown = 0x8000;
    return (static_cast<unsigned int>(GetAsyncKeyState(key_)) & kDown) != 0 && gameHasKeyboard();
}

bool Hotkey::pressed() {
    const bool isDown = down();
    return !std::exchange(held_, isDown) && isDown;
}

}  // namespace dtvr
