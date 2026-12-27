// connection_words.h - what the player is told of the headset's connection, in their language. Pure code, for the mod
// and the tests.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include "common/texts.h"
#include "xr/connection_state.h"

namespace dtvr::xr {

// The VR software as the player knows it, from the name it gives itself: "SteamVR" for "SteamVR/OpenXR",
// "VirtualDesktopXR" for "VirtualDesktopXR (Bundled)"; "OpenXR" for none.
inline std::string knownName(std::string_view runtime) {
    for (const std::string_view end : {std::string_view("/OpenXR"), std::string_view(" (")}) {
        runtime = runtime.substr(0, runtime.find(end));
    }
    return std::string(runtime.empty() ? "OpenXR" : runtime);
}

// runtime: as it names itself. key: the player's key that switches between VR and the desktop. Nothing for
// Notice::none.
inline std::optional<std::string> connectionWords(const Texts &texts, Notice notice, std::string_view runtime,
                                                  std::string_view key) {
    const std::string name = knownName(runtime);
    const auto words = [&](Text text) {
        return texts.of(text, {{.name = "runtime", .value = name}, {.name = "key", .value = key}});
    };
    switch (notice) {
        case Notice::searching:
            return words(Text::messageSearching);
        case Notice::noHeadset:
            return words(Text::messageNoHeadset);
        case Notice::noRuntime:
            return words(Text::messageNoRuntime);
        case Notice::lost:
            return words(Text::messageHeadsetLost);
        case Notice::closed:
            return words(Text::messageVrClosed);
        case Notice::otherCard:
            return words(Text::messageOtherCard);
        case Notice::keepsFailing:
            return words(Text::messageVrFails);
        case Notice::left:
            return words(Text::messageDesktop);
        case Notice::none:
            break;
    }
    return std::nullopt;
}

}  // namespace dtvr::xr
