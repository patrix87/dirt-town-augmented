// code_search.cpp - looking for short pieces of machine code in the game's program.
#include "gamedata/code_search.h"
#include <array>

namespace dtvr::gamedata {

bool matches(std::span<const std::byte> bytes, std::size_t place, std::span<const unsigned> pattern) {
    if (place + pattern.size() > bytes.size()) {
        return false;
    }
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        const unsigned differs = std::to_integer<unsigned>(bytes[place + i]) ^ (pattern[i] & kWholeByte);
        if ((differs & ~(pattern[i] >> kOpenShift)) != 0) {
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

std::optional<std::size_t> firstMatch(std::span<const std::byte> bytes, std::size_t begin, std::size_t end,
                                      std::span<const unsigned> pattern) {
    for (std::size_t place = begin; place + pattern.size() <= end; ++place) {
        if (matches(bytes, place, pattern)) {
            return place;
        }
    }
    return std::nullopt;
}

bool isCode(const Program &program, std::size_t place, std::size_t length) {
    return std::ranges::any_of(program.sections, [&](const Section &section) {
        return section.code && section.begin + section.size <= program.bytes.size() && place >= section.begin &&
               place + length <= section.begin + section.size;
    });
}

bool textIsAt(const Program &program, std::size_t place, std::string_view text) {
    const std::size_t length = text.size() + 1;
    const bool inSection = std::ranges::any_of(program.sections, [&](const Section &section) {
        return place >= section.begin && place + length <= section.begin + section.size;
    });
    if (!inSection || place + length > program.bytes.size()) {
        return false;
    }
    const std::span<const std::byte> bytes = program.bytes.subspan(place, length);
    return std::ranges::equal(bytes.first(text.size()), text,
                              [](std::byte byte, char letter) { return std::to_integer<char>(byte) == letter; }) &&
           bytes.back() == std::byte{0};
}

std::size_t reachedFrom(const Program &program, std::size_t distanceAt) {
    const auto end = static_cast<std::uint32_t>(distanceAt + sizeof(std::uint32_t));
    const std::uint32_t target = end + number(program.bytes, distanceAt);  // the 32 bits wrap
    return target;
}

std::optional<std::size_t> onlyMatch(const Program &program, std::span<const unsigned> pattern) {
    std::optional<std::size_t> found;
    int count = 0;
    eachMatch(program, pattern, [&](std::size_t place) {
        found = place;
        ++count;
        return count == 1;
    });
    return count == 1 ? found : std::nullopt;
}

bool isLongFunction(const Program &program, std::size_t place) {
    constexpr std::array<unsigned, 15> kBegins{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                               0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
    return isCode(program, place, kBegins.size()) && matches(program.bytes, place, kBegins);
}

std::optional<std::size_t> longFunctionBefore(const Program &program, std::size_t place, std::size_t farthest) {
    const std::size_t from = place > farthest ? place - farthest : 0;
    for (std::size_t at = place; at > from; --at) {
        if (isLongFunction(program, at - 1)) {
            return at - 1;
        }
    }
    return std::nullopt;
}

}  // namespace dtvr::gamedata
