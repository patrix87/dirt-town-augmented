// view_record.h - what the game's own record of its view says: what its camera follows, and how it worked out its
// camera behind the player in this frame (docs/game-memory.md, "The camera behind the player"). Portable, so the tests
// run it on Linux too: PlayerMachine reads the bytes.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include "common/chase_math.h"
#include "gamedata/player_places.h"

namespace dtvr::gamedata {

// What the game's camera follows, as the record has it.
enum class Followed : std::uint8_t {
    machine = 1,
    ride = 2,  // the dirt bike or the snowmobile, with the player on it
    walker = 3,
};

struct ViewNow {
    Followed followed = Followed::walker;
    std::int32_t machine = -1;  // which one, in the game's machine list; the walker is one too
    ChaseView chase;            // of the last frame the game drew from behind the player: not checked
};

// Nothing when the record follows nothing the mod knows, as before a site is loaded.
std::optional<ViewNow> viewIn(std::span<const std::byte, ViewRecord::kBytes> record);

}  // namespace dtvr::gamedata
