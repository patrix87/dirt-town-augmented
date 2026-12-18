// cab_entry.cpp - a walker that got into a machine, and is not at its seat.
#include "stereo/cab_entry.h"

namespace dtvr::stereo {

bool CabEntry::update(bool walks, bool inMachine, bool atSeat, double now) {
    // Seconds in the machine without the seat: the seat is found in a frame or two when the game is in the cab view.
    constexpr double kSurely = 0.6;
    if (walks) {
        walkedAt_ = now;
    }
    if (atSeat) {
        walkedAt_.reset();
    }
    if (!inMachine) {
        machineSince_.reset();
        return false;
    }
    if (!machineSince_) {
        machineSince_ = now;
    }
    if (!walkedAt_ || now - *machineSince_ < kSurely) {
        return false;
    }
    walkedAt_.reset();
    return true;
}

}  // namespace dtvr::stereo
