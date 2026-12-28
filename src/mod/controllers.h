// controllers.h - the player's controllers for the mod's actions: the gamepad the game plays with, and any joystick
// whose buttons the player gave to one; and which of their presses the game must not see. All on the game's render
// thread, which reads them too (src/mod/sdl_hooks.cpp), but devicesChanged().
#pragma once
#include <cstdint>
#include <vector>
#include "common/controller_button.h"
#include "common/keys.h"
#include "joysticks/joystick_reader.h"
#include "mod/pad_buttons.h"
#include "mod/sdl_table.h"

namespace dtvr {

class Controllers {
  public:
    // With SDL's own functions, without any hooks, which hide the player's input from the game.
    void start(const SdlTable &sdl, const ModKeys &keys);
    void stop();

    // The player changed the actions' buttons.
    void setKeys(const ModKeys &keys);

    // SDL says that a joystick came or went. From any thread.
    void devicesChanged() {
        joysticks_.devicesChanged();
    }

    // The buttons of the player's combos that are down, once a frame. An SDL call for each button and
    // one for the gamepad; none for what has no button of a combo. The joysticks' stand until the next one.
    ControllersDown read(JoystickUse use);

    // For the mod's menu: every button of the gamepad that is down now, and the joysticks' of this frame's read().
    ControllersDown forMenu() const;

    // The joysticks connected when last looked at.
    const std::vector<JoystickName> &joystickNames() const {
        return joysticks_.names();
    }

    // The game reads a button of its gamepad, or of a joystick, by asking for it or by its press: whether to tell it
    // the button is up, as the player presses it with a held one for one of the mod's actions.
    bool hidesPadButton(SDL_Gamepad *gamepad, SDL_GamepadButton button);
    bool hidesPadPress(SDL_JoystickID which, int button) const;
    bool hidesJoystickButton(const SDL_Joystick *asked, int button) const;
    bool hidesJoystickPress(SDL_JoystickID which, int button) const;

    // The same for a hat: its value without the directions the game must not see.
    std::uint8_t hatForGame(const SDL_Joystick *asked, int hat, std::uint8_t value) const;

  private:
    bool hides(const ControllerButton &button) const;

    SdlTable sdl_;
    ModKeys keys_;
    PadButtons pad_;
    JoystickReader joysticks_;
    std::uint32_t padButtons_ = 0;        // the gamepad's of the actions' combos; none: no gamepad is read
    std::uint32_t hiddenPadButtons_ = 0;  // those of them pressed with a held one: the game may see the others
    bool hidesJoysticks_ = false;         // a joystick's button is pressed with a held one for an action
};

}  // namespace dtvr
