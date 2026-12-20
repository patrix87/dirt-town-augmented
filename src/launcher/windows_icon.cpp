// windows_icon.cpp - a program's icon read with the shell, its bitmaps turned into pixels, every handle released.
#include "launcher/windows_icon.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>
#include <windows.h>
#include <shlobj.h>

namespace dtvr::launcher {
namespace {

struct IconHandle {
    HICON icon = nullptr;
    IconHandle() = default;
    IconHandle(const IconHandle &) = delete;
    IconHandle &operator=(const IconHandle &) = delete;

    ~IconHandle() {
        if (icon != nullptr) {
            DestroyIcon(icon);
        }
    }
};

struct Bitmaps {
    ICONINFO info{};
    Bitmaps() = default;
    Bitmaps(const Bitmaps &) = delete;
    Bitmaps &operator=(const Bitmaps &) = delete;

    ~Bitmaps() {
        if (info.hbmColor != nullptr) {
            DeleteObject(info.hbmColor);
        }
        if (info.hbmMask != nullptr) {
            DeleteObject(info.hbmMask);
        }
    }
};

// The colour bitmap's pixels, 32 bits each, from the top row down.
std::optional<std::vector<std::uint32_t>> colourPixels(HBITMAP bitmap, int side) {
    BITMAPINFO format{};
    format.bmiHeader.biSize = sizeof format.bmiHeader;
    format.bmiHeader.biWidth = side;
    format.bmiHeader.biHeight = -side;  // from the top
    format.bmiHeader.biPlanes = 1;
    format.bmiHeader.biBitCount = 32;
    format.bmiHeader.biCompression = BI_RGB;
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(side) * static_cast<std::size_t>(side));
    HDC screen = GetDC(nullptr);
    const int rows = GetDIBits(screen, bitmap, 0, static_cast<UINT>(side), pixels.data(), &format, DIB_RGB_COLORS);
    ReleaseDC(nullptr, screen);
    if (rows != side) {
        return std::nullopt;
    }
    // An icon of 24 bits has no alpha at all: all of it is then opaque.
    constexpr std::uint32_t kAlpha = 0xFF000000U;
    if (std::ranges::none_of(pixels, [](std::uint32_t pixel) { return (pixel & kAlpha) != 0; })) {
        for (std::uint32_t &pixel : pixels) {
            pixel |= kAlpha;
        }
    }
    return pixels;
}

}  // namespace

std::optional<IconImage> programIcon(const std::filesystem::path &program, int side) {
    IconHandle large;
    const auto size = static_cast<UINT>(side);
    if (SHDefExtractIconW(program.c_str(), 0, 0, &large.icon, nullptr, size) != S_OK || large.icon == nullptr) {
        return std::nullopt;
    }
    Bitmaps bitmaps;
    BITMAP colour{};
    if (GetIconInfo(large.icon, &bitmaps.info) == FALSE || bitmaps.info.hbmColor == nullptr ||
        GetObjectW(bitmaps.info.hbmColor, sizeof colour, &colour) == 0 || colour.bmWidth != colour.bmHeight) {
        return std::nullopt;
    }
    const std::optional<std::vector<std::uint32_t>> pixels = colourPixels(bitmaps.info.hbmColor, colour.bmWidth);
    if (!pixels) {
        return std::nullopt;
    }
    return IconImage{.side = colour.bmWidth, .pixels = *pixels};
}

}  // namespace dtvr::launcher
