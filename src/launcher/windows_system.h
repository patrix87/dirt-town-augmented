// windows_system.h - what Windows knows about itself, the graphics cards and the VR software.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "common/upscalers.h"

namespace dtvr::launcher {

// The manifest of the active OpenXR runtime, found where the mod's OpenXR loader looks for it. The file may be gone.
std::optional<std::filesystem::path> activeRuntimeManifest();

// The manifests of the OpenXR layers that every VR game gets, with "(off)" behind those that are switched off.
std::vector<std::string> vrLayers();

// Whether a program of this file name, such as vrserver.exe, runs now, whoever started it. Goes through the list of
// every process: a few milliseconds, not for every redraw.
bool processRunning(const wchar_t *executable);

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

}  // namespace dtvr::launcher
