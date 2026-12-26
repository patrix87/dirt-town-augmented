// adapters_test.cpp - what Windows tells the launcher and gets from it: the graphics cards as DXGI lists them, for the
// greyed choices of smoothing, the VR software installed, and the environment the game is started with.
#include "test.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>
#include <windows.h>
#include "common/upscalers.h"
#include "common/utf8.h"
#include "launcher/vr_runtime.h"
#include "launcher/windows_steam.h"
#include "launcher/windows_system.h"

// Windows lists its software card (the Basic Render Driver) beside any other since Windows 8: on CI's machine it may be
// the only one.
TEST(graphics_cards_are_read_with_their_makers) {
    const std::vector<dtvr::GraphicsAdapter> adapters = dtvr::launcher::graphicsAdapters();
    for (const dtvr::GraphicsAdapter &adapter : adapters) {
        std::printf("  %04X %s%s\n", adapter.vendor, adapter.name.c_str(), adapter.software ? " (software)" : "");
    }
    CHECK(std::ranges::any_of(adapters, [](const dtvr::GraphicsAdapter &adapter) {
        return adapter.vendor == dtvr::kMicrosoftVendor && !adapter.name.empty();
    }));
}

// What is registered on this PC, only read: OpenXR is not started. The launcher does this once a second.
TEST(vr_software_is_read_from_the_registry) {
    const auto before = std::chrono::steady_clock::now();
    const auto software =
        dtvr::launcher::vrSoftware(dtvr::launcher::activeRuntimeManifest(), dtvr::launcher::registeredRuntimes(), "");
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - before;
    for (const dtvr::launcher::VrRuntime &runtime : software.installed) {
        std::printf("  %s\n", runtime.label.c_str());
        CHECK(std::filesystem::exists(runtime.manifest));
    }
    std::printf("  read in %.2f ms\n", took.count());
}

// Windows' paths are the same in any case and with either slash.
TEST(vr_software_is_listed_once_however_its_path_is_written) {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "dtvr_vr_software";
    std::filesystem::create_directories(folder);
    const std::filesystem::path manifest = folder / "runtime.json";
    std::ofstream(manifest) << "{}";
    std::wstring other = (folder / "RUNTIME.JSON").wstring();
    std::ranges::replace(other, L'\\', L'/');
    CHECK(dtvr::launcher::vrSoftware(manifest, {other}, dtvr::utf8(other)).installed.size() == 1);
    CHECK(dtvr::launcher::vrSoftware(manifest, {}, dtvr::utf8(other)).chosen.has_value());
    std::filesystem::remove_all(folder);
}

// The launcher stays open: a start flat must not make the next one flat too, nor a start with other VR software change
// what the launcher takes for the PC's own. Nothing is started here: there is no such program.
TEST(a_start_of_the_game_leaves_the_launchers_environment_as_it_was) {
    constexpr const wchar_t *kSet = L"DTVR_TEST_SET";
    constexpr const wchar_t *kUnset = L"DTVR_TEST_UNSET";
    CHECK(SetEnvironmentVariableW(kSet, L"before") != 0);
    std::optional<dtvr::launcher::GameProcess> game;
    const std::string why =
        dtvr::launcher::startGame({.executable = "dtvr_no_such_program.exe",
                                   .workingFolder = std::filesystem::temp_directory_path(),
                                   .environment = {{"DTVR_TEST_SET", "x"}, {"DTVR_TEST_UNSET", "x"}}},
                                  game);
    CHECK(!why.empty() && !game);
    std::array<wchar_t, 16> value{};
    CHECK(GetEnvironmentVariableW(kSet, value.data(), static_cast<DWORD>(value.size())) == 6);
    CHECK(std::wstring(value.data()) == L"before");
    CHECK(GetEnvironmentVariableW(kUnset, value.data(), static_cast<DWORD>(value.size())) == 0);
    SetEnvironmentVariableW(kSet, nullptr);
}
