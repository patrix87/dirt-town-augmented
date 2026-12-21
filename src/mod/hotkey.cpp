// hotkey.cpp - whether the game's window has the keyboard.
#include "mod/hotkey.h"
#include <windows.h>

namespace dtvr {

bool gameHasKeyboard() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

}  // namespace dtvr
