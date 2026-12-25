// vr_runtime.h - the VR software that will show the game: the computer's active OpenXR runtime.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// The runtime's name for the player, from its manifest, such as "SteamVR". Nothing when the manifest is not there: the
// VR software was removed, but is still set as the active one.
std::optional<std::string> runtimeName(const std::filesystem::path &manifest);

// SteamVR's own process, which runs from its start to its end, and only then: asking OpenXR instead would start it.
constexpr const wchar_t *kSteamVrServer = L"vrserver.exe";

// Whether the runtime of this name (runtimeName) is SteamVR.
bool isSteamVr(std::string_view runtime);

}  // namespace dtvr::launcher
