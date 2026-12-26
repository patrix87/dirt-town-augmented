// vr_runtime.cpp - reading the names in the OpenXR runtimes' manifests, and choosing among them.
#include "launcher/vr_runtime.h"
#include <algorithm>
#include <regex>
#include <system_error>
#include <utility>
#include "common/text_file.h"
#include "common/utf8.h"
#include "launcher/steam_library.h"

namespace dtvr::launcher {
namespace {

constexpr const char *kSteamVrAppId = "250820";  // SteamVR on Steam (appmanifest_250820.acf)
constexpr const char *kSteamVrManifest = "steamxr_win64.json";

// Where the file is in the list, however its path is written.
std::optional<std::size_t> placeOf(const std::filesystem::path &manifest, const std::vector<VrRuntime> &runtimes) {
    const auto found = std::ranges::find_if(runtimes, [&manifest](const VrRuntime &runtime) {
        std::error_code ignored;  // a file that is gone is none of them
        return std::filesystem::equivalent(runtime.manifest, manifest, ignored);
    });
    return found == runtimes.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - runtimes.begin()));
}

void addRuntime(const std::filesystem::path &manifest, std::vector<VrRuntime> &runtimes) {
    std::optional<std::string> name = runtimeName(manifest);
    if (name && !placeOf(manifest, runtimes)) {
        runtimes.push_back({.manifest = manifest, .name = std::move(*name), .label = {}});
    }
}

}  // namespace

std::optional<std::string> runtimeName(const std::filesystem::path &manifest) {
    const std::optional<std::string> text = readText(manifest);
    if (!text) {
        return std::nullopt;
    }
    // A manifest is JSON with one object, "runtime". Its name is optional; the file's name tells enough without it.
    static const std::regex name(R"re("name"\s*:\s*"([^"\\]+)")re");
    std::smatch found;
    return std::regex_search(*text, found, name) ? found[1].str() : utf8(manifest.stem());
}

std::optional<std::filesystem::path> steamVrManifest(const std::filesystem::path &steamFolder) {
    const std::optional<SteamGame> steamVr = findSteamGame(steamFolder, kSteamVrAppId);
    return steamVr ? std::optional(steamVr->folder / kSteamVrManifest) : std::nullopt;
}

VrSoftware vrSoftware(const std::optional<std::filesystem::path> &active,
                      const std::vector<std::filesystem::path> &registered, std::string_view choice) {
    VrSoftware software;
    std::vector<VrRuntime> &installed = software.installed;
    if (active) {
        addRuntime(*active, installed);
        software.byDefault = placeOf(*active, installed);
    }
    for (const std::filesystem::path &manifest : registered) {
        addRuntime(manifest, installed);
    }
    for (VrRuntime &runtime : installed) {
        const bool alone = std::ranges::count(installed, runtime.name, &VrRuntime::name) == 1;
        runtime.label = alone ? runtime.name : runtime.name + " - " + utf8(runtime.manifest);
    }
    if (!choice.empty()) {
        software.chosen = placeOf(pathFromUtf8(choice), installed);
    }
    if (!software.chosen && !software.byDefault && !installed.empty()) {
        software.chosen = 0;
    }
    return software;
}

const VrRuntime *runtimeToUse(const VrSoftware &software) {
    const std::optional<std::size_t> used = software.chosen ? software.chosen : software.byDefault;
    return used ? &software.installed.at(*used) : nullptr;
}

std::filesystem::path manifestForGame(const VrSoftware &software) {
    return software.chosen && software.chosen != software.byDefault ? software.installed.at(*software.chosen).manifest
                                                                    : std::filesystem::path();
}

}  // namespace dtvr::launcher
