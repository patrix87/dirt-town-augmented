// panel_picture.h - a picture of the mod's own for a panel in the headset, sent to the graphics card.
#pragma once
#include <cstdint>
#include <span>
#include "mod/sdl_table.h"

namespace dtvr::ui {

// Puts these pixels (red, green, blue, alpha, premultiplied, rows from the top) into `picture`, made first when it is
// nullptr, in commands of its own, submitted at once: they reach the graphics card before the frame's copy to the
// headset. The texture can be sampled, so SDL leaves it as the headset's copy expects. False when SDL failed; then
// `picture` may still be made, for the caller to release. On the game's render thread.
bool sendPicture(const SdlTable &sdl, SDL_GPUDevice *device, SDL_GPUTexture *&picture,
                 std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height);

}  // namespace dtvr::ui
