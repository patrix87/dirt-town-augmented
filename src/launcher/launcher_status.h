// launcher_status.h - what the launcher knows before starting the game, and what it tells the player about it.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dtvr::launcher {

struct LauncherStatus {
    std::optional<std::filesystem::path> gameFolder;  // nothing: not in any Steam library
    bool steamRunning = false;
    bool modPresent = false;  // the mod's files are beside the launcher
};

// One line of the launcher's checklist: what is fine, or what the player has to do.
struct StatusLine {
    bool ready = false;
    std::string text;
};

std::vector<StatusLine> statusLines(const LauncherStatus &status);

// Whether every line is ready, so the game can be started.
bool canStart(const LauncherStatus &status);

}  // namespace dtvr::launcher
