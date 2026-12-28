// chain_entry_test.cpp - preserve other nearby actions and their payloads when filtering seats.
#include "test.h"
#include "gamedata/chain_entry.h"

TEST(chain_keeps_exit_hooks_and_other_actions_in_order) {
    using namespace dtvr::gamedata;
    constexpr std::size_t kKinds = 18;
    constexpr std::size_t kFirstSeat = 8;
    constexpr std::size_t kSeatKinds = 3;
    constexpr std::size_t kKept = kKinds - kSeatKinds;
    std::array<NearbyAction, kKinds> actions{};
    for (std::size_t i = 0; i < actions.size(); ++i) {
        actions[i].fill(static_cast<std::byte>(i));
    }
    const auto before = actions;
    CHECK(filterSeats(actions) == kKept);
    for (std::size_t i = 0; i < kKept; ++i) {
        CHECK(actions[i] == before[i < kFirstSeat ? i : i + kSeatKinds]);
    }
    auto seats = before;
    CHECK(filterSeats(std::span(seats).subspan(kFirstSeat, kSeatKinds)) == 0);
    CHECK(filterSeats({}) == 0);
}

TEST(only_the_local_players_held_winch_hook_blocks_entry) {
    using namespace dtvr::gamedata;
    constexpr std::size_t kMount = 8;
    constexpr std::size_t kEnd = 0x60;
    constexpr std::size_t kHolder = 0x64;
    std::array<TowLine, 2> lines{};
    auto &line = lines.back();
    line.front() = std::byte{2};
    line[kMount] = std::byte{4};
    line[kHolder] = std::byte{1};
    CHECK(holdsWinchHook(lines, 1));
    CHECK(!holdsWinchHook(lines, 0));
    CHECK(!holdsWinchHook({}, 1));
    line[kEnd] = std::byte{2};
    CHECK(!holdsWinchHook(lines, 1));
    line[kEnd] = std::byte{0};
    line[kMount] = std::byte{1};
    CHECK(!holdsWinchHook(lines, 1));
}
