// sdl_entry.cpp - SDL_DYNAPI_entry, the door through which the game loads the mod.
// Dirt Town links SDL 3 into dirttown.exe with SDL's dynamic API on: when the SDL3_DYNAMIC_API environment variable
// names a DLL, the game's first SDL call loads that DLL and calls its SDL_DYNAPI_entry to fill the game's table of SDL
// functions. The mod has the real SDL fill it. When this returns a negative value, SDL falls back to the copy inside
// the game, so the game still runs, without the mod. Runs once, on the game's main thread.
#include <cstdint>
#include <exception>
#include <windows.h>
#include "common/sdl_version.h"
#include "common/utf8.h"
#include "mod/log.h"
#include "mod/module_paths.h"
#include "mod/real_sdl.h"
#include "mod/sdl_hooks.h"
#include "mod/sdl_table.h"
#include "dtvr_version.h"  // DTVR_PRODUCT_NAME, DTVR_VERSION_TEXT, written by CMake

namespace {

constexpr std::int32_t kNotLoaded = -1;  // SDL_DYNAPI_entry's failure result: the game uses its own SDL

std::int32_t start(std::uint32_t apiVersion, void *table, std::uint32_t tableSize) {
    SetEnvironmentVariableW(L"SDL3_DYNAMIC_API", nullptr);  // so the real SDL does not load the mod again
    const std::filesystem::path folder = dtvr::modFolder();
    dtvr::log::open(folder / "DirtTownAugmented.log");
    dtvr::log::info(DTVR_PRODUCT_NAME " {} loaded into {}", DTVR_VERSION_TEXT, dtvr::utf8(dtvr::gameExecutable()));
    dtvr::log::info("game: SDL dynamic API version {}, SDL function table of {} bytes", apiVersion, tableSize);

    const std::optional<dtvr::RealSdl> sdl = dtvr::loadRealSdl(folder / "SDL3.dll");
    if (!sdl) {
        return kNotLoaded;
    }
    const std::string version = dtvr::sdlVersionText(sdl->version);
    const std::int32_t result = sdl->entry(apiVersion, table, tableSize);
    if (result < 0) {
        dtvr::log::info(
            "SDL {} refused the game's function table (result {}): the game's SDL is a different version. The game "
            "runs without the mod.",
            version, result);
        return result;
    }
    dtvr::log::info("SDL {} handles the game's SDL calls", version);
    if (tableSize == sizeof(dtvr::SdlTable)) {
        dtvr::installSdlHooks(*static_cast<dtvr::SdlTable *>(table), sdl->version);
    } else {
        dtvr::log::info("the game's SDL has other functions than expected ({} bytes); no VR", sizeof(dtvr::SdlTable));
    }
    return result;
}

}  // namespace

// Exported unmangled under the name SDL looks for. No exception may reach the game: any failure means "not loaded".
extern "C" __declspec(dllexport) std::int32_t SDL_DYNAPI_entry(std::uint32_t apiVersion, void *table,
                                                               std::uint32_t tableSize) {
    try {
        return start(apiVersion, table, tableSize);
    } catch (const std::exception &error) {
        dtvr::log::write(std::string("failed to start: ") + error.what());
    } catch (...) {
        dtvr::log::write("failed to start");
    }
    return kNotLoaded;
}
