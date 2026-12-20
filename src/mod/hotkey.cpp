// hotkey.cpp - the mod's keys from SDL's keyboard state, and whether the game's window has the keyboard.
#include "mod/hotkey.h"
#include <utility>
#include <windows.h>

namespace dtvr {

bool gameHasKeyboard() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

bool Hotkey::down(const bool *keys) const {
    return keys != nullptr && keys[key_];
}

bool Hotkey::pressed(const bool *keys) {
    const bool isDown = down(keys);
    return !std::exchange(held_, isDown) && isDown;
}

}  // namespace dtvr
