// key_press.cpp - the key goes through Windows, so the game gets it however it reads its keys.
#include "mod/key_press.h"
#include <windows.h>
#include "mod/hotkey.h"

namespace dtvr {
namespace {

void send(int key, bool down) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(key);
    input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC));
    input.ki.dwFlags = down ? 0U : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof input);
}

}  // namespace

void KeyPress::press(int key, double now) {
    if (key_ || !gameHasKeyboard()) {
        return;
    }
    send(key, true);
    key_ = key;
    since_ = now;
}

void KeyPress::update(double now) {
    constexpr double kHeld = 0.08;  // seconds
    if (key_ && now - since_ > kHeld) {
        send(*key_, false);
        key_.reset();
    }
}

}  // namespace dtvr
