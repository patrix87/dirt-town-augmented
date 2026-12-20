// reader_hook.h - putting a function in the place of the one the game reads some of its settings with.
// That one is found by the names of settings it is called with (src/gamedata/named_reader.h).
#pragma once
#include <initializer_list>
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

}  // namespace dtvr::gamedata
