// aim_work.h - what the game's aim on foot meets, asked for the chain as the game asks it for its spray can.
// The game looks for the ground and rocks along the ray its tools aim along, and only with the spray can in the hand
// for machines and trees too; where the ground is out of reach it gives the ground below the ray's farthest
// point. So the chain, which is used on machines, had its spot on the ground behind or below them. The game's own
// function is asked again for the chain, as it answers for the spray can (docs/game-memory.md, "What the ray meets").
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "gamedata/player_places.h"

namespace dtvr::gamedata {

// x, y, z in the world, metres, and one more number of the game's.
using WorldPoint = std::array<double, 4>;

// What the ray meets within the chain's reach.
struct ChainAim {
    float reachM = 0.0F;              // how far the player reaches with the chain, from the middle of the body
    std::optional<WorldPoint> point;  // nothing: nothing within reach
    bool onObject = false;            // a machine or a tree; not the ground or a rock
};

class AimWork {
  public:
    // The game's: fills the record, whose address it returns, from the ray and the tool in the world.
    using Work = void *(*)(void *record, const void *world);

    AimWork() = default;

    AimWork(const AimWorkPlaces &places, Work work) : places_(places), work_(work) {}

    // Once, before the game plays: finds the function in the game's code. setter: where the function that sets the ray
    // is (findAimSetter). False when it is not found; then the player has no tool and the chain no aim.
    bool find(const Program &program, std::size_t setter);

    bool found() const {
        return places_.has_value();
    }

    // The tool in the player's hand (HandTool in src/common/aim_spot.h).
    std::int32_t toolIn(const void *world) const;

    // What the ray in the world meets for the chain. On the thread the game sets the ray on: for the
    // length of the call the world has the spray can in the hand, and the chain's reach as the spray's; both are put
    // back before it returns. The game's own record of the aim is not touched. Nothing when the chain's reach is not
    // a length. It costs what the game's aim costs with the spray can in the hand, once more.
    std::optional<ChainAim> chainAim(void *world) const;

  private:
    std::optional<AimWorkPlaces> places_;
    Work work_ = nullptr;
};

}  // namespace dtvr::gamedata
