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

// The game's folder name in the text of a steamapps/appmanifest_<app id>.acf ("installdir").
std::optional<std::string> installFolderName(std::string_view manifest);

// The folder of an installed Steam game: in the Steam install itself or any of its libraries. Reads Steam's files.
std::optional<std::filesystem::path> findSteamGame(const std::filesystem::path &steamFolder, std::string_view appId);

}  // namespace dtvr::launcher
