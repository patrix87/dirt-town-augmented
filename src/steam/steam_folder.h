// steam_folder.h - where Steam is installed, and SteamVR's settings in it, for the launcher and the mod. Only reads.
#pragma once
#include <filesystem>
#include <optional>
#include "common/steamvr_settings.h"

namespace dtvr {

// From the registry.
std::optional<std::filesystem::path> steamFolder();

// What SteamVR's settings file says now; nothing known when there is none or it cannot be read. Reads a file of a few
// kilobytes: not in a frame.
SteamVrSettings readSteamVrSettings();

}  // namespace dtvr
