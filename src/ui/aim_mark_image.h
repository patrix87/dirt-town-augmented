// aim_mark_image.h - the picture of the aim mark: a small white dot in a dark ring, easy to see on anything.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace dtvr::ui {

constexpr std::size_t kAimMarkPixels = 32;  // each side

// One byte each for red, green, blue and alpha, premultiplied; row by row from the top.
using AimMarkImage = std::array<std::uint8_t, kAimMarkPixels * kAimMarkPixels * 4>;

AimMarkImage aimMarkImage();

}  // namespace dtvr::ui
