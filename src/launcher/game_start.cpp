// game_start.cpp - planning the start of the game with the mod.
#include "launcher/game_start.h"
#include "common/utf8.h"

namespace dtvr::launcher {

GameStart planStart(const std::filesystem::path &gameFolder, const std::filesystem::path &modDll, bool flat,
                    const std::filesystem::path &runtime) {
    GameStart start{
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
    if (flat) {
        start.environment.emplace_back("DTVR_PLAY", "flat");
    } else if (!runtime.empty()) {
        start.environment.emplace_back("XR_RUNTIME_JSON", utf8(runtime));
    }
    return start;
}

}  // namespace dtvr::launcher
