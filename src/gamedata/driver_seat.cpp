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
    // The game loads machines on several threads.
    std::atomic<bool> bounces{true};
    std::atomic<bool> seatLogged{false};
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
    const bool bounces = hooks().bounces.load(std::memory_order_relaxed);
    if (!hooks().seatLogged.exchange(true)) {
        log::info("the driver's seat {}; the game bounces it by {} m", bounces ? "bounces" : "stays still", value);
    }
    return bounces ? value : 0.0f;
}

}  // namespace

void hookDriverSeat(bool bounces) {
    setDriverSeat(bounces);
    if (!replaceReader({kSeatTravel, "seat_hz", "seat_damping"}, &readMachine, hooks().readMachine)) {
        log::write("the game's function that reads its machines was not found; the driver's seat bounces");
    }
}

void setDriverSeat(bool bounces) {
    hooks().bounces.store(bounces, std::memory_order_relaxed);
}

}  // namespace dtvr::gamedata
