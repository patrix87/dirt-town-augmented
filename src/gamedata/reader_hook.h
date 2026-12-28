// reader_hook.h - putting a function in the place of the one the game reads some of its settings with.
// That one is found by the names of settings it is called with (src/gamedata/named_reader.h).
#pragma once
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string_view>
#include "gamedata/named_reader.h"

namespace dtvr::gamedata {

// The game's program as Windows has loaded it.
Program gameProgram();

// Where the function that reads these settings is hooked; original is how to call it. False when that is not possible.
bool replaceReader(std::initializer_list<std::string_view> names, void *with, void *&original);

// The same with the type of the function.
template <class Reader>
bool replaceReader(std::initializer_list<std::string_view> names, Reader with, Reader &original) {
    void *found = nullptr;
    if (!replaceReader(names, reinterpret_cast<void *>(with), found)) {
        return false;
    }
    original = reinterpret_cast<Reader>(found);
    return true;
}

// Where the game has no reader of its own for this setting (findKeptSetting in src/gamedata/named_reader.h), the
// function that reads it with others is hooked instead. original is how to call it. Where in the object it fills the
// setting is, in bytes; nothing when that is not possible.
std::optional<std::size_t> replaceLoader(std::string_view name, void *with, void *&original);

}  // namespace dtvr::gamedata
