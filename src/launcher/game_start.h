// game_start.h - how the launcher starts Dirt Town with the mod: what to run, where, and with which environment.
#pragma once
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace dtvr::launcher {

constexpr const char *kDirtTownAppId = "5275590";  // Dirt Town on Steam (appmanifest_5275590.acf)

struct GameStart {
    std::filesystem::path executable;
    std::filesystem::path workingFolder;
    std::vector<std::pair<std::string, std::string>> environment;  // set on top of the launcher's own
};

// Plans the start of the game in this folder with this mod DLL (an absolute path). Nothing is written to the game
// folder: the game loads the mod from where it is. flat: played flat, with the mod's choices and no headset
// (DTVR_PLAY=flat, which the mod reads once).
GameStart planStart(const std::filesystem::path &gameFolder, const std::filesystem::path &modDll, bool flat = false);

}  // namespace dtvr::launcher
