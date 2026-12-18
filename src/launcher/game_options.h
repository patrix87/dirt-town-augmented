// game_options.h - the game's own options that the mod switches off before the game starts: its cameras that follow the
// bucket. The game keeps its options in settings.machine.toml, in a folder for each Steam account.
#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// The text of settings.machine.toml with "follow_bucket", "excavator_follow_bucket" and "chase_follow_bucket" false;
// every other line as it was.
std::string withoutBucketFollowing(std::string_view text);

// In each account's settings.machine.toml under the game's own folder, such as %APPDATA%\Dirt Town. A file is written
// only when it changes. Whether all could be written.
bool stopBucketFollowing(const std::filesystem::path &gameData);

}  // namespace dtvr::launcher
