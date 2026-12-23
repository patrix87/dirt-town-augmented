// menu_input.h - the player's input while the mod's settings menu is open: what the game still gets, and the pointer
// the menu draws. Pure code, for the mod and the tests.
#pragma once
#include <algorithm>
#include <cstdint>

namespace dtvr::menu_input {

// SDL's events, as far as the menu is concerned.
enum class Input : std::uint8_t {
    keyDown,
    keyUp,
    text,  // typed text, from the key presses
    mouseMotion,
    mouseButtonDown,
    mouseButtonUp,
    mouseWheel,
    padButtonDown,
    padButtonUp,
    padAxis,
    joystickButtonDown,  // the joystick's, a wheel's or pedals', which SDL also tells as a gamepad's
    joystickButtonUp,
    joystickMotion,  // its axes, hats and balls
    other,           // not the player's: quitting, the window, devices coming and going, the clipboard
};

// Whether the game still gets this while the menu is open: what lets go, so that nothing the player held when it
// opened stays held in the game, and all that is not the player's input.
constexpr bool gameKeeps(Input input) {
    switch (input) {
        case Input::keyUp:
        case Input::mouseButtonUp:
        case Input::padButtonUp:
        case Input::joystickButtonUp:
        case Input::other:
            return true;
        case Input::keyDown:
        case Input::text:
        case Input::mouseMotion:
        case Input::mouseButtonDown:
        case Input::mouseWheel:
        case Input::padButtonDown:
        case Input::padAxis:
        case Input::joystickButtonDown:
        case Input::joystickMotion:
            break;
    }
    return false;
}

// Where the player points in the menu's picture, pixels from its top left corner.
struct Pointer {
    double x = 0.0;
    double y = 0.0;
};

// The menu's own pointer while the game holds the mouse, hiding Windows' cursor and reading only its motion: moved by
// the mouse's motion (pixels of the menu), within the picture of so many pixels.
constexpr Pointer moved(const Pointer &pointer, double right, double down, double width, double height) {
    return {.x = std::clamp(pointer.x + right, 0.0, std::max(width - 1.0, 0.0)),
            .y = std::clamp(pointer.y + down, 0.0, std::max(height - 1.0, 0.0))};
}

// Where Windows' cursor is over the menu, while the game shows it: from its place in the window (SDL's points), with
// so many of the window's pixels to a point, and the menu's top left corner in the window's pixels.
constexpr Pointer under(double x, double y, double density, double left, double top) {
    return {.x = x * density - left, .y = y * density - top};
}

}  // namespace dtvr::menu_input
