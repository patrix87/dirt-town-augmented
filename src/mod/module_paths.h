// module_paths.h - where the mod and the game are on disk.
#pragma once
#include <filesystem>

namespace dtvr {

// The folder of DirtTownAugmented.dll: SDL3.dll and the log are beside it.
std::filesystem::path modFolder();

// The game's executable, the one this process runs.
std::filesystem::path gameExecutable();

}  // namespace dtvr
