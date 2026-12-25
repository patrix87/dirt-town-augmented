// steam_folder.cpp - Steam's registry key, and the file SteamVR keeps its settings in.
#include "steam/steam_folder.h"
#include <string>
#include <windows.h>
#include "common/text_file.h"

namespace dtvr {

std::optional<std::filesystem::path> steamFolder() {
    std::wstring folder(MAX_PATH, L'\0');
    DWORD bytes = static_cast<DWORD>(folder.size() * sizeof(wchar_t));
    const LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ,
                                        nullptr, folder.data(), &bytes);
    if (result != ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::filesystem::path(folder.c_str()).make_preferred();  // Steam writes it with forward slashes
}

SteamVrSettings readSteamVrSettings() {
    const std::optional<std::filesystem::path> steam = steamFolder();
    const std::optional<std::string> text = steam ? readText(*steam / "config" / "steamvr.vrsettings") : std::nullopt;
    return text ? parseSteamVrSettings(*text) : SteamVrSettings{};
}

}  // namespace dtvr
