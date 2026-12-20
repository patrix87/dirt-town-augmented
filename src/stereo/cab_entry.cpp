// cab_entry.cpp - a walker that got into a machine, and is not at its seat.
#include "stereo/cab_entry.h"
#include <optional>

namespace dtvr::stereo {

bool CabEntry::update(bool walks, bool inMachine, bool atSeat, std::optional<bool> cabShown, double now) {
    // Seconds seated without the game's cab camera, when the game's memory does not tell the view: when the game was in
    // its cab view already, that camera came within 8 ms of the game's memory saying the player is seated (headset test
    // of 2026-12-19, at 72 frames a second). When it tells it, the game shows the cab view it remembers in the first
    // frame seated, and its chase view otherwise (headset test of 2026-12-19, nine machines).
    constexpr double kSurely = 0.1;
    if (walks) {
        walkedAt_ = now;
    }
    if (atSeat || cabShown.value_or(false)) {
        walkedAt_.reset();
    }
    if (!inMachine) {
        machineSince_.reset();
        return false;
    }
    if (!machineSince_) {
        machineSince_ = now;
    }
    const bool sure = cabShown.has_value() || now - *machineSince_ >= kSurely;
    if (!walkedAt_ || !sure) {
        return false;
    }
    walkedAt_.reset();
    return true;
}

}  // namespace dtvr::stereo
