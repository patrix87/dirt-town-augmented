// joystick_reader.cpp - which joysticks are open, and which of their buttons are down.
#include "joysticks/joystick_reader.h"
#include <algorithm>
#include <cstddef>
#include <utility>

namespace dtvr {
namespace {

// Seconds after a joystick is opened, or all of them start to be read, in which what is down is taken for a switch that
// stays on: SDL has its state from its next update on, a few milliseconds later, and nobody presses a button that soon
// after a click on another.
constexpr double kSettles = 0.15;

}  // namespace

void JoystickReader::start(const JoystickCalls &calls) {
    calls_ = calls;
    devicesChanged();
}

void JoystickReader::stop() {
    devices_.clear();
    down_.clear();
    everything_ = false;
    settledAt_.reset();
    devicesChanged();
}

double JoystickReader::seconds() const {
    return static_cast<double>(calls_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND;
}

void JoystickReader::bind(std::vector<BoundButton> buttons) {
    if (buttons == bound_) {
        return;
    }
    bound_ = std::move(buttons);
    down_.reserve(bound_.size());
    devicesChanged();
}

bool JoystickReader::read(JoystickUse use) {
    down_.clear();
    if (use == JoystickUse::play && bound_.empty()) {
        if (!devices_.empty()) {
            stop();  // the last of the bound buttons was taken away, or a choice has ended
        }
        return false;
    }
    const bool everything = use == JoystickUse::choosing;
    const bool stale = stale_.exchange(false, std::memory_order_relaxed);
    const bool looks = stale || everything != everything_;
    if (looks) {
        look(everything);
    } else if (settledAt_ && seconds() >= *settledAt_) {
        settledAt_.reset();
        for (Device &device : devices_) {
            device.settling = false;
        }
    }
    if (everything) {
        readEverything();
    } else {
        readBound();
    }
    return looks;
}

// The connected joysticks as SDL lists them: those wanted now opened, or kept as they were, and the others closed.
void JoystickReader::look(bool everything) {
    int count = 0;
    const std::unique_ptr<SDL_JoystickID[], decltype(calls_.SDL_free)> ids(calls_.SDL_GetJoysticks(&count),
                                                                           calls_.SDL_free);
    const std::span<const SDL_JoystickID> connected(ids.get(), ids ? static_cast<std::size_t>(count) : 0);
    const bool starts = everything && !everything_;
    everything_ = everything;
    names_.clear();
    std::vector<Device> wanted;
    for (const SDL_JoystickID which : connected) {
        if (calls_.SDL_IsGamepad(which)) {
            continue;
        }
        const JoystickModel model{.vendor = calls_.SDL_GetJoystickVendorForID(which),
                                  .product = calls_.SDL_GetJoystickProductForID(which)};
        const char *const name = calls_.SDL_GetJoystickNameForID(which);
        names_.push_back({.model = model, .name = name != nullptr ? name : ""});
        if (!everything && !isBound(model)) {
            continue;
        }
        const auto known = std::find_if(devices_.begin(), devices_.end(),
                                        [which](const Device &device) { return device.id == which && device.opened; });
        if (known != devices_.end()) {
            known->settling = known->settling || starts;
            wanted.push_back(std::move(*known));
        } else if (std::optional<Device> opened = open(which, model)) {
            wanted.push_back(std::move(*opened));
        }
    }
    devices_ = std::move(wanted);
    // From now, as opening them took its time.
    if (std::any_of(devices_.begin(), devices_.end(), [](const Device &device) { return device.settling; })) {
        settledAt_ = seconds() + kSettles;
    }
}

// Nothing when SDL cannot open it, such as one just unplugged: its buttons are then never down.
std::optional<JoystickReader::Device> JoystickReader::open(SDL_JoystickID which, const JoystickModel &model) const {
    Device device{.id = which,
                  .model = model,
                  .opened = {calls_.SDL_OpenJoystick(which), Closer{.close = calls_.SDL_CloseJoystick}},
                  .buttons = 0,
                  .hats = 0,
                  .settling = true,
                  .latched = {}};
    if (!device.opened) {
        return std::nullopt;
    }
    // -1, when SDL cannot tell, is none.
    device.buttons = std::min(calls_.SDL_GetNumJoystickButtons(device.opened.get()), joystick::kButtons);
    device.hats = std::min(calls_.SDL_GetNumJoystickHats(device.opened.get()), joystick::kHats);
    return device;
}

bool JoystickReader::isBound(const JoystickModel &model) const {
    return std::any_of(bound_.begin(), bound_.end(),
                       [&model](const BoundButton &one) { return one.button.joystick == model; });
}

// One call to SDL, or none for a button this joystick does not have.
bool JoystickReader::isDown(const Device &device, int number) const {
    if (number < joystick::kButtons) {
        return number < device.buttons && calls_.SDL_GetJoystickButton(device.opened.get(), number);
    }
    const int hat = (number - joystick::kButtons) / joystick::kWays;
    const unsigned way = 1U << static_cast<unsigned>((number - joystick::kButtons) % joystick::kWays);
    // Between two directions a hat is both.
    return hat < device.hats && (calls_.SDL_GetJoystickHat(device.opened.get(), hat) & way) != 0;
}

// Whether a button that is down now was pressed, rather than on since before the joystick was read. For each button
// read, down or not, as it notes the one let go.
bool JoystickReader::isPress(Device &device, int number, bool down) {
    const auto bit = static_cast<std::size_t>(number);
    if (!down) {
        device.latched.reset(bit);
        return false;
    }
    if (device.settling) {
        device.latched.set(bit);
    }
    return !device.latched.test(bit);
}

void JoystickReader::readBound() {
    for (const auto &[button, held] : bound_) {
        bool down = false;
        for (Device &device : devices_) {
            if (button.joystick == device.model) {
                const bool downHere = isDown(device, button.number);
                down = (isPress(device, button.number, downHere) || (held && downHere)) || down;
            }
        }
        if (down) {
            down_.push_back(button);
        }
    }
}

void JoystickReader::readEverything() {
    for (Device &device : devices_) {
        const auto readRun = [&](int first, int count) {
            for (int number = first; number < first + count; number++) {
                if (isPress(device, number, isDown(device, number))) {
                    down_.push_back({.number = number, .joystick = device.model});
                }
            }
        };
        readRun(0, device.buttons);
        readRun(joystick::kButtons, device.hats * joystick::kWays);
    }
}

std::optional<JoystickModel> JoystickReader::modelOf(const SDL_Joystick *opened) const {
    for (const Device &device : devices_) {
        if (device.opened.get() == opened) {
            return device.model;
        }
    }
    return std::nullopt;
}

std::optional<JoystickModel> JoystickReader::modelOf(SDL_JoystickID which) const {
    for (const Device &device : devices_) {
        if (device.id == which) {
            return device.model;
        }
    }
    return std::nullopt;
}

}  // namespace dtvr
