// vr_runtime.h - the VR software that will show the game: the computer's active OpenXR runtime.
#pragma once
#include <filesystem>
#include <optional>
#include <string>

namespace dtvr::launcher {

// The runtime's name for the player, from its manifest, such as "SteamVR". Nothing when the manifest is not there: the
// VR software was removed, but is still set as the active one.
std::optional<std::string> runtimeName(const std::filesystem::path &manifest);

}  // namespace dtvr::launcher
