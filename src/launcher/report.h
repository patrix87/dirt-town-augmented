// report.h - the report a player sends when something does not work: one text file with all we would ask for.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "launcher/launcher_status.h"

namespace dtvr::launcher {

struct ReportFacts {
    std::string version;  // of the mod
    LauncherStatus status;
    std::string windows;
    std::vector<std::string> graphicsCards;
    std::string activeManifest;            // path of Windows' active OpenXR runtime's, its file there or not; or empty
    std::vector<std::string> vrLayers;     // other software that sits between the game and the runtime
    std::optional<std::string> log;        // the mod's, of the last time the game was started
    std::filesystem::path personalFolder;  // named after the player: left out of the report
};

std::string reportText(const ReportFacts &facts);

// The text with the folder's path as "~", however its slashes are written.
std::string withoutFolder(std::string text, const std::filesystem::path &folder);

}  // namespace dtvr::launcher
