// windows_steam.h - Steam and game processes on Windows: the registry and CreateProcess.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include "launcher/game_start.h"

namespace dtvr::launcher {

// Where Steam is installed, from the registry.
std::optional<std::filesystem::path> steamFolder();

// Steam must run before the game does: the game asks it for the player's licence and saves.
bool steamRunning();

// Starts the game; empty on success, otherwise why it did not start.
std::string startGame(const GameStart &start);

}  // namespace dtvr::launcher
