// windows_icon.h - the icon of a program on disk, as pixels: the launcher shows the installed game's own in its window,
// so the mod never ships the game's art.
#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace dtvr::launcher {

struct IconImage {
    int side = 0;                       // pixels, square
    std::vector<std::uint32_t> pixels;  // row by row from the top, each 0xAARRGGBB
};

// The program's first icon at about this side; nothing when it has none or Windows cannot read it.
std::optional<IconImage> programIcon(const std::filesystem::path &program, int side);

}  // namespace dtvr::launcher
