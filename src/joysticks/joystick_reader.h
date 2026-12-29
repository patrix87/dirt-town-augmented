// joystick_reader.h - the buttons and hats of joysticks (flight sticks, wheels, button boxes, pads SDL does not know as
// gamepads), for the mod in play and for the player's choice of buttons in the launcher and the mod's menu. A joystick
// that SDL also calls a gamepad is left out, so that one press is never two buttons. Through whichever of SDL's
// functions its owner has: the mod's are SDL's own, below its hooks.
#pragma once
#include <atomic>
#include <bitset>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include "common/controller_button.h"

namespace dtvr {

// The functions of SDL it calls, under their names in SDL.
struct JoystickCalls {
    decltype(&::SDL_GetJoysticks) SDL_GetJoysticks = nullptr;
    decltype(&::SDL_free) SDL_free = nullptr;
    decltype(&::SDL_IsGamepad) SDL_IsGamepad = nullptr;
    decltype(&::SDL_GetJoystickVendorForID) SDL_GetJoystickVendorForID = nullptr;
    decltype(&::SDL_GetJoystickProductForID) SDL_GetJoystickProductForID = nullptr;
    decltype(&::SDL_GetJoystickNameForID) SDL_GetJoystickNameForID = nullptr;
    decltype(&::SDL_OpenJoystick) SDL_OpenJoystick = nullptr;
    decltype(&::SDL_CloseJoystick) SDL_CloseJoystick = nullptr;
    decltype(&::SDL_GetNumJoystickButtons) SDL_GetNumJoystickButtons = nullptr;
    decltype(&::SDL_GetNumJoystickHats) SDL_GetNumJoystickHats = nullptr;
    decltype(&::SDL_GetJoystickButton) SDL_GetJoystickButton = nullptr;
    decltype(&::SDL_GetJoystickHat) SDL_GetJoystickHat = nullptr;
    decltype(&::SDL_GetTicksNS) SDL_GetTicksNS = nullptr;
};

// What the joysticks are read for.
enum class JoystickUse : std::uint8_t {
    play,      // the bound buttons only: with none, no call to SDL at all
    shown,     // the same, and the connected joysticks' names, for the settings' tabs
    choosing,  // every button of every joystick, while the player chooses one
};

// All on one thread but devicesChanged(): in the mod the game's render thread, in the launcher its only one.
class JoystickReader {
  public:
    // Nothing is opened before the first read().
    void start(const JoystickCalls &calls);

    // Closes them all, while SDL still runs.
    void stop();

    // The buttons to read in play, as the player has them now: only these buttons' models are held open.
    void bind(std::vector<BoundButton> buttons);

    // SDL says that a joystick came or went: they are looked at again at the next read. From any thread.
    void devicesChanged() {
        stale_.store(true, std::memory_order_relaxed);
    }

    // Once a frame. Whether it looked at the connected joysticks anew: only after a change of them, of
    // the bound buttons or of the use, as SDL makes a list of them; opening one takes SDL some 50 ms (two VKB sticks,
    // 2026-12-28), but nothing where the game has it open already, as SDL then counts one more use of it.
    bool read(JoystickUse use);

    // The buttons that were down at the last read(). One that was down already as its joystick was opened, or as the
    // player started choosing, counts once it has been let go: a switch that stays on is no press. In play, a combo's
    // held one counts as it is (BoundButton).
    std::span<const ControllerButton> down() const {
        return down_;
    }

    // The joysticks connected when last looked at.
    const std::vector<JoystickName> &names() const {
        return names_;
    }

    // How many of them are open.
    std::size_t openCount() const {
        return devices_.size();
    }

    // The model of one that is open here, by SDL's pointer to it, the same for everyone who opened it, or by its id;
    // nothing for any other. No call to SDL.
    std::optional<JoystickModel> modelOf(const SDL_Joystick *opened) const;
    std::optional<JoystickModel> modelOf(SDL_JoystickID which) const;

  private:
    struct Closer {
        decltype(&::SDL_CloseJoystick) close = nullptr;

        void operator()(SDL_Joystick *opened) const {
            close(opened);
        }
    };

    struct Device {
        SDL_JoystickID id = 0;
        JoystickModel model;
        std::unique_ptr<SDL_Joystick, Closer> opened;
        int buttons = 0;
        int hats = 0;
        bool settling = true;                     // what is down now counts once it has been let go
        std::bitset<joystick::kNumbers> latched;  // what was down then and has not been let go
    };

    double seconds() const;
    void look(bool everything);
    std::optional<Device> open(SDL_JoystickID which, const JoystickModel &model) const;
    bool isBound(const JoystickModel &model) const;
    bool isDown(const Device &device, int number) const;
    static bool isPress(Device &device, int number, bool down);
    void readBound();
    void readEverything();

    JoystickCalls calls_;
    std::vector<BoundButton> bound_;
    std::vector<Device> devices_;  // the open ones
    std::vector<ControllerButton> down_;
    std::vector<JoystickName> names_;
    std::optional<double> settledAt_;  // seconds; none: no joystick is settling
    bool everything_ = false;          // all of them are open, for the player's choice
    std::atomic<bool> stale_ = true;
};

}  // namespace dtvr
