// nearby_actions.h - what the game offers a player to do with the things near them: the one it shows, and that Use
// does. In each step of its world the game makes a list of them with one function, `list *f(list *, const world *)`,
// and another of its functions says whether the player has the tow chain or a winch's hook in hand
// (docs/game-memory.md, "The actions nearby"). Pure code: finding the two in the game's program, and the list without
// the vehicles.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include "gamedata/code_search.h"

namespace dtvr::gamedata {

// One of them, the same in builds 27535554 and 27700264: its kind in the first byte, then what it is about.
constexpr std::size_t kNearbyActionBytes = 24;
using NearbyAction = std::array<std::byte, kNearbyActionBytes>;

// The kinds that put the player into a vehicle, or say that it is locked, by the game's own names for them. Getting out
// is a kind of its own ("exit", 1).
constexpr std::array kVehicleKinds{std::byte{8}, std::byte{9}, std::byte{10}};  // "enter", "board", "locked"

// The list, as the function that makes it hands it over.
struct NearbyList {
    NearbyAction *actions = nullptr;
    std::size_t count = 0;
    std::size_t capacity = 0;  // actions there is room for
};

constexpr std::size_t kMostNearby = 1024;  // more than there can be within a player's reach: that is no list

// The list's actions; none where it cannot be a list, so that nothing in it is read or changed.
inline std::span<NearbyAction> actionsOf(const NearbyList &list) {
    if (list.actions == nullptr || list.count > list.capacity || list.count > kMostNearby) {
        return {};
    }
    return {list.actions, list.count};
}

inline bool isOfVehicle(const NearbyAction &action) {
    return std::ranges::find(kVehicleKinds, action.front()) != kVehicleKinds.end();
}

inline bool offersVehicle(const NearbyList &list) {
    return std::ranges::any_of(actionsOf(list), isOfVehicle);
}

// Takes the vehicles out; the others stay as they are, in their order. The list keeps its memory, which is the game's.
inline void leaveOutVehicles(NearbyList &list) {
    const std::span<NearbyAction> actions = actionsOf(list);
    if (!actions.empty()) {
        list.count = actions.size() - std::ranges::remove_if(actions, isOfVehicle).size();
    }
}

// As bytes from the program's start.
struct NearbyPlaces {
    std::size_t maker = 0;    // the function that makes the list
    std::size_t carries = 0;  // `bool f(const world *)`: the player has the chain, or a winch's hook, in hand
};

// The first by its one call, right before the game puts the new list in the old one's place (build 27535554: 0x124e200,
// called at 0x1250468; build 27700264: 0x1132c00, at 0x1135d02); the second by its beginning, which compares the tool
// in hand with the chain's number, and by what it asks of a winch's line after that (0xe19030; 0xd0da10). Nothing when
// one of them is not found as expected.
std::optional<NearbyPlaces> findNearbyActions(const Program &program);

}  // namespace dtvr::gamedata
