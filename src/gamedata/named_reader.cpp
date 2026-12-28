// named_reader.cpp - searching the game's code for calls like reader(table, "name", ...).
// The compiler makes of them: lea rdx, [name]; at most a few instructions for the other arguments; call reader. Or it
// puts the reader into the function that calls it, which then looks the name up itself.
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
            return reachedFrom(program, at + 1);
        }
    }
    return std::nullopt;
}

// lea rax, [rip + name]
constexpr std::array<unsigned, 7> kNameLookedUp{0x48, 0x8D, 0x05, kAny, kAny, kAny, kAny};
constexpr std::size_t kNameAt = 3;
// call; vmovss xmm1, [object + field], a few instructions after it; call; vmovss [object + field], xmm0 (build
// 27700264, from 0x55361 for cab.follow_share)
constexpr std::array<unsigned, 13> kDefaultLoaded{0xE8, kAny, kAny, kAny, kAny, 0xC5, 0xFA, 0x10, open(0x88, kLast),
                                                  kAny, kAny, kAny, kAny};
constexpr std::array<unsigned, 8> kValueKept{0xC5, 0xFA, 0x11, open(0x80, kLast), kAny, kAny, kAny, kAny};
constexpr std::size_t kLoadedOperandAt = 8;
constexpr std::size_t kKeptOperandAt = 3;
constexpr std::size_t kLookUpBytes = 0x60;  // from the name to the value kept (0x49 in build 27700264)
// The loader begins this much before at most (0x168c in build 27700264), and keeps its object early on (0x28).
constexpr std::size_t kMostLoaderBytes = 0x4000;
constexpr std::size_t kObjectKeptWithin = 0x40;

// The setting whose name is loaded at this place, when the code that follows keeps it as expected.
std::optional<KeptSetting> keptSettingAt(const Program &program, std::size_t place) {
    const std::span<const std::byte> bytes = program.bytes;
    const std::size_t end = place + kLookUpBytes;
    const auto loaded = firstMatch(bytes, place, end, kDefaultLoaded);
    const auto kept = loaded ? firstMatch(bytes, *loaded, end, kValueKept) : std::nullopt;
    const auto loader = longFunctionBefore(program, place, kMostLoaderBytes);
    if (!kept || !loader) {
        return std::nullopt;
    }
    const std::size_t field = number(bytes, *kept + kKeptOperandAt + 1);
    const unsigned object = std::to_integer<unsigned>(bytes[*kept + kKeptOperandAt]) & kLast;
    const bool sameObject = (std::to_integer<unsigned>(bytes[*loaded + kLoadedOperandAt]) & kLast) == object;
    const std::array<unsigned, 3> keepsObject{0x48, 0x89, 0xC8U | object};  // mov object, rcx
    if (!sameObject || number(bytes, *loaded + kLoadedOperandAt + 1) != field ||
        !firstMatch(bytes, *loader, *loader + kObjectKeptWithin, keepsObject)) {
        return std::nullopt;
    }
    return KeptSetting{.loader = *loader, .kept = *kept, .field = field};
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
                calls.push_back({.text = reachedFrom(program, place + kLoadName.size()), .function = *function});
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

std::optional<KeptSetting> findKeptSetting(const Program &program, std::string_view name) {
    std::optional<KeptSetting> found;
    int count = 0;
    eachMatch(program, kNameLookedUp, [&](std::size_t place) {
        if (isName(program, reachedFrom(program, place + kNameAt), name)) {
            found = isCode(program, place, kLookUpBytes) ? keptSettingAt(program, place) : std::nullopt;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

}  // namespace dtvr::gamedata
