// real_sdl.h - the real SDL (SDL's own SDL3.dll), which handles the game's SDL calls for the mod.
#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>

namespace dtvr {

// SDL_DYNAPI_ENTRYFN in SDL_dynapi.h: fills an SDL function table of tableSize bytes; negative on failure.
using SdlDynapiEntry = std::int32_t (*)(std::uint32_t apiVersion, void *table, std::uint32_t tableSize);

struct RealSdl {
    SdlDynapiEntry entry = nullptr;
    int version = 0;  // packed, as SDL_GetVersion returns it (common/sdl_version.h)
};

// Loads the real SDL from this file and keeps it loaded for the life of the process. Logs the reason and returns
// nothing when the file is missing or is not SDL 3.
std::optional<RealSdl> loadRealSdl(const std::filesystem::path &dll);

}  // namespace dtvr
