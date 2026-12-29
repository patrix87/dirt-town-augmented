// nearby_actions.cpp - finding the game's function that lists what a player can do nearby, and the one about the chain.
#include "gamedata/nearby_actions.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace dtvr::gamedata {
namespace {

// The new list taken from the stack: mov rax, [rsp + 0x40]; vmovdqu xmm0, [rsp + 0x48]; xor ecx, ecx; mov [..], rax.
constexpr std::array<unsigned, 15> kListTaken{0x48, 0x8B, 0x44, 0x24, 0x40, 0xC5, 0xFA, 0x6F,
                                              0x44, 0x24, 0x48, 0x31, 0xC9, 0x48, 0x89};
// Within so many bytes before it, the call that made it there: lea rcx, [rsp + 0x40]; call; mov .., the old list.
constexpr std::array<unsigned, 12> kListMade{0x48, 0x8D, 0x4C, 0x24, 0x40, 0xE8, kAny, kAny, kAny, kAny, 0x48, 0x8B};
constexpr std::size_t kMakerAt = 6;  // the call's distance
constexpr std::size_t kMadeWithin = 0x20;

// mov eax, 1; cmp dword [rcx + the tool], 3, the chain; je, a short way to the ret.
constexpr std::array<unsigned, 14> kChainInHand{0xB8, 0x01, 0x00, 0x00, 0x00, 0x83, 0xB9,
                                                kAny, kAny, kAny, kAny, 0x03, 0x74, kAny};
constexpr std::size_t kReturnAt = 13;  // the je's distance, one byte
constexpr std::byte kReturn{0xC3};
// Of a line, within so many bytes after: cmp byte [r + 8], 4, it is a winch's; cmp byte [r + 0x60], 0, its other end is
// in a hand.
constexpr std::array<unsigned, 4> kIsWinch{0x80, open(0x78, kLast), 0x08, 0x04};
constexpr std::array<unsigned, 4> kIsHeld{0x80, open(0x78, kLast), 0x60, 0x00};
constexpr std::size_t kLinesWithin = 0x180;

std::optional<std::size_t> findMaker(const Program &program) {
    const std::optional<std::size_t> taken = onlyMatch(program, kListTaken);
    if (!taken || *taken < kMadeWithin) {
        return std::nullopt;
    }
    const std::optional<std::size_t> made = firstMatch(program.bytes, *taken - kMadeWithin, *taken, kListMade);
    const std::size_t maker = made ? reachedFrom(program, *made + kMakerAt) : 0;
    return made && isLongFunction(program, maker) ? std::optional(maker) : std::nullopt;
}

std::optional<std::size_t> findCarries(const Program &program) {
    const std::optional<std::size_t> function = onlyMatch(program, kChainInHand);
    if (!function) {
        return std::nullopt;
    }
    const std::size_t from = *function + kChainInHand.size();
    const std::size_t returns = from + std::to_integer<std::size_t>(program.bytes[*function + kReturnAt]);
    const std::size_t end = std::min(from + kLinesWithin, program.bytes.size());
    const bool whole = isCode(program, returns, 1) && program.bytes[returns] == kReturn &&
                       firstMatch(program.bytes, from, end, kIsWinch) && firstMatch(program.bytes, from, end, kIsHeld);
    return whole ? function : std::nullopt;
}

}  // namespace

std::optional<NearbyPlaces> findNearbyActions(const Program &program) {
    const std::optional<std::size_t> maker = findMaker(program);
    const std::optional<std::size_t> carries = maker ? findCarries(program) : std::nullopt;
    if (!carries) {
        return std::nullopt;
    }
    return NearbyPlaces{.maker = *maker, .carries = *carries};
}

}  // namespace dtvr::gamedata
