// cab_entry.cpp - a walker that got into a machine, and is not at its seat.
#include "stereo/cab_entry.h"

namespace dtvr::stereo {

bool CabEntry::update(bool walks, bool inMachine, bool atSeat, double now) {
    // Seconds seated without the game's cab camera: when the game was in its cab view already, that camera came within
    // 8 ms of the game's memory saying the player is seated (headset test of 2026-12-19, at 72 frames a second).
    constexpr double kSurely = 0.1;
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
