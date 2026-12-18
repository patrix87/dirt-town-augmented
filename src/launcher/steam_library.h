// steam_library.h - finding a game in Steam's libraries, from the files Steam keeps about them.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dtvr::launcher {

// The library folders in the text of Steam's steamapps/libraryfolders.vdf.
std::vector<std::filesystem::path> libraryFolders(std::string_view vdf);

struct InstalledGame {
    std::string folderName;  // in its library
    std::string build;       // Steam's number of the game's version; empty when the file has none
};

// What the text of a steamapps/appmanifest_<app id>.acf says about the game.
std::optional<InstalledGame> installedGame(std::string_view manifest);

struct SteamGame {
    std::filesystem::path folder;
    std::string build;  // as above
};

// An installed Steam game: in the Steam install itself or any of its libraries. Reads Steam's files.
std::optional<SteamGame> findSteamGame(const std::filesystem::path &steamFolder, std::string_view appId);

}  // namespace dtvr::launcher
