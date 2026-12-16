// game_start.cpp - planning the start of the game with the mod.
#include "launcher/game_start.h"
#include "common/utf8.h"

namespace dtvr::launcher {

GameStart planStart(const std::filesystem::path &gameFolder, const std::filesystem::path &modDll) {
    return {
        .executable = gameFolder / "dirttown.exe",
        .workingFolder = gameFolder,
        .environment =
            {
                {"SDL3_DYNAMIC_API", utf8(modDll)},  // the game's SDL loads the mod from here
                // As Steam sets them when it starts a game. Without them the game restarts itself through Steam, and
                // the new process does not have the mod.
                {"SteamAppId", kDirtTownAppId},
                {"SteamGameId", kDirtTownAppId},
            },
    };
}

}  // namespace dtvr::launcher
