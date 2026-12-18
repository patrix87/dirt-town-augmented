// driver_seat.cpp - a hook on the function the game reads its machines' data with.
#include "gamedata/driver_seat.h"
#include <atomic>
#include <string_view>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Reads a value of a machine by its name. Signature found by dirttown-vr-mod.
using MachineReader = float (*)(void *table, const char *name, float valueWhenMissing);

constexpr std::string_view kSeatTravel = "seat_travel";  // metres

struct Hooks {
    MachineReader readMachine = nullptr;
    std::atomic<bool> seatLogged{false};  // the game loads machines on several threads
};

Hooks &hooks() {
    static Hooks instance;
    return instance;
}

float readMachine(void *table, const char *name, float valueWhenMissing) {
    const MachineReader original = hooks().readMachine;
    if (original == nullptr) {
        return valueWhenMissing;  // cannot be: it is set before the hook is on
    }
    const float value = original(table, name, valueWhenMissing);
    if (name == nullptr || name != kSeatTravel) {
        return value;
    }
    if (!hooks().seatLogged.exchange(true)) {
        log::info("the driver's seat stays still; the game bounces it by {} m", value);
    }
    return 0.0f;
}

}  // namespace

void holdDriverSeat() {
    if (!replaceReader({kSeatTravel, "seat_hz", "seat_damping"}, &readMachine, hooks().readMachine)) {
        log::write("the game's function that reads its machines was not found; the driver's seat bounces");
    }
}

}  // namespace dtvr::gamedata
