// game_start.h - how the launcher starts Dirt Town with the mod: what to run, where, and with which environment.
#pragma once
#include <filesystem>
#include <string>
#include <utility>
#include <vector>
#include "common/steamvr_settings.h"  // kDirtTownAppId

namespace dtvr::launcher {

struct GameStart {
    std::filesystem::path executable;
    std::filesystem::path workingFolder;
    std::vector<std::pair<std::string, std::string>> environment;  // on top of the launcher's own, for the game alone
};

// Plans the start of the game in this folder with this mod DLL (an absolute path). Nothing is written to the game
// folder: the game loads the mod from where it is. flat: played flat, with the mod's choices and no headset
// (DTVR_PLAY=flat, which the mod reads once). runtime: in VR, the manifest of the OpenXR runtime to use in the place of
// the PC's default (XR_RUNTIME_JSON, which the mod's OpenXR loader reads first); empty for the default.
GameStart planStart(const std::filesystem::path &gameFolder, const std::filesystem::path &modDll, bool flat = false,
                    const std::filesystem::path &runtime = {});

}  // namespace dtvr::launcher
