// player_machine.h - the name of the machine the player controls, read from the game's world: "large_loader_2",
// "walker" on foot. Known at once and for certain, where the drawing only lets the mod guess.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "gamedata/player_places.h"
#include "gamedata/view_record.h"

namespace dtvr::gamedata {

class PlayerMachine {
  public:
    // Once, before the first frame: finds the places in the game's code, and says in the log what was not found; then
    // read gives nothing, or no view.
    void find();

    // On the render thread, with the world the game's renderer is given. The name, or empty when the player controls
    // nothing (in the menus) or the game's memory does not look as expected (then once in the log, and never again).
    std::string_view read(const void *world);

    // Whether read can tell the name: false when the places were not found or the memory was not as expected.
    bool isKnown() const {
        return places_.has_value();
    }

    // After a read that gave a name: which one that is, in the game's machine list, as ViewNow::machine.
    std::int32_t index() const {
        return index_;
    }

    // After read: whether the game shows its cab view of the player's machine, or its chase view; nothing when that is
    // not known, on foot, or when the game's memory did not look as expected (then once in the log).
    std::optional<bool> cabView() const {
        return cabView_;
    }

    // On the render thread, with the same world: what the game's record of its view says. Nothing when it was not
    // found, cannot be read or follows nothing. One copy of 720 bytes, a microsecond.
    std::optional<ViewNow> viewNow(const void *world) const;

    // After read, in a machine: asks the game for its cab view as its key does, by setting its record of the view. The
    // same world as read's. False when that cannot be done here; then the key has to be pressed.
    bool showCab(void *world);

  private:
    std::string_view readName(const std::byte *machine);
    void readView(const std::byte *world, std::int32_t index);
    void giveUp(std::string_view why);

    std::optional<PlayerPlaces> places_;
    std::optional<std::size_t> view_;    // the game's view, in the world
    std::optional<std::size_t> record_;  // the game's own record of it, in the world
    std::int32_t index_ = -1;            // the player's machine, last read
    std::optional<bool> cabView_;
    std::optional<bool> lastCab_;         // the view last logged
    const void *world_ = nullptr;         // the world last checked
    const std::byte *slot_ = nullptr;     // the machine list's slot last checked
    const std::byte *machine_ = nullptr;  // the machine last checked
    const std::byte *text_ = nullptr;     // where the name last read was in the game's memory
    std::size_t size_ = 0;                // and its length, bytes
    std::string name_;
};

}  // namespace dtvr::gamedata
