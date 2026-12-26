// vr_runtime.h - the VR software that can show the game: the OpenXR runtimes installed on the PC, and the one to use.
#pragma once
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dtvr::launcher {

// The runtime's name for the player, from its manifest, such as "SteamVR". Nothing when the manifest is not there: the
// VR software was removed, but is still registered.
std::optional<std::string> runtimeName(const std::filesystem::path &manifest);

// SteamVR's manifest, when SteamVR is in one of Steam's libraries: it is only registered once it was the active one.
// The file may not be there. Reads Steam's files.
std::optional<std::filesystem::path> steamVrManifest(const std::filesystem::path &steamFolder);

struct VrRuntime {
    std::filesystem::path manifest;
    std::string name;
    std::string label;  // the name, with the manifest's path when another runtime has the same name
};

// The VR software on this PC.
struct VrSoftware {
    std::vector<VrRuntime> installed;      // each once
    std::optional<std::size_t> byDefault;  // Windows' active one, of installed; nothing: none is, or its file is gone
    std::optional<std::size_t> chosen;     // the one to use, of installed; nothing: the default
};

// From the manifests registered on this PC: those whose file is gone are left out, and the same file twice is one.
// choice: the player's, a manifest's path (Settings::vrSoftware), or empty for Windows' default. A choice that is not
// installed any more is the default; without a default, the first one installed. Reads the manifests.
VrSoftware vrSoftware(const std::optional<std::filesystem::path> &active,
                      const std::vector<std::filesystem::path> &registered, std::string_view choice);

// The one that will show the game; null when none is installed.
const VrRuntime *runtimeToUse(const VrSoftware &software);

// The manifest the game must be told of: the one to use when it is not the default, which the game finds by itself;
// else empty.
std::filesystem::path manifestForGame(const VrSoftware &software);

}  // namespace dtvr::launcher
