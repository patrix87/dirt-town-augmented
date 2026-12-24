// machine_values.h - three numbers the player has set for each kind of machine, and the text of them in
// DirtTownAugmented.ini: how far the view is moved in each machine's cab and on foot, in the seat's axes (x right, y
// up, -z ahead, metres), or how far each of its mirrors is turned (src/common/settings.h). A machine is known by a
// key: its kind, from its name in the game, such as "large_loader", or "walker" on foot, and for a mirror its place
// after it, such as "large_loader_left". Machines of the same kind share the values.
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

class MachineValues {
  public:
    // name: what each line starts with, such as "eyes "; farthest: the largest value, either way.
    constexpr MachineValues(std::string_view name, double farthest) : name_(name), farthest_(farthest) {}

    // In the machine with this key; none when the player has set none there.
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
            lines += std::format("{}{} = {:.3f} {:.3f} {:.3f}\n", name_, machine.key, machine.offset.x,
                                 machine.offset.y, machine.offset.z);
        }
        return lines;
    }

    // Reads such a line, by what is before and after its equals sign. Whether it was one; lines of other versions,
    // which knew a machine otherwise, are left out.
    bool read(std::string_view name, std::string_view value) {
        if (!name.starts_with(name_)) {
            return false;
        }
        readValue(name.substr(name_.size()), value);
        return true;
    }

    // The value of the machine with this key, from the text after an equals sign; left as it was when it cannot be
    // read.
    void readValue(std::string_view key, std::string_view value) {
        const std::optional<Vector3> offset = vector(value, farthest_);
        if (offset) {
            set(key, *offset);
        }
    }

    // Whether the player has set a value in the machine with this key.
    bool has(std::string_view key) const {
        return find(key) != machines_.end();
    }

  private:
    static constexpr std::size_t kMost = 100;
    static constexpr std::size_t kLongestKey = 40;

    struct Machine {
        std::string key;
        Vector3 offset;
    };

    // Small letters, digits and "_", as the game's names. Earlier versions' keys, sizes of meshes with spaces, are not.
    static bool isKey(std::string_view key) {
        const auto allowed = [](char letter) {
            return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '_';
        };
        return !key.empty() && key.size() <= kLongestKey && std::ranges::all_of(key, allowed);
    }

    std::vector<Machine>::const_iterator find(std::string_view key) const {
        return std::ranges::find_if(machines_, [key](const Machine &machine) { return machine.key == key; });
    }

    // Three numbers with spaces between them, none of them farther than farthest either way.
    static std::optional<Vector3> vector(std::string_view text, double farthest) {
        std::array<double, 3> numbers{};
        const char *place = text.data();
        const char *const end = text.data() + text.size();
        for (double &number : numbers) {
            place = std::find_if(place, end, [](char letter) { return letter != ' '; });
            const auto [next, error] = std::from_chars(place, end, number);
            if (error != std::errc() || !(number >= -farthest && number <= farthest)) {
                return std::nullopt;
            }
            place = next;
        }
        return Vector3{numbers[0], numbers[1], numbers[2]};
    }

    std::string_view name_;
    double farthest_;
    std::vector<Machine> machines_;
};

}  // namespace dtvr
