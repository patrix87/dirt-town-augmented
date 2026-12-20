// named_reader.h - finding the game function that reads a setting, from the names of the settings it is called with.
// The names stay the same when a game update moves the function. The idea is dirttown-vr-mod's.
#pragma once
#include <cstddef>
#include <initializer_list>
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

// A place in the code where a text is given to a function as its second argument: lea rdx, [rip + text], then a call
// within a few bytes.
struct NamedCall {
    std::size_t text = 0;      // where the text is
    std::size_t function = 0;  // the function called
};

// Every one of them, in one pass over the code: the searches for several readers share it.
std::vector<NamedCall> namedCalls(const Program &program);

// The place of the function that every one of these names is given to, as its second argument; nothing when a name is
// not found or they go to different functions.
std::optional<std::size_t> findReader(const Program &program, std::span<const NamedCall> calls,
                                      std::initializer_list<std::string_view> names);

// The same, with its own pass over the code.
std::optional<std::size_t> findReader(const Program &program, std::initializer_list<std::string_view> names);

}  // namespace dtvr::gamedata
