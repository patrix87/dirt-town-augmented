// adapters_test.cpp - what Windows tells the launcher: the graphics cards as DXGI lists them, for the greyed choices of
// smoothing, and whether a program runs, for the button to play.
#include "test.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>
#include "common/upscalers.h"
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

// The tests' own program runs; one of a name nobody has does not. The list is gone through once a second.
TEST(a_running_program_is_found_by_its_file_name) {
    const auto before = std::chrono::steady_clock::now();
    CHECK(dtvr::launcher::processRunning(L"DTVR_tests.exe"));  // in any case
    CHECK(!dtvr::launcher::processRunning(L"dtvr_no_such_program.exe"));
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - before;
    std::printf("  two looks at the running programs: %.1f ms\n", took.count());
}
