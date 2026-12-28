// code_search.h - looking for short pieces of machine code in the game's program: what the searches are made of.
// The compiler picks other registers, and puts other instructions in between, each time the game's code around a piece
// changes (the public build 27535554 and the beta's 27700264 differ mostly so). A piece can therefore leave the bits of
// a register open, and what belongs together is looked for as pieces near each other, not as one long run of bytes.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace dtvr::gamedata {

// A part of the game's program in memory, by its place in the whole.
struct Section {
    std::size_t begin = 0;
    std::size_t size = 0;
    bool code = false;
};

struct Program {
    std::span<const std::byte> bytes;  // readable only where a section is
    std::vector<Section> sections;
};

// A pattern is a list of numbers, one for each byte: the byte itself, open(): a byte with some bits that may differ,
// such as the register in a ModRM or REX byte, or kAny for one that differs between builds: all of its bits may.
constexpr unsigned kWholeByte = 0xFF;
constexpr unsigned kOpenShift = 8;

constexpr unsigned open(unsigned byte, unsigned bits) {
    return byte | (bits << kOpenShift);
}

constexpr unsigned kAny = open(0, kWholeByte);

// The bits of the registers. In a ModRM byte, the middle field and the last one; in a REX byte, the bit that makes the
// last field, the index or the middle field one of r8 to r15.
constexpr unsigned kMiddle = 0x38;
constexpr unsigned kLast = 0x07;
constexpr unsigned kBoth = kMiddle | kLast;
constexpr unsigned kRexLast = 0x01;
constexpr unsigned kRexIndex = 0x02;
constexpr unsigned kRexMiddle = 0x04;
constexpr unsigned kRexBoth = kRexMiddle | kRexLast;

// Whether the pattern is at this place of the bytes.
bool matches(std::span<const std::byte> bytes, std::size_t place, std::span<const unsigned> pattern);

// The 32 bits at this place, the lowest byte first.
std::uint32_t number(std::span<const std::byte> bytes, std::size_t place);

// The first place from begin where the pattern is, whole, before end.
std::optional<std::size_t> firstMatch(std::span<const std::byte> bytes, std::size_t begin, std::size_t end,
                                      std::span<const unsigned> pattern);

// Whether these bytes of the program are in one of its code sections.
bool isCode(const Program &program, std::size_t place, std::size_t length);

// Whether this text, with the zero that ends it, is at this place of the program, in one of its sections.
bool textIsAt(const Program &program, std::size_t place, std::string_view text);

// Where a call goes, or an address loaded points, whose distance is at this place of the program: the distance is from
// the end of its 4 bytes, and counts both ways.
std::size_t reachedFrom(const Program &program, std::size_t distanceAt);

// The only place of the pattern in the code, in the whole program; nothing when there is none, or more. The pattern's
// first byte is a byte of its own, not kAny or open().
std::optional<std::size_t> onlyMatch(const Program &program, std::span<const unsigned> pattern);

// How the game's long functions begin: push r15; push r14; push r13; push r12; push rbp; push rdi; push rsi; push rbx;
// sub rsp, ...
bool isLongFunction(const Program &program, std::size_t place);

// The last long function that begins before this place, at most so many bytes before it.
std::optional<std::size_t> longFunctionBefore(const Program &program, std::size_t place, std::size_t farthest);

// Calls visit(place) for each place of the program in its code sections where this byte is and length bytes follow,
// until it says false. The library's find goes through the code many bytes at a time: a search of every byte took most
// of a second at the game's start (log of 2026-12-19).
template <class Visit>
void eachPlace(const Program &program, std::byte first, std::size_t length, Visit visit) {
    for (const Section &section : program.sections) {
        if (!section.code || section.begin + section.size > program.bytes.size() || section.size < length) {
            continue;
        }
        const std::span<const std::byte> code = program.bytes.subspan(section.begin, section.size);
        const auto last = code.end() - static_cast<std::ptrdiff_t>(length) + 1;  // one past the last place to look
        for (auto found = std::find(code.begin(), last, first); found != last;
             found = std::find(found + 1, last, first)) {
            if (!visit(section.begin + static_cast<std::size_t>(found - code.begin()))) {
                return;
            }
        }
    }
}

// The same for each place of the pattern; its first byte is a byte of its own.
template <class Visit>
void eachMatch(const Program &program, std::span<const unsigned> pattern, Visit visit) {
    eachPlace(program, std::byte{static_cast<std::uint8_t>(pattern[0])}, pattern.size(),
              [&](std::size_t place) { return !matches(program.bytes, place, pattern) || visit(place); });
}

}  // namespace dtvr::gamedata
