// install_place.h - whether this copy of the launcher is the one the Windows installer put there, or one the player
// unzipped, which an installer must not turn into an installed one. Pure code.
#pragma once
#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>

namespace dtvr::launcher {

// A folder's path written one way: forward slashes, none at the end, "." and ".." worked out, A to Z in lower case.
inline std::u8string plainFolder(const std::filesystem::path &folder) {
    std::u8string text = folder.u8string();
    std::ranges::replace(text, u8'\\', u8'/');
    text = std::filesystem::path(text).lexically_normal().generic_u8string();
    for (char8_t &letter : text) {
        if (letter >= u8'A' && letter <= u8'Z') {
            letter = static_cast<char8_t>(letter - u8'A' + u8'a');
        }
    }
    while (text.ends_with(u8'/')) {
        text.pop_back();
    }
    return text;
}

// installLocation: where the installer's entry in Windows' Installed apps says the program is; nothing without one.
// launcherFolder: the running launcher's. A path written in a way this does not see through (a short name, a link)
// counts as unzipped: the player then gets the new version from its page, and nothing is installed by mistake.
inline bool isInstalledCopy(const std::optional<std::filesystem::path> &installLocation,
                            const std::filesystem::path &launcherFolder) {
    if (!installLocation) {
        return false;
    }
    const std::u8string installed = plainFolder(*installLocation);
    return !installed.empty() && installed == plainFolder(launcherFolder);
}

}  // namespace dtvr::launcher
