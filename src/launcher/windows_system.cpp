// windows_system.cpp - reading the registry, the display devices and the environment.
#include "launcher/windows_system.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <memory>
#include <type_traits>
#include <utility>
#include <windows.h>
#include <dxgi.h>
#include <wrl/client.h>
#include "common/utf8.h"

namespace dtvr::launcher {
namespace {

constexpr const wchar_t *kOpenXrKey = L"SOFTWARE\\Khronos\\OpenXR\\1";
constexpr const wchar_t *kRuntimesKey = L"SOFTWARE\\Khronos\\OpenXR\\1\\AvailableRuntimes";
constexpr const wchar_t *kLayersKey = L"SOFTWARE\\Khronos\\OpenXR\\1\\ApiLayers\\Implicit";
constexpr const wchar_t *kWindowsKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
constexpr std::string_view kInstalledApps = "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\";
constexpr std::size_t kLongestPath = 1024;  // characters

std::wstring registryText(HKEY hive, const wchar_t *key, const wchar_t *name) {
    std::array<wchar_t, kLongestPath> text{};
    DWORD bytes = sizeof text;
    const LSTATUS result = RegGetValueW(hive, key, name, RRF_RT_REG_SZ, nullptr, text.data(), &bytes);
    return result == ERROR_SUCCESS ? std::wstring(text.data()) : std::wstring();
}

std::wstring machineText(const wchar_t *key, const wchar_t *name) {
    return registryText(HKEY_LOCAL_MACHINE, key, name);
}

std::wstring environmentText(const wchar_t *name) {
    std::array<wchar_t, kLongestPath> text{};
    const DWORD length = GetEnvironmentVariableW(name, text.data(), static_cast<DWORD>(text.size()));
    return length < text.size() ? std::wstring(text.data(), length) : std::wstring();
}

struct KeyCloser {
    void operator()(HKEY key) const {
        RegCloseKey(key);
    }
};

// A manifest OpenXR's registry names, by the name of a value whose number is 0 while it is switched on.
struct Registered {
    std::filesystem::path manifest;
    bool on = false;
};

std::vector<Registered> registeredUnder(HKEY hive, const wchar_t *name) {
    std::vector<Registered> found;
    HKEY opened = nullptr;
    if (RegOpenKeyExW(hive, name, 0, KEY_READ, &opened) != ERROR_SUCCESS) {
        return found;
    }
    const std::unique_ptr<std::remove_pointer_t<HKEY>, KeyCloser> key(opened);
    std::array<wchar_t, kLongestPath> manifest{};
    for (DWORD i = 0;; i++) {
        DWORD length = static_cast<DWORD>(manifest.size());
        DWORD type = REG_NONE;
        DWORD off = 0;
        DWORD bytes = sizeof off;
        const LSTATUS result = RegEnumValueW(key.get(), i, manifest.data(), &length, nullptr, &type,
                                             reinterpret_cast<BYTE *>(&off), &bytes);
        if (result == ERROR_SUCCESS && type == REG_DWORD) {
            found.push_back({.manifest = manifest.data(), .on = off == 0});
        } else if (result != ERROR_SUCCESS && result != ERROR_MORE_DATA) {  // more data: not a number, passed over
            return found;
        }
    }
}

}  // namespace

std::optional<std::filesystem::path> activeRuntimeManifest() {
    std::wstring manifest = environmentText(L"XR_RUNTIME_JSON");
    if (manifest.empty()) {
        manifest = machineText(kOpenXrKey, L"ActiveRuntime");
    }
    return manifest.empty() ? std::nullopt : std::optional(std::filesystem::path(manifest));
}

std::vector<std::filesystem::path> registeredRuntimes() {
    std::vector<std::filesystem::path> manifests;
    for (Registered &runtime : registeredUnder(HKEY_LOCAL_MACHINE, kRuntimesKey)) {
        if (runtime.on) {
            manifests.push_back(std::move(runtime.manifest));
        }
    }
    return manifests;
}

std::vector<std::string> vrLayers() {
    std::vector<std::string> layers;
    for (HKEY hive : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        for (const Registered &layer : registeredUnder(hive, kLayersKey)) {
            layers.push_back(utf8(layer.manifest) + (layer.on ? "" : " (off)"));
        }
    }
    return layers;
}

std::string windowsVersion() {
    return std::format("{}, build {}", utf8(std::filesystem::path(machineText(kWindowsKey, L"DisplayVersion"))),
                       utf8(std::filesystem::path(machineText(kWindowsKey, L"CurrentBuildNumber"))));
}

std::vector<std::string> graphicsCards() {
    std::vector<std::string> cards;
    DISPLAY_DEVICEW device{};
    device.cb = sizeof device;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &device, 0) != 0; i++) {
        // A card is listed once for each monitor it can have.
        const std::string name = utf8(std::filesystem::path(std::wstring(device.DeviceString)));
        if (std::ranges::find(cards, name) == cards.end()) {
            cards.push_back(name);
        }
    }
    return cards;
}

std::vector<GraphicsAdapter> graphicsAdapters() {
    std::vector<GraphicsAdapter> adapters;
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        return adapters;
    }
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; i++) {
        DXGI_ADAPTER_DESC1 description{};
        if (SUCCEEDED(adapter->GetDesc1(&description))) {
            adapters.push_back({.vendor = description.VendorId,
                                .name = utf8(std::filesystem::path(std::wstring(description.Description))),
                                .software = (description.Flags & static_cast<UINT>(DXGI_ADAPTER_FLAG_SOFTWARE)) != 0U});
        }
        adapter.Reset();
    }
    return adapters;
}

std::filesystem::path gameDataFolder() {
    const std::filesystem::path roaming = environmentText(L"APPDATA");
    return roaming.empty() ? roaming : roaming / "Dirt Town";
}

std::filesystem::path personalFolder() {
    return environmentText(L"USERPROFILE");
}

std::optional<std::filesystem::path> installLocation(std::string_view appId) {
    const std::string key = std::string(kInstalledApps) + std::string(appId) + "_is1";  // Inno Setup's own ending
    std::wstring folder = registryText(HKEY_CURRENT_USER, pathFromUtf8(key).c_str(), L"InstallLocation");
    return folder.empty() ? std::nullopt : std::optional(std::filesystem::path(std::move(folder)));
}

bool isLoaded(const std::filesystem::path &library) {
    // Asked for writing, and closed at once: nothing is written.
    void *const file =
        CreateFileW(library.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_SHARING_VIOLATION;
    }
    CloseHandle(file);
    return false;
}

std::string windowsLanguage() {
    std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
    const LCID locale = MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT);
    if (LCIDToLocaleName(locale, name.data(), static_cast<int>(name.size()), 0) == 0) {
        return {};
    }
    return utf8(std::filesystem::path(name.data()));
}

}  // namespace dtvr::launcher
