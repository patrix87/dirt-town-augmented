// What the game offers a player to do nearby (src/gamedata/nearby_actions.h): finding the function that makes the list
// and the one that says whether the chain or a winch's hook is in hand, in code as both builds have it, and the list
// without the vehicles.
#include "test.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <optional>
#include <span>
#include <vector>
#include "gamedata/nearby_actions.h"

using dtvr::gamedata::findNearbyActions;
using dtvr::gamedata::NearbyAction;
using dtvr::gamedata::NearbyList;
using dtvr::gamedata::NearbyPlaces;

namespace {

using Code = std::vector<unsigned char>;

constexpr std::size_t kMakerAt = 0x40;
// The kinds of the vehicles, by the game's numbers: getting in, boarding, and the word that one is locked.
constexpr int kEnter = 8;
constexpr int kBoard = 9;
constexpr int kLocked = 10;
constexpr std::array<unsigned char, 15> kLongFunction{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                                      0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec};
// The call of it (builds 27535554, 0x1250463, and 27700264, 0x1135cfd), its distance left out; the old list given back;
// and the new one taken from the stack.
constexpr std::array<unsigned char, 10> kCall{0x48, 0x8d, 0x4c, 0x24, 0x40, 0xe8, 0x00, 0x00, 0x00, 0x00};
constexpr std::array<unsigned char, 12> kGivenBack{0x48, 0x8b, 0x8b, 0x98, 0x13, 0x01,
                                                   0x00, 0xe8, 0xf7, 0xa4, 0xaa, 0x00};
constexpr std::array<unsigned char, 8> kGivenBackBeta{0x48, 0x8b, 0x0b, 0xe8, 0x51, 0xef, 0x9e, 0x00};
constexpr std::array<unsigned char, 20> kTaken{0x48, 0x8b, 0x44, 0x24, 0x40, 0xc5, 0xfa, 0x6f, 0x44, 0x24,
                                               0x48, 0x31, 0xc9, 0x48, 0x89, 0x83, 0x98, 0x13, 0x01, 0x00};
constexpr std::array<unsigned char, 16> kTakenBeta{0x48, 0x8b, 0x44, 0x24, 0x40, 0xc5, 0xfa, 0x6f,
                                                   0x44, 0x24, 0x48, 0x31, 0xc9, 0x48, 0x89, 0x03};
// The function about the chain (0xe19030; 0xd0da10): its beginning, and what it asks of a line, 0x74 bytes on, where
// its ret is, and after.
constexpr std::array<unsigned char, 14> kCarries{0xb8, 0x01, 0x00, 0x00, 0x00, 0x83, 0xb9,
                                                 0x88, 0x0a, 0x00, 0x00, 0x03, 0x74, 0x74};
constexpr std::array<unsigned char, 14> kCarriesBeta{0xb8, 0x01, 0x00, 0x00, 0x00, 0x83, 0xb9,
                                                     0x20, 0x08, 0x00, 0x00, 0x03, 0x74, 0x74};
constexpr std::size_t kReturnsAfter = 0x74;
constexpr std::array<unsigned char, 5> kReturns{0xc3, 0x80, 0x78, 0x08, 0x04};
constexpr std::array<unsigned char, 4> kHeld{0x80, 0x7a, 0x60, 0x00};

void add(Code &code, std::span<const unsigned char> piece) {
    code.insert(code.end(), piece.begin(), piece.end());
}

// The game's code of one build, and where the function about the chain is in it.
struct Game {
    Code code;
    std::size_t carries = 0;
};

Game gameCode(std::span<const unsigned char> givenBack, std::span<const unsigned char> taken,
              std::span<const unsigned char> carries) {
    Game game{.code = Code(kMakerAt)};
    Code &code = game.code;
    add(code, kLongFunction);
    code.resize(code.size() + kMakerAt);
    const auto end = static_cast<std::uint32_t>(code.size() + kCall.size());
    add(code, kCall);
    const std::uint32_t distance = static_cast<std::uint32_t>(kMakerAt) - end;  // the 32 bits wrap
    std::memcpy(&code[end - sizeof distance], &distance, sizeof distance);
    add(code, givenBack);
    add(code, taken);
    code.resize(code.size() + kMakerAt);
    game.carries = code.size();
    add(code, carries);
    code.resize(code.size() + kReturnsAfter);
    add(code, kReturns);
    add(code, kHeld);
    return game;
}

std::optional<NearbyPlaces> placesIn(const Code &code, bool isCode = true) {
    std::vector<std::byte> bytes;
    std::ranges::transform(code, std::back_inserter(bytes), [](unsigned char value) { return std::byte{value}; });
    return findNearbyActions({.bytes = bytes, .sections = {{.begin = 0, .size = bytes.size(), .code = isCode}}});
}

// An action of this kind, with something to tell it from another by.
NearbyAction action(int kind, int about) {
    NearbyAction made{};
    made.fill(static_cast<std::byte>(about));
    made.front() = static_cast<std::byte>(kind);
    return made;
}

}  // namespace

TEST(the_list_of_what_is_near_is_found_in_both_builds) {
    for (const Game &game :
         {gameCode(kGivenBack, kTaken, kCarries), gameCode(kGivenBackBeta, kTakenBeta, kCarriesBeta)}) {
        const auto found = placesIn(game.code);
        CHECK(found && found->maker == kMakerAt && found->carries == game.carries);
        CHECK(!placesIn(game.code, false));  // not in code
        Code twice = game.code;
        add(twice, kTaken);
        CHECK(!placesIn(twice));  // which one?
        Code other = game.code;
        other[kMakerAt] = 0;  // the call goes to something else
        CHECK(!placesIn(other));
    }
}

TEST(the_question_about_the_chain_must_be_the_games) {
    const Game game = gameCode(kGivenBack, kTaken, kCarries);
    const std::size_t returns = game.carries + kCarries.size() + kReturnsAfter;
    // Its ret, the winch and the hand: without any of them it is another function.
    for (const std::size_t place : {returns, returns + kReturns.size() - 1, returns + kReturns.size() + 2}) {
        Code changed = game.code;
        changed[place] = 1;
        CHECK(!placesIn(changed));
    }
}

TEST(vehicles_are_left_out_and_the_rest_stays_in_its_order) {
    constexpr int kKinds = 18;  // the game's, 0 to 17
    std::vector<NearbyAction> actions;
    std::vector<NearbyAction> without;
    for (int kind = 0; kind < kKinds; kind++) {
        actions.push_back(action(kind, kind));
        if (kind < kEnter || kind > kLocked) {
            without.push_back(actions.back());
        }
    }
    actions.push_back(action(1, kKinds));  // getting out, after the vehicles too
    without.push_back(actions.back());
    NearbyList list{.actions = actions.data(), .count = actions.size(), .capacity = actions.size()};
    CHECK(offersVehicle(list));
    leaveOutVehicles(list);
    CHECK(list.actions == actions.data() && list.capacity == actions.size());  // the game's memory
    CHECK(std::ranges::equal(std::span(list.actions, list.count), without));
    CHECK(!offersVehicle(list));
    leaveOutVehicles(list);
    CHECK(list.count == without.size());
}

TEST(only_vehicles_nearby_leave_an_empty_list) {
    std::array<NearbyAction, 3> actions{action(kEnter, 1), action(kLocked, 2), action(kBoard, 3)};
    NearbyList list{.actions = actions.data(), .count = actions.size(), .capacity = actions.size()};
    leaveOutVehicles(list);
    CHECK(list.count == 0 && list.actions == actions.data());
}

TEST(what_cannot_be_a_list_is_left_alone) {
    std::array<NearbyAction, 2> actions{action(kEnter, 1), action(kEnter, 2)};
    constexpr std::size_t kTooMany = dtvr::gamedata::kMostNearby + 1;
    for (NearbyList list : {NearbyList{}, NearbyList{.actions = nullptr, .count = 1, .capacity = 1},
                            NearbyList{.actions = actions.data(), .count = 2, .capacity = 1},
                            NearbyList{.actions = actions.data(), .count = kTooMany, .capacity = kTooMany}}) {
        const std::size_t count = list.count;
        CHECK(!offersVehicle(list));
        leaveOutVehicles(list);
        CHECK(list.count == count);
    }
    CHECK(actions[0] == action(kEnter, 1));
}
