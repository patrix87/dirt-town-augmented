// input_hiding.cpp - each reading as SDL gives it, or at rest while the menu is open: no motion, no button, no
// modifier, each joystick's axes where they rest. The log says once which of them the game reads while the menu is
// open, to know which matter. The game reads its joysticks this way: 8 axes, 128 buttons and 4 hats of each (its code,
// 2026-12-28).
#include "mod/input_hiding.h"
#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include "mod/log.h"

namespace dtvr {
namespace {

// The readings, in the order of their names for the log.
enum class Reading : std::uint8_t {
    mouse,
    relativeMouse,
    globalMouse,
    modifiers,
    joystickAxis,
    joystickButton,
    joystickHat
};

constexpr std::array<const char *, 7> kNames{
    "SDL_GetMouseState",   "SDL_GetRelativeMouseState", "SDL_GetGlobalMouseState", "SDL_GetModState",
    "SDL_GetJoystickAxis", "SDL_GetJoystickButton",     "SDL_GetJoystickHat"};

struct HookState {
    SdlTable sdl;  // as it was before these hooks
    InputHiding hiding;
    std::array<std::atomic<bool>, kNames.size()> told{};  // the log says the game read it while the menu was open
};

HookState &state() {
    // Never destroyed: the game may call its table until the process is gone.
    static HookState *const instance = std::make_unique<HookState>().release();
    return *instance;
}

// Whether the game must be told the player does nothing now: the menu is open. Logged once for each reading.
bool hidden(Reading reading) {
    HookState &hooks = state();
    if (!hooks.hiding.menuOpen()) {
        return false;
    }
    const auto index = static_cast<std::size_t>(reading);
    if (!hooks.told.at(index).exchange(true)) {
        log::info("menu: the game reads {} while the menu is open; it is told the player does nothing",
                  kNames.at(index));
    }
    return true;
}

// The place stays the cursor's; no button is down.
SDL_MouseButtonFlags SDLCALL mouseState(float *x, float *y) {
    const SDL_MouseButtonFlags buttons = state().sdl.SDL_GetMouseState(x, y);
    return hidden(Reading::mouse) ? 0 : buttons;
}

// No motion, and no button: the motion is used up, so the game does not get it once the menu closes either.
SDL_MouseButtonFlags SDLCALL relativeMouseState(float *x, float *y) {
    const SDL_MouseButtonFlags buttons = state().sdl.SDL_GetRelativeMouseState(x, y);
    if (!hidden(Reading::relativeMouse)) {
        return buttons;
    }
    if (x != nullptr) {
        *x = 0.0f;
    }
    if (y != nullptr) {
        *y = 0.0f;
    }
    return 0;
}

SDL_MouseButtonFlags SDLCALL globalMouseState(float *x, float *y) {
    const SDL_MouseButtonFlags buttons = state().sdl.SDL_GetGlobalMouseState(x, y);
    return hidden(Reading::globalMouse) ? 0 : buttons;
}

SDL_Keymod SDLCALL modState() {
    const SDL_Keymod held = state().sdl.SDL_GetModState();
    return hidden(Reading::modifiers) ? SDL_KMOD_NONE : held;
}

// Where the axis rests, as SDL found it when the joystick was opened: a pedal let go, a wheel straight.
Sint16 SDLCALL joystickAxis(SDL_Joystick *joystick, int axis) {
    const Sint16 value = state().sdl.SDL_GetJoystickAxis(joystick, axis);
    Sint16 rest = 0;
    if (hidden(Reading::joystickAxis) && state().sdl.SDL_GetJoystickAxisInitialState(joystick, axis, &rest)) {
        return rest;
    }
    return value;
}

bool SDLCALL joystickButton(SDL_Joystick *joystick, int button) {
    const bool down = state().sdl.SDL_GetJoystickButton(joystick, button);
    return down && !hidden(Reading::joystickButton) && !state().hiding.hidesButton(joystick, button);
}

Uint8 SDLCALL joystickHat(SDL_Joystick *joystick, int hat) {
    const Uint8 value = state().sdl.SDL_GetJoystickHat(joystick, hat);
    if (value == SDL_HAT_CENTERED || hidden(Reading::joystickHat)) {
        return SDL_HAT_CENTERED;
    }
    return state().hiding.hatForGame(joystick, hat, value);
}

}  // namespace

void installInputHiding(SdlTable &game, const InputHiding &hiding) {
    HookState &hooks = state();
    hooks.sdl = game;
    hooks.hiding = hiding;
    game.SDL_GetMouseState = &mouseState;
    game.SDL_GetRelativeMouseState = &relativeMouseState;
    game.SDL_GetGlobalMouseState = &globalMouseState;
    game.SDL_GetModState = &modState;
    game.SDL_GetJoystickAxis = &joystickAxis;
    game.SDL_GetJoystickButton = &joystickButton;
    game.SDL_GetJoystickHat = &joystickHat;
}

}  // namespace dtvr
