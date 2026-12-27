// direction_words.h - how far something is turned or moved, in the player's language: "11° left, 2° down". Each
// direction is a word and never a minus sign, and one that rounds to nothing is left out. Pure code, for the mod, the
// settings' tabs and the tests.
#pragma once
#include <cmath>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include "common/geometry.h"
#include "common/texts.h"

namespace dtvr {
namespace direction_words {

// How far along one axis, and the words for each way along it.
struct Way {
    double amount = 0.0;
    Text positive{};
    Text negative{};
};

// unit: the name of the number in those texts. decimals: of the number, with a point in every language. none: when
// every way rounds to nothing.
inline std::string joined(const Texts &texts, std::initializer_list<Way> ways, std::string_view unit, int decimals,
                          Text none) {
    const auto number = [decimals](double amount) {
        return std::format("{:.{}f}", std::fabs(amount), decimals);
    };
    std::string words;
    for (const Way &way : ways) {
        const std::string shown = number(way.amount);
        if (shown == number(0.0)) {
            continue;
        }
        words += (words.empty() ? "" : ", ") +
                 texts.of(way.amount < 0.0 ? way.negative : way.positive, {{.name = unit, .value = shown}});
    }
    return words.empty() ? texts.of(none) : words;
}

}  // namespace direction_words

// A mirror's turn, degrees to the right and up: "11° left, 2° down".
inline std::string turnWords(const Texts &texts, double right, double upward) {
    return direction_words::joined(texts,
                                   {{.amount = right, .positive = Text::degreesRight, .negative = Text::degreesLeft},
                                    {.amount = upward, .positive = Text::degreesUp, .negative = Text::degreesDown}},
                                   "degrees", 0, Text::degreesNone);
}

// The camera offset, metres: x to the right, y up, z back, as the seat's space has them: "0.10 m left, 0.05 m ahead".
inline std::string offsetWords(const Texts &texts, const Vector3 &offset) {
    constexpr int kDecimals = 2;
    return direction_words::joined(texts,
                                   {{.amount = offset.x, .positive = Text::metresRight, .negative = Text::metresLeft},
                                    {.amount = offset.y, .positive = Text::metresUp, .negative = Text::metresDown},
                                    {.amount = offset.z, .positive = Text::metresBack, .negative = Text::metresAhead}},
                                   "metres", kDecimals, Text::metresNone);
}

}  // namespace dtvr
