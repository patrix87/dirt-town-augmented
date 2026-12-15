// real_sdl.cpp - loading SDL's own SDL3.dll and finding the two functions the mod needs from it.
#include "mod/real_sdl.h"
#include <windows.h>
#include "mod/log.h"
#include "mod/module_paths.h"

namespace dtvr {
namespace {

using SdlGetVersion = int (*)();

// A function exported by the module, as the given pointer type; nullptr when it is missing.
template <class Function>
Function exported(HMODULE module, const char *name) {
    return reinterpret_cast<Function>(GetProcAddress(module, name));
}

}  // namespace

std::optional<RealSdl> loadRealSdl(const std::filesystem::path &dll) {
    // Never freed: the game calls into it until the process ends.
    HMODULE const module = LoadLibraryW(dll.c_str());
    if (module == nullptr) {
        log::info("could not load {} (Windows error {}); the game runs without the mod", utf8(dll), GetLastError());
        return std::nullopt;
    }
    RealSdl sdl;
    sdl.entry = exported<SdlDynapiEntry>(module, "SDL_DYNAPI_entry");
    const auto getVersion = exported<SdlGetVersion>(module, "SDL_GetVersion");
    if (sdl.entry == nullptr || getVersion == nullptr) {
        log::info("{} is not SDL 3 (no SDL_DYNAPI_entry or SDL_GetVersion); the game runs without the mod", utf8(dll));
        return std::nullopt;
    }
    sdl.version = getVersion();
    return sdl;
}

}  // namespace dtvr
