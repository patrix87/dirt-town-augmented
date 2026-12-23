// adapters_test.cpp - the graphics cards as DXGI lists them, for the launcher's greyed choices of smoothing.
#include "test.h"
#include <algorithm>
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
