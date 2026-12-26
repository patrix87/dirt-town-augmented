// json.h - a small, strict reader of JSON, for GitHub's answer about the latest release. Pure code.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dtvr::launcher {

// One value and what is in it.
struct Json {
    enum class Kind : std::uint8_t {
        null,
        boolean,
        number,
        string,
        array,
        object
    };

    Kind kind = Kind::null;
    std::string text;                // a string without its escapes, in UTF-8; a number or a boolean as it is written
    std::vector<Json> items;         // an array's values, or an object's
    std::vector<std::string> names;  // an object's, one for each of items

    // An object's value of that name, the first if there are several; null when there is none or this is no object.
    const Json *member(std::string_view name) const;
    // The same when it is a string.
    const std::string *stringMember(std::string_view name) const;
    // The same when it is a whole number, zero or more.
    std::optional<std::uint64_t> wholeMember(std::string_view name) const;
};

// The whole text as one value; nothing when any of it is not JSON, or when it is nested deeper than any answer is.
std::optional<Json> parseJson(std::string_view text);

}  // namespace dtvr::launcher
