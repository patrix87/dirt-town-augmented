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

// The game's process, once started: whether it still runs. Owns its handle.
class GameProcess {
  public:
    explicit GameProcess(void *handle) : handle_(handle) {}

    GameProcess(const GameProcess &) = delete;
    GameProcess &operator=(const GameProcess &) = delete;
    GameProcess(GameProcess &&other) noexcept;
    GameProcess &operator=(GameProcess &&other) noexcept;
    ~GameProcess();

    // Asks Windows, without waiting.
    bool running() const;

  private:
    void *handle_ = nullptr;
};

// Starts the game; empty on success, otherwise why it did not start. process: the game's, when it started.
std::string startGame(const GameStart &start, std::optional<GameProcess> &process);

}  // namespace dtvr::launcher
