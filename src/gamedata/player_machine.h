// player_machine.h - the name of the machine the player controls, read from the game's world: "large_loader_2",
// "walker" on foot. Known at once and for certain, where the drawing only lets the mod guess.
#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include "gamedata/player_places.h"

namespace dtvr::gamedata {

class PlayerMachine {
  public:
    // Once, before the first frame: finds the places in the game's code. False when they are not found; then read
    // gives nothing.
    bool find();

    // On the render thread, with the world the game's renderer is given. The name, or empty when the player controls
    // nothing (in the menus) or the game's memory does not look as expected (then once in the log, and never again).
    std::string_view read(const void *world);

  private:
    std::string_view readName(const std::byte *machine);
    void giveUp(std::string_view why);

    std::optional<PlayerPlaces> places_;
    const void *world_ = nullptr;      // the world last checked
    const std::byte *text_ = nullptr;  // where the name last read was in the game's memory
    std::size_t size_ = 0;             // and its length, bytes
    std::string name_;
};

}  // namespace dtvr::gamedata
