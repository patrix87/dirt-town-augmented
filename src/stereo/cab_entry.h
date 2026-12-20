// cab_entry.h - when to ask the game for the cab view: once, after the player got into a machine and the view is
// behind it. The cab view is where the seat is found.
#pragma once
#include <optional>

namespace dtvr::stereo {

class CabEntry {
  public:
    // For each frame: whether the player's walker is there, whether the player is in a machine, whether the view is at
    // its seat, and whether the game shows its cab view, when its memory tells it. now: seconds. Whether to change the
    // view now.
    bool update(bool walks, bool inMachine, bool atSeat, std::optional<bool> cabShown, double now);

  private:
    std::optional<double> walkedAt_;  // last; nothing once the view was changed, or the player got into the cab view
    std::optional<double> machineSince_;
};

}  // namespace dtvr::stereo
