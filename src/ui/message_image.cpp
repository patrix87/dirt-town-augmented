// message_image.cpp - a message drawn with Windows GDI into a bitmap of the mod's own, then made a picture with alpha.
#include "ui/message_image.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <windows.h>

namespace dtvr::ui {
namespace {

constexpr int kFontPixels = 64;         // the letters' height, of the picture's 128
constexpr int kSmallestOnOneLine = 40;  // below it, a message goes on two lines
constexpr int kSmallestFont = 26;       // for the longest messages, rather than cutting them
constexpr int kFontStep = 2;
constexpr LONG kMarginPixels = 48;      // on each side, inside the plate
constexpr double kPlateAlpha = 0.70;    // how dark the plate is behind the letters, 0 to 1
constexpr double kCornerPixels = 28.0;  // the plate's rounded corners
constexpr std::size_t kChannels = 4;    // red, green, blue, alpha
constexpr double kFull = 255.0;         // a channel's largest value

std::wstring wide(std::string_view text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<std::size_t>(std::max(length, 0)), L'\0');
    if (length > 0) {
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), length);
    }
    return result;
}

// How much of a pixel the plate covers, 0 to 1: all of it but outside the rounded corners.
double plateAt(double x, double y) {
    const double width = kMessageWidth;
    const double height = kMessageHeight;
    const double nearX = std::clamp(x, kCornerPixels, width - kCornerPixels);
    const double nearY = std::clamp(y, kCornerPixels, height - kCornerPixels);
    const double distance = std::hypot(x - nearX, y - nearY);
    return std::clamp(kCornerPixels - distance, 0.0, 1.0);
}

// Windows' interface font, with grey edges, not ClearType's coloured ones: the coverage becomes the alpha.
HFONT fontOf(int pixels) {
    return CreateFontW(-pixels, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

// GDI's objects, given back on every path.
struct Drawing {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = nullptr;
    HFONT font = nullptr;
    HFONT smaller = nullptr;  // for a long message
    HGDIOBJ oldBitmap = nullptr;
    HGDIOBJ oldFont = nullptr;
    Drawing() = default;
    Drawing(const Drawing &) = delete;
    Drawing &operator=(const Drawing &) = delete;
    Drawing(Drawing &&) = delete;
    Drawing &operator=(Drawing &&) = delete;

    ~Drawing() {
        if (oldFont != nullptr) {
            SelectObject(dc, oldFont);
        }
        if (oldBitmap != nullptr) {
            SelectObject(dc, oldBitmap);
        }
        if (font != nullptr) {
            DeleteObject(font);
        }
        if (smaller != nullptr) {
            DeleteObject(smaller);
        }
        if (bitmap != nullptr) {
            DeleteObject(bitmap);
        }
        if (dc != nullptr) {
            DeleteDC(dc);
        }
    }
};

// Chooses letters of this height for the drawing, in the place of the smaller ones it had. Whether Windows has them.
bool useSmaller(Drawing &drawing, int pixels) {
    auto *const font = fontOf(pixels);
    if (font == nullptr) {
        return false;
    }
    SelectObject(drawing.dc, font);
    if (drawing.smaller != nullptr) {
        DeleteObject(drawing.smaller);
    }
    drawing.smaller = font;
    return true;
}

// A sentence on several lines, broken between words, in the largest letters with which it fits the plate.
void drawLines(Drawing &drawing, const std::wstring &text) {
    constexpr UINT kLines = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
    constexpr LONG kHeight = static_cast<LONG>(kMessageHeight);
    RECT box{};
    for (int pixels = kSmallestOnOneLine; pixels >= kSmallestFont && useSmaller(drawing, pixels); pixels -= kFontStep) {
        box = {kMarginPixels, 0, static_cast<LONG>(kMessageWidth) - kMarginPixels, 0};
        DrawTextW(drawing.dc, text.c_str(), static_cast<int>(text.size()), &box, kLines | DT_CALCRECT);
        if (box.bottom <= kHeight) {
            break;
        }
    }
    const LONG top = std::max((kHeight - box.bottom) / 2, 0L);
    box = {kMarginPixels, top, static_cast<LONG>(kMessageWidth) - kMarginPixels, kHeight};
    DrawTextW(drawing.dc, text.c_str(), static_cast<int>(text.size()), &box, kLines);
}

// White letters on black, in the middle; a message too long for the picture in smaller letters, as some translations
// are, or on several lines, instead of cut off.
void drawLetters(Drawing &drawing, const std::wstring &text) {
    SetBkMode(drawing.dc, TRANSPARENT);
    SetTextColor(drawing.dc, RGB(255, 255, 255));  // NOLINT(readability-magic-numbers): white
    constexpr LONG kRoom = static_cast<LONG>(kMessageWidth) - 2 * kMarginPixels;
    SIZE size{};
    if (GetTextExtentPoint32W(drawing.dc, text.c_str(), static_cast<int>(text.size()), &size) != 0 && size.cx > kRoom) {
        const int fitting = static_cast<int>(kFontPixels * kRoom / size.cx);
        if (fitting < kSmallestOnOneLine) {
            drawLines(drawing, text);
            GdiFlush();
            return;
        }
        useSmaller(drawing, fitting);
    }
    RECT box{0, 0, static_cast<LONG>(kMessageWidth), static_cast<LONG>(kMessageHeight)};
    DrawTextW(drawing.dc, text.c_str(), static_cast<int>(text.size()), &box,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    GdiFlush();
}

}  // namespace

std::optional<std::vector<std::uint8_t>> messageImage(std::string_view utf8Text) {
    Drawing drawing;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = static_cast<LONG>(kMessageWidth);
    info.bmiHeader.biHeight = -static_cast<LONG>(kMessageHeight);  // rows from the top
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    if (drawing.dc == nullptr) {
        return std::nullopt;
    }
    drawing.bitmap = CreateDIBSection(drawing.dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    drawing.font = fontOf(kFontPixels);
    if (drawing.bitmap == nullptr || bits == nullptr || drawing.font == nullptr) {
        return std::nullopt;
    }
    drawing.oldBitmap = SelectObject(drawing.dc, drawing.bitmap);
    drawing.oldFont = SelectObject(drawing.dc, drawing.font);
    drawLetters(drawing, wide(utf8Text));
    const std::size_t count = std::size_t{kMessageWidth} * kMessageHeight;
    // Blue, green, red and a byte unused for each pixel: white letters on black.
    const std::span<const std::uint8_t> drawn(static_cast<const std::uint8_t *>(bits), count * kChannels);
    std::vector<std::uint8_t> pixels(count * kChannels);
    for (std::uint32_t row = 0; row < kMessageHeight; row++) {
        for (std::uint32_t column = 0; column < kMessageWidth; column++) {
            const std::size_t pixel = (std::size_t{row} * kMessageWidth + column) * kChannels;
            const double letter = drawn[pixel + 2] / kFull;
            const double plate = plateAt(column + 0.5, row + 0.5) * kPlateAlpha;
            const auto colour = static_cast<std::uint8_t>(std::lround(letter * kFull));
            const auto alpha = static_cast<std::uint8_t>(std::lround((letter + (1.0 - letter) * plate) * kFull));
            pixels[pixel] = colour;
            pixels[pixel + 1] = colour;
            pixels[pixel + 2] = colour;
            pixels[pixel + 3] = alpha;
        }
    }
    return pixels;
}

}  // namespace dtvr::ui
