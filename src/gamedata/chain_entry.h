// chain_entry.h - which nearby actions to offer with a chain or winch hook on foot.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include "common/aim_spot.h"

namespace dtvr::gamedata {

// Build 27535554, the Use dispatcher and its action names (docs/game-memory.md).
constexpr std::size_t kActionBytes = 24;
using NearbyAction = std::array<std::byte, kActionBytes>;

// The winch is the fixed end of the line. The other end can be held by any player.
constexpr std::size_t kLineBytes = 0x420;
using TowLine = std::array<std::byte, kLineBytes>;

inline bool holdsWinchHook(std::span<const TowLine> lines, std::int32_t player) {
    constexpr std::size_t kMount = 8;
    constexpr std::size_t kFreeEnd = 0x60;
    constexpr std::size_t kHolder = 0x64;
    constexpr std::byte kMachine{2};
    constexpr std::byte kWinch{4};
    constexpr std::byte kHand{0};
    for (const TowLine &line : lines) {
        if (line.front() == kMachine && line[kMount] == kWinch && line[kFreeEnd] == kHand) {
            std::int32_t holder = 0;
            std::memcpy(&holder, line.data() + kHolder, sizeof holder);
            if (holder == player && player >= 0) {
                return true;
            }
        }
    }
    return false;
}

inline bool isSeat(const NearbyAction &action) {
    constexpr std::byte kEnter{8};
    constexpr std::byte kBoard{9};
    constexpr std::byte kLocked{10};
    const auto kind = action.front();
    return kind == kEnter || kind == kBoard || kind == kLocked;
}

inline std::size_t filterSeats(std::span<NearbyAction> actions) {
    std::size_t kept = 0;
    for (const NearbyAction &action : actions) {
        if (!isSeat(action)) {
            if (&action != &actions[kept]) {
                actions[kept] = action;
            }
            ++kept;
        }
    }
    return kept;
}

// Render thread, at startup and when the setting or play mode changes.
void blockChainEntry(bool enabled);

}  // namespace dtvr::gamedata
