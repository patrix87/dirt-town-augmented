// module_paths.h - where the mod and the game are on disk.
#pragma once
#include <filesystem>
#include <string>

namespace dtvr {

// The folder of DirtTownVR.dll: SDL3.dll and the log are beside it.
std::filesystem::path modFolder();

// The game's executable, the one this process runs.
std::filesystem::path gameExecutable();

// A path as UTF-8 text, for the log.
std::string utf8(const std::filesystem::path &path);

}  // namespace dtvr
