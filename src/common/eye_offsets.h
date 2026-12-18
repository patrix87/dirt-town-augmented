// eye_offsets.h - how far the player has moved the view in each machine's cab and on foot, and the text of it in
// DirtTownVR.ini. A machine is known by a key: the sizes of the meshes its cab is drawn with, such as "18432 2106 960",
// or "walker" on foot. Machines of the same model share the offset. Vectors are in the seat's axes: x right, y up, -z
// ahead, metres.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include "common/geometry.h"

namespace dtvr {

class EyeOffsets {
  public:
    // In the machine with this key; none when the player has not moved the view there.
    Vector3 at(std::string_view key) const {
        const auto found = find(key);
        return found == machines_.end() ? Vector3{} : found->offset;
    }

    void set(std::string_view key, const Vector3 &offset) {
        const auto found = find(key);
        const std::size_t place = static_cast<std::size_t>(found - machines_.begin());
        if (dot(offset, offset) == 0.0) {
            if (found != machines_.end()) {
                machines_.erase(found);
            }
        } else if (found != machines_.end()) {
            machines_.at(place).offset = offset;
        } else if (machines_.size() < kMost && isKey(key)) {
            machines_.push_back({.key = std::string(key), .offset = offset});
        }
    }

    // One line for each machine: "eyes 18432 2106 960 = 0.050 0.000 -0.100".
    std::string text() const {
        std::string lines;
        for (const Machine &machine : machines_) {
            lines += std::format("{}{} = {:.3f} {:.3f} {:.3f}\n", kName, machine.key, machine.offset.x,
                                 machine.offset.y, machine.offset.z);
        }
        return lines;
    }

    // Reads such a line, by what is before and after its equals sign. Whether it was one; lines of other versions,
    // which knew a machine otherwise, are left out.
    bool read(std::string_view name, std::string_view value) {
        if (!name.starts_with(kName)) {
            return false;
        }
        const std::optional<Vector3> offset = vector(value);
        if (offset) {
            set(name.substr(kName.size()), *offset);
        }
        return true;
    }

  private:
    static constexpr std::string_view kName = "eyes ";
    static constexpr std::size_t kMost = 100;
    static constexpr std::size_t kLongestKey = 40;

    struct Machine {
        std::string key;
        Vector3 offset;
    };

    // Small letters, digits and single spaces between them.
    static bool isKey(std::string_view key) {
        const auto allowed = [](char letter) {
            return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == ' ';
        };
        return !key.empty() && key.size() <= kLongestKey && std::ranges::all_of(key, allowed) && key.front() != ' ' &&
               key.back() != ' ' && key.find("  ") == std::string_view::npos;
    }

    std::vector<Machine>::const_iterator find(std::string_view key) const {
        return std::ranges::find_if(machines_, [key](const Machine &machine) { return machine.key == key; });
    }

    // Three numbers with spaces between them, none of them farther than anything in a cab.
    static std::optional<Vector3> vector(std::string_view text) {
        constexpr double kFarthest = 5.0;  // metres
        std::array<double, 3> numbers{};
        const char *place = text.data();
        const char *const end = text.data() + text.size();
        for (double &number : numbers) {
            place = std::find_if(place, end, [](char letter) { return letter != ' '; });
            const auto [next, error] = std::from_chars(place, end, number);
            if (error != std::errc() || !(number >= -kFarthest && number <= kFarthest)) {
                return std::nullopt;
            }
            place = next;
        }
        return Vector3{numbers[0], numbers[1], numbers[2]};
    }

    std::vector<Machine> machines_;
};

}  // namespace dtvr
