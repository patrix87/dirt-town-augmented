// windows_system.h - what Windows knows about itself, the graphics cards and the VR software.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "common/upscalers.h"

namespace dtvr::launcher {

// The manifest of the active OpenXR runtime, found where the mod's OpenXR loader looks for it. The file may be gone.
std::optional<std::filesystem::path> activeRuntimeManifest();

// The manifests of the OpenXR runtimes registered on this PC and not switched off. The files may be gone.
std::vector<std::filesystem::path> registeredRuntimes();

// The manifests of the OpenXR layers that every VR game gets, with "(off)" behind those that are switched off.
std::vector<std::string> vrLayers();

// Such as "24H2, build 26100".
std::string windowsVersion();

std::vector<std::string> graphicsCards();

// The graphics cards DirectX can draw with, with their makers and whether they are Windows' software one: for which of
// the vendors' smoothing can run (common/upscalers.h). Empty when DXGI cannot tell. Tens of milliseconds at most: no
// device is made.
std::vector<GraphicsAdapter> graphicsAdapters();

// Where the game keeps its saves and options, %APPDATA%\Dirt Town; empty when Windows does not say.
std::filesystem::path gameDataFolder();

// The language Windows shows its menus in, such as "fr-CA"; empty when Windows does not say.
std::string windowsLanguage();

// The player's own folder, such as C:\Users\<name>; empty when Windows does not say.
std::filesystem::path personalFolder();

// Where a program installed by Inno Setup for this user is, from its entry in Installed apps, by its AppId such as
// "{C72B...}"; nothing without one.
std::optional<std::filesystem::path> installLocation(std::string_view appId);

// Whether a program has this library loaded: a game with the mod, however it was started. Windows then lets nobody
// write to it, and an installer could not replace it.
bool isLoaded(const std::filesystem::path &library);

}  // namespace dtvr::launcher
