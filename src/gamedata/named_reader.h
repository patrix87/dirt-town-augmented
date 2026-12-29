// named_reader.h - finding the game function that reads a setting, from the names of the settings it is called with.
// The names stay the same when a game update moves the function. The idea is dirttown-vr-mod's.
#pragma once
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/code_search.h"

namespace dtvr::gamedata {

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

// A setting that a function of the game reads by its name itself and keeps in the object it fills, without a reader of
// its own: the compiler of build 27700264 put the reader of the camera's settings into the function that reads them
// all.
struct KeptSetting {
    std::size_t loader = 0;  // the function, which gets the object in rcx, as a place in the program
    std::size_t kept = 0;    // the instruction that keeps the value, in that function
    std::size_t field = 0;   // the float, in bytes from the object's start
};

// Found by the name: lea rax, [name]; a call (which looks it up); vmovss xmm1, [object + field] (the value when it is
// missing); a call (which reads it); vmovss [object + field], xmm0. The function is the long one that begins before,
// and keeps rcx in the register the object is in. Nothing when that is not found once.
std::optional<KeptSetting> findKeptSetting(const Program &program, std::string_view name);

}  // namespace dtvr::gamedata
