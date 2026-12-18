// steam_library.cpp - finding a game in Steam's libraries: libraryfolders.vdf names them, appmanifest_*.acf the games.
#include "launcher/steam_library.h"
#include <format>
#include <system_error>
#include <utility>
#include "common/text_file.h"
#include "common/utf8.h"
#include "launcher/key_values.h"

namespace dtvr::launcher {
std::vector<std::filesystem::path> libraryFolders(std::string_view vdf) {
    std::vector<std::filesystem::path> folders;
    const std::vector<KeyValue> root = parseKeyValues(vdf);
    const KeyValue *list = findKey(root, "libraryfolders");
    if (list == nullptr) {
        return folders;
    }
    for (const KeyValue &library : list->children) {
        if (const KeyValue *path = findKey(library.children, "path")) {
            folders.push_back(pathFromUtf8(path->value));
        }
    }
    return folders;
}

std::optional<InstalledGame> installedGame(std::string_view manifest) {
    const std::vector<KeyValue> root = parseKeyValues(manifest);
    const KeyValue *state = findKey(root, "AppState");
    const KeyValue *folder = state == nullptr ? nullptr : findKey(state->children, "installdir");
    if (folder == nullptr || folder->value.empty()) {
        return std::nullopt;
    }
    const KeyValue *build = findKey(state->children, "buildid");
    return InstalledGame{.folderName = folder->value, .build = build == nullptr ? std::string() : build->value};
}

std::optional<SteamGame> findSteamGame(const std::filesystem::path &steamFolder, std::string_view appId) {
    std::vector<std::filesystem::path> libraries = {steamFolder};
    if (const auto vdf = readText(steamFolder / "steamapps" / "libraryfolders.vdf")) {
        const std::vector<std::filesystem::path> listed = libraryFolders(*vdf);
        libraries.insert(libraries.end(), listed.begin(), listed.end());
    }
    for (const std::filesystem::path &library : libraries) {
        const std::filesystem::path steamapps = library / "steamapps";
        const auto manifest = readText(steamapps / std::format("appmanifest_{}.acf", appId));
        const auto installed = manifest ? installedGame(*manifest) : std::nullopt;
        if (!installed) {
            continue;
        }
        std::filesystem::path folder = steamapps / "common" / pathFromUtf8(installed->folderName);
        std::error_code ignored;
        if (std::filesystem::is_directory(folder, ignored)) {
            return SteamGame{.folder = std::move(folder), .build = installed->build};
        }
    }
    return std::nullopt;
}

}  // namespace dtvr::launcher
