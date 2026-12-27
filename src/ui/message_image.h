// message_image.h - the picture of a short message for the headset: white letters on a dark, half transparent plate.
#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dtvr::ui {

// Pixels, as the headset's panels want them: the cursor's size of message, read from a little way off.
constexpr std::uint32_t kMessageWidth = 1024;
constexpr std::uint32_t kMessageHeight = 128;

// Rows from the top, each pixel red, green, blue and alpha, premultiplied, kMessageWidth x kMessageHeight. Drawn with
// Windows' own font (Segoe UI), on the processor, only when a message changes; a sentence too long for one line of
// letters easily read goes on several. Nothing when Windows cannot draw it.
std::optional<std::vector<std::uint8_t>> messageImage(std::string_view utf8Text);

}  // namespace dtvr::ui
