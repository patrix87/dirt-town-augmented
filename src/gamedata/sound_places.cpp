// sound_places.cpp - finding the game's function that updates its sound, and the play screen's call of it.
#include "gamedata/sound_places.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace dtvr::gamedata {
namespace {

// mov dword [rsp + ..], 20.0; vmovdqu [rsp + ..], ymm0, twice; vmovss xmm0, [r + 0x20], the camera's yaw.
constexpr std::array<unsigned, 35> kYawRead{
    0xC7, 0x84, 0x24, kAny, kAny, kAny, kAny, 0x00, 0x00, 0xA0, 0x41, 0xC5, 0xFE, 0x7F, 0x84, 0x24, kAny,
    kAny, kAny, kAny, 0xC5, 0xFE, 0x7F, 0x84, 0x24, kAny, kAny, kAny, kAny, 0xC4, 0xC1, 0x7A, 0x10, open(0x45, kLast),
    0x20};
constexpr std::size_t kYawRegisterAt = 33;

// vmovss xmm0, [r + 0x2c], its roll, and [r + 0x24], its pitch, through the same register: within so many bytes after.
constexpr std::array<unsigned, 6> kRollRead{0xC4, 0xC1, 0x7A, 0x10, 0x45, 0x2C};
constexpr std::array<unsigned, 6> kPitchRead{0xC4, 0xC1, 0x7A, 0x10, 0x45, 0x24};
constexpr std::size_t kRegisterAt = 4;
constexpr std::size_t kAnglesWithin = 0x80;

// The function's beginning, at most so many bytes before: push r15; mov eax, how much of the stack it takes; push r14;
// push r13; push r12; push rbp; push rdi; push rsi; push rbx; call, which makes sure of so much stack.
constexpr std::array<unsigned, 18> kBegins{0x41, 0x57, 0xB8, kAny, kAny, kAny, kAny, 0x41, 0x56,
                                           0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0xE8};
constexpr std::size_t kMostBeginning = 0x180;

// mov r, r8: the third argument kept in the register the angles are read through, one of r8 to r15.
constexpr std::array<unsigned, 3> kCameraKept{0x4D, 0x89, 0xC0};

// mov r8, [rsp + ..], within so many bytes before the play screen's call.
constexpr std::array<unsigned, 4> kFromFrame{0x4C, 0x8B, 0x84, 0x24};
constexpr std::size_t kArgumentsWithin = 0x20;
constexpr std::byte kCall{0xE8};
constexpr std::size_t kCallBytes = 5;  // with the distance

// The pattern with this register in one of its bytes.
template <std::size_t kBytes>
std::array<unsigned, kBytes> through(std::array<unsigned, kBytes> pattern, std::size_t place, unsigned reg) {
    pattern.at(place) = (pattern.at(place) & ~kLast) | reg;
    return pattern;
}

// The function whose code reads the yaw at this place.
std::optional<std::size_t> functionThatReads(const Program &program, std::size_t place) {
    const unsigned reg = std::to_integer<unsigned>(program.bytes[place + kYawRegisterAt]) & kLast;
    const std::size_t from = place + kYawRead.size();
    const std::size_t end = std::min(from + kAnglesWithin, program.bytes.size());
    if (!firstMatch(program.bytes, from, end, through(kRollRead, kRegisterAt, reg)) ||
        !firstMatch(program.bytes, from, end, through(kPitchRead, kRegisterAt, reg))) {
        return std::nullopt;
    }
    const std::size_t farthest = place > kMostBeginning ? place - kMostBeginning : 0;
    for (std::size_t at = place; at > farthest; --at) {
        const std::size_t begin = at - 1;
        if (isCode(program, begin, kBegins.size()) && matches(program.bytes, begin, kBegins)) {
            const bool kept = firstMatch(program.bytes, begin, place, through(kCameraKept, 2, reg)).has_value();
            return kept ? std::optional(begin) : std::nullopt;
        }
    }
    return std::nullopt;
}

// Where the one call of the function whose camera comes from the caller's stack frame returns to.
std::optional<std::size_t> returnOfPlay(const Program &program, std::size_t function) {
    std::optional<std::size_t> found;
    int count = 0;
    eachPlace(program, kCall, kCallBytes, [&](std::size_t place) {
        if (reachedFrom(program, place + 1) == function && place >= kArgumentsWithin &&
            firstMatch(program.bytes, place - kArgumentsWithin, place, kFromFrame)) {
            found = place + kCallBytes;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

}  // namespace

std::optional<SoundPlaces> findSoundPlaces(const Program &program) {
    const std::optional<std::size_t> read = onlyMatch(program, kYawRead);
    const std::optional<std::size_t> function = read ? functionThatReads(program, *read) : std::nullopt;
    const std::optional<std::size_t> playReturn = function ? returnOfPlay(program, *function) : std::nullopt;
    if (!playReturn) {
        return std::nullopt;
    }
    return SoundPlaces{.function = *function, .playReturn = *playReturn};
}

}  // namespace dtvr::gamedata
