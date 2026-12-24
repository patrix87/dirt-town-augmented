// windows_system.cpp - reading the registry, the display devices and the environment.
#include "launcher/windows_system.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cwchar>
#include <format>
#include <memory>
#include <type_traits>
#include <windows.h>
#include <dxgi.h>
#include <tlhelp32.h>
#include <wrl/client.h>
#include "common/utf8.h"

namespace dtvr::launcher {
namespace {

constexpr const wchar_t *kOpenXrKey = L"SOFTWARE\\Khronos\\OpenXR\\1";
constexpr const wchar_t *kLayersKey = L"SOFTWARE\\Khronos\\OpenXR\\1\\ApiLayers\\Implicit";
constexpr const wchar_t *kWindowsKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
constexpr std::size_t kLongestPath = 1024;  // characters

std::wstring machineText(const wchar_t *key, const wchar_t *name) {
    std::array<wchar_t, kLongestPath> text{};
    DWORD bytes = sizeof text;
    const LSTATUS result = RegGetValueW(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, nullptr, text.data(), &bytes);
    return result == ERROR_SUCCESS ? std::wstring(text.data()) : std::wstring();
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

struct HandleCloser {
    void operator()(HANDLE handle) const {
        CloseHandle(handle);
    }
};

void addLayers(HKEY hive, std::vector<std::string> &layers) {
    HKEY opened = nullptr;
    if (RegOpenKeyExW(hive, kLayersKey, 0, KEY_READ, &opened) != ERROR_SUCCESS) {
        return;
    }
    const std::unique_ptr<std::remove_pointer_t<HKEY>, KeyCloser> key(opened);
    std::array<wchar_t, kLongestPath> manifest{};
    for (DWORD i = 0;; i++) {
        DWORD length = static_cast<DWORD>(manifest.size());
        DWORD off = 0;
        DWORD bytes = sizeof off;
        if (RegEnumValueW(key.get(), i, manifest.data(), &length, nullptr, nullptr, reinterpret_cast<BYTE *>(&off),
                          &bytes) != ERROR_SUCCESS) {
            return;
        }
        layers.push_back(utf8(std::filesystem::path(manifest.data())) + (off != 0 ? " (off)" : ""));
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

std::vector<std::string> vrLayers() {
    std::vector<std::string> layers;
    addLayers(HKEY_LOCAL_MACHINE, layers);
    addLayers(HKEY_CURRENT_USER, layers);
    return layers;
}

bool processRunning(const wchar_t *executable) {
    void *const taken = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (taken == INVALID_HANDLE_VALUE) {
        return false;
    }
    const std::unique_ptr<void, HandleCloser> snapshot(taken);
    PROCESSENTRY32W process{};
    process.dwSize = sizeof process;
    for (BOOL more = Process32FirstW(snapshot.get(), &process); more != FALSE;
         more = Process32NextW(snapshot.get(), &process)) {
        if (_wcsicmp(std::data(process.szExeFile), executable) == 0) {
            return true;
        }
    }
    return false;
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

std::string windowsLanguage() {
    std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
    const LCID locale = MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT);
    if (LCIDToLocaleName(locale, name.data(), static_cast<int>(name.size()), 0) == 0) {
        return {};
    }
    return utf8(std::filesystem::path(name.data()));
}

}  // namespace dtvr::launcher
