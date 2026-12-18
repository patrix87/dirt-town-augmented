// cursor_image.h - the picture of the mouse cursor: a white arrow with a black outline, easy to see on anything.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace dtvr::ui {

constexpr std::size_t kCursorPixels = 64;  // each side; about the headset's own resolution at the cursor's size

// The arrow's tip, from the left and from the top, as part of the picture's side.
constexpr double kCursorTip = 2.0 / 64.0;

// One byte each for red, green, blue and alpha, premultiplied; row by row from the top.
using CursorImage = std::array<std::uint8_t, kCursorPixels * kCursorPixels * 4>;

CursorImage cursorImage();

}  // namespace dtvr::ui
