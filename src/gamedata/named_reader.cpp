// named_reader.cpp - searching the game's code for calls like reader(table, "name", ...).
// The compiler makes of them: lea rdx, [name]; at most a few instructions for the other arguments; call reader.
#include "gamedata/named_reader.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace dtvr::gamedata {
namespace {

constexpr std::array kLoadName{std::byte{0x48}, std::byte{0x8D}, std::byte{0x15}};  // lea rdx, [rip + distance]
constexpr std::byte kCall{0xE8};                                                    // call rip + distance
constexpr std::size_t kDistanceBytes = sizeof(std::int32_t);
constexpr std::size_t kLoadNameBytes = kLoadName.size() + kDistanceBytes;
constexpr std::size_t kCallBytes = 1 + kDistanceBytes;
constexpr std::size_t kCallWithin = 12;  // bytes after the name is loaded

bool readable(const Program &program, std::size_t place, std::size_t size) {
    return std::ranges::any_of(program.sections, [place, size](const Section &section) {
        return place >= section.begin && place + size <= section.begin + section.size;
    });
}

// Where an instruction that ends in a distance points to: from its end, forwards or backwards.
std::size_t target(const Program &program, std::size_t distanceAt) {
    std::int32_t distance = 0;
    std::memcpy(&distance, &program.bytes[distanceAt], sizeof distance);
    return distanceAt + kDistanceBytes + static_cast<std::size_t>(static_cast<std::ptrdiff_t>(distance));
}

// Whether exactly this name is there: a whole string, not the end of a longer one.
bool isName(const Program &program, std::size_t place, std::string_view name) {
    if (place == 0 || !readable(program, place - 1, name.size() + 2)) {
        return false;
    }
    const std::span text = program.bytes.subspan(place - 1, name.size() + 2);
    return text.front() == std::byte{0} && text.back() == std::byte{0} &&
           std::memcmp(&text[1], name.data(), name.size()) == 0;
}

std::optional<std::size_t> calledAfter(const Program &program, std::size_t place) {
    for (std::size_t at = place; at < place + kCallWithin; at++) {
        if (readable(program, at, kCallBytes) && program.bytes[at] == kCall) {
            return target(program, at + 1);
        }
    }
    return std::nullopt;
}

}  // namespace

std::vector<NamedCall> namedCalls(const Program &program) {
    std::vector<NamedCall> calls;
    for (const Section &section : program.sections) {
        if (!section.code || section.size < kLoadNameBytes) {
            continue;
        }
        const std::span code = program.bytes.subspan(section.begin, section.size);
        // Each lea rdx starts with this byte: the library's find goes through the code many bytes at a time.
        for (auto found = std::ranges::find(code, kLoadName[0]); found != code.end();
             found = std::ranges::find(found + 1, code.end(), kLoadName[0])) {
            const std::size_t place = section.begin + static_cast<std::size_t>(found - code.begin());
            if (!readable(program, place, kLoadNameBytes) ||
                !std::ranges::equal(program.bytes.subspan(place, kLoadName.size()), kLoadName)) {
                continue;
            }
            if (const auto function = calledAfter(program, place + kLoadNameBytes)) {
                calls.push_back({.text = target(program, place + kLoadName.size()), .function = *function});
            }
        }
    }
    return calls;
}

std::optional<std::size_t> findReader(const Program &program, std::span<const NamedCall> calls,
                                      std::initializer_list<std::string_view> names) {
    std::optional<std::size_t> reader;
    for (const std::string_view name : names) {
        bool given = false;
        for (const NamedCall &call : calls) {
            if (!isName(program, call.text, name)) {
                continue;
            }
            if (reader.value_or(call.function) != call.function) {
                return std::nullopt;
            }
            reader = call.function;
            given = true;
        }
        if (!given) {
            return std::nullopt;
        }
    }
    return reader;
}

std::optional<std::size_t> findReader(const Program &program, std::initializer_list<std::string_view> names) {
    const std::vector<NamedCall> calls = namedCalls(program);
    return findReader(program, calls, names);
}

}  // namespace dtvr::gamedata
