// key_labels.h - what is printed on the keys of the player's keyboard that move between layouts, for the launcher and
// the mod's menu, from SDL's keymap through whichever of SDL's functions each has.
#pragma once
#include <array>
#include <string_view>
#include <utility>
#include "common/keys.h"
#include "settings_ui/settings_tabs.h"

namespace dtvr::settings_ui {

// The letters and signs, and the extra key of ISO keyboards. SDL tells them from the layout Windows has now; a key it
// names as the mod does, or not at all, keeps the mod's name. nameOf(code): SDL's name of what the key at that
// scancode types without a modifier, or nullptr.
template <class NameOf>
KeyLabels keyLabels(NameOf nameOf) {
    // SDL's scancodes: the letters, the signs, the ISO key. Not the digits: AZERTY's type signs without Shift.
    constexpr std::array<std::pair<int, int>, 3> kRanges{{{4, 29}, {45, 56}, {100, 100}}};
    KeyLabels labels;
    for (const auto &[first, last] : kRanges) {
        for (int code = first; code <= last; code++) {
            const char *name = nameOf(code);
            if (name != nullptr && name[0] != '\0' && std::string_view(name) != keyName(code)) {
                labels.emplace(code, name);
            }
        }
    }
    return labels;
}

}  // namespace dtvr::settings_ui
