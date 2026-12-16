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

// The place of the function that every one of these names is given to, as its second argument; nothing when a name is
// not found or they go to different functions.
std::optional<std::size_t> findReader(const Program &program, std::initializer_list<std::string_view> names);

}  // namespace dtvr::gamedata
