// player_places.cpp - finding the game's check whether the player walks, and the places it reads.
#include "gamedata/player_places.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace dtvr::gamedata {
namespace {

constexpr int kAny = -1;  // a byte that differs between builds

// cmp dword ptr [rcx + controls], 2; je second  (build 27366926: 83 B9 F0 54 01 00 02 74 0B)
constexpr std::array<int, 9> kFirst{0x83, 0xB9, kAny, kAny, kAny, kAny, 0x02, 0x74, kAny};
constexpr std::size_t kControlsAt = 2;
constexpr std::size_t kJumpAt = 8;  // the jump's distance, from the end of kFirst

// second: mov eax, [rcx + index]; test eax, eax; js out; mov r8, [rcx + machines]; mov rdx, [rcx + machines + 8]
constexpr std::array<int, 24> kSecond{0x8B, 0x81, kAny, kAny, kAny, kAny, 0x85, 0xC0, 0x78, kAny, 0x4C, 0x8B,
                                      0x81, kAny, kAny, kAny, kAny, 0x48, 0x8B, 0x91, kAny, kAny, kAny, kAny};
constexpr std::size_t kIndexAt = 2;
constexpr std::size_t kFirstMachineAt = 13;
constexpr std::size_t kEndMachineAt = 20;
constexpr std::size_t kPointerBytes = 8;

constexpr std::size_t kLongestName = 63;

bool matches(std::span<const std::byte> bytes, std::size_t place, std::span<const int> pattern) {
    if (place + pattern.size() > bytes.size()) {
        return false;
    }
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != kAny && std::to_integer<int>(bytes[place + i]) != pattern[i]) {
            return false;
        }
    }
    return true;
}

std::uint32_t number(std::span<const std::byte> bytes, std::size_t place) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < sizeof value; ++i) {
        value |= std::to_integer<std::uint32_t>(bytes[place + i]) << (8U * i);
    }
    return value;
}

// The places, when the check begins at this byte of a section.
std::optional<PlayerPlaces> placesAt(std::span<const std::byte> code, std::size_t place) {
    if (!matches(code, place, kFirst)) {
        return std::nullopt;
    }
    const std::size_t second = place + kFirst.size() + std::to_integer<std::size_t>(code[place + kJumpAt]);
    if (!matches(code, second, kSecond)) {
        return std::nullopt;
    }
    const std::uint32_t machines = number(code, second + kFirstMachineAt);
    if (number(code, second + kEndMachineAt) != machines + kPointerBytes) {
        return std::nullopt;
    }
    return PlayerPlaces{
        .controls = number(code, place + kControlsAt), .index = number(code, second + kIndexAt), .machines = machines};
}

// mov r32, [r64 + view]; sub that r32, 1; js  (build 27366926: 8B 96 00 55 01 00 83 EA 01 0F 88)
constexpr unsigned kLoad = 0x8B;
constexpr unsigned kModMask = 0xC0;
constexpr unsigned kBaseAndPlace = 0x80;  // ModRM mod 10: a base register and a 32-bit place
constexpr unsigned kRegisterMask = 7;
constexpr unsigned kRegisterShift = 3;
constexpr unsigned kIndexByte = 4;             // r/m 100: an index byte follows, another shape
constexpr unsigned kSubtractImmediate = 0xE8;  // 83 /5 on a register: sub r32, imm8
constexpr std::array<int, 5> kTakeOneJump{0x83, kAny, 0x01, 0x0F, 0x88};
constexpr std::size_t kViewPlaceAt = 2;
constexpr std::size_t kTakeOneAt = 6;
constexpr std::size_t kSubtractedAt = 7;
constexpr std::size_t kViewLength = kTakeOneAt + kTakeOneJump.size();

// The view's place, when the load of it begins at this byte of a section.
std::optional<std::size_t> viewAt(std::span<const std::byte> code, std::size_t place, std::size_t controls) {
    const auto modrm = std::to_integer<unsigned>(code[place + 1]);
    if (std::to_integer<unsigned>(code[place]) != kLoad || (modrm & kModMask) != kBaseAndPlace ||
        (modrm & kRegisterMask) == kIndexByte || !matches(code, place + kTakeOneAt, kTakeOneJump)) {
        return std::nullopt;
    }
    const unsigned loaded = (modrm >> kRegisterShift) & kRegisterMask;
    if (std::to_integer<unsigned>(code[place + kSubtractedAt]) != (kSubtractImmediate | loaded)) {
        return std::nullopt;
    }
    const std::size_t view = number(code, place + kViewPlaceAt);
    return view > controls && view <= controls + kMostViewAfterControls ? std::optional(view) : std::nullopt;
}

}  // namespace

std::optional<PlayerPlaces> findPlayerPlaces(const Program &program) {
    std::optional<PlayerPlaces> found;
    int count = 0;
    for (const Section &section : program.sections) {
        if (!section.code || section.begin + section.size > program.bytes.size()) {
            continue;
        }
        const std::span<const std::byte> code = program.bytes.subspan(section.begin, section.size);
        for (std::size_t place = 0; place + kFirst.size() <= code.size(); ++place) {
            if (const std::optional<PlayerPlaces> places = placesAt(code, place)) {
                found = places;
                ++count;
            }
        }
    }
    return count == 1 ? found : std::nullopt;
}

std::optional<std::size_t> findViewPlace(const Program &program, std::size_t controls) {
    std::optional<std::size_t> found;
    for (const Section &section : program.sections) {
        if (!section.code || section.begin + section.size > program.bytes.size()) {
            continue;
        }
        const std::span<const std::byte> code = program.bytes.subspan(section.begin, section.size);
        for (std::size_t place = 0; place + kViewLength <= code.size(); ++place) {
            const std::optional<std::size_t> view = viewAt(code, place, controls);
            if (view && found && *found != *view) {
                return std::nullopt;
            }
            found = view ? view : found;
        }
    }
    return found;
}

std::string_view machineClass(std::string_view name) {
    const std::size_t cut = name.find_last_of('_');
    if (cut == std::string_view::npos || cut + 1 == name.size()) {
        return name;
    }
    const std::string_view digits = name.substr(cut + 1);
    const bool allDigits = digits.find_first_not_of("0123456789") == std::string_view::npos;
    return allDigits ? name.substr(0, cut) : name;
}

bool looksLikeName(std::string_view name) {
    if (name.empty() || name.size() > kLongestName) {
        return false;
    }
    return name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string_view::npos;
}

}  // namespace dtvr::gamedata
