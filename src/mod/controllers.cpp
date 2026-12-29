// controllers.cpp - the gamepad's and the joysticks' buttons together, as the player's combos have them.
#include "mod/controllers.h"
#include <optional>
#include "common/mod_input.h"
#include "mod/log.h"

namespace dtvr {

void Controllers::start(const SdlTable &sdl, const ModKeys &keys) {
    sdl_ = sdl;
    joysticks_.start({.SDL_GetJoysticks = sdl.SDL_GetJoysticks,
                      .SDL_free = sdl.SDL_free,
                      .SDL_IsGamepad = sdl.SDL_IsGamepad,
                      .SDL_GetJoystickVendorForID = sdl.SDL_GetJoystickVendorForID,
                      .SDL_GetJoystickProductForID = sdl.SDL_GetJoystickProductForID,
                      .SDL_GetJoystickNameForID = sdl.SDL_GetJoystickNameForID,
                      .SDL_OpenJoystick = sdl.SDL_OpenJoystick,
                      .SDL_CloseJoystick = sdl.SDL_CloseJoystick,
                      .SDL_GetNumJoystickButtons = sdl.SDL_GetNumJoystickButtons,
                      .SDL_GetNumJoystickHats = sdl.SDL_GetNumJoystickHats,
                      .SDL_GetJoystickButton = sdl.SDL_GetJoystickButton,
                      .SDL_GetJoystickHat = sdl.SDL_GetJoystickHat,
                      .SDL_GetTicksNS = sdl.SDL_GetTicksNS});
    setKeys(keys);
}

void Controllers::stop() {
    joysticks_.stop();
}

void Controllers::setKeys(const ModKeys &keys) {
    keys_ = keys;
    padButtons_ = padButtonsUsed(keys);
    hiddenPadButtons_ = padButtonsToHide(keys);
    joysticks_.bind(joystickButtonsUsed(keys));
    hidesJoysticks_ = hidesJoystickButtons(keys);
}

ControllersDown Controllers::read(JoystickUse use) {
    if (joysticks_.read(use)) {
        log::info("controllers: {} joystick(s) connected beside the gamepads, {} of them open for the mod",
                  joysticks_.names().size(), joysticks_.openCount());
    }
    return {.gamepad = pad_.down(sdl_, padButtons_), .joysticks = joysticks_.down()};
}

ControllersDown Controllers::forMenu() const {
    constexpr std::uint32_t kEveryButton = (1U << static_cast<unsigned>(pad::kButtons)) - 1U;
    return {.gamepad = pad_.down(sdl_, kEveryButton), .joysticks = joysticks_.down()};
}

bool Controllers::hidesPadButton(SDL_Gamepad *gamepad, SDL_GamepadButton button) {
    pad_.seen(sdl_, gamepad);
    return hidesPadPress(pad_.id(), button);
}

// At once for a button that no combo has with a held one, as the game reads every button in each frame; and for a
// gamepad the game does not play with.
bool Controllers::hidesPadPress(SDL_JoystickID which, int button) const {
    return (hiddenPadButtons_ & mod_input::bit(button)) != 0 && which == pad_.id() &&
           hides({.number = button, .joystick = {}});
}

// The joystick's own buttons, and the held one's, as the mod read them in its last frame: a held one is down long
// before the other is pressed.
bool Controllers::hides(const ControllerButton &button) const {
    return hiddenFromGame(keys_, button, {.gamepad = pad_.down(sdl_, padButtons_), .joysticks = joysticks_.down()});
}

bool Controllers::hidesJoystickButton(const SDL_Joystick *asked, int button) const {
    const std::optional<JoystickModel> model = hidesJoysticks_ ? joysticks_.modelOf(asked) : std::nullopt;
    return model && hides({.number = button, .joystick = model});
}

bool Controllers::hidesJoystickPress(SDL_JoystickID which, int button) const {
    const std::optional<JoystickModel> model = hidesJoysticks_ ? joysticks_.modelOf(which) : std::nullopt;
    return model && hides({.number = button, .joystick = model});
}

std::uint8_t Controllers::hatForGame(const SDL_Joystick *asked, int hat, std::uint8_t value) const {
    const std::optional<JoystickModel> model =
        hidesJoysticks_ && value != SDL_HAT_CENTERED ? joysticks_.modelOf(asked) : std::nullopt;
    if (!model) {
        return value;
    }
    unsigned shown = value;
    for (int way = 0; way < joystick::kWays; way++) {
        const unsigned bit = 1U << static_cast<unsigned>(way);
        if ((shown & bit) != 0 && hides({.number = joystick::hatNumber(hat, way), .joystick = model})) {
            shown &= ~bit;
        }
    }
    return static_cast<std::uint8_t>(shown);
}

}  // namespace dtvr
