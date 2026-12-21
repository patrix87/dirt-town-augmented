// headset_message.cpp - the message's picture on the graphics card, and its panel.
#include "ui/headset_message.h"
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "ui/message_image.h"
#include "ui/panel_layout.h"

namespace dtvr::ui {
namespace {

constexpr double kShownFor = 2.0;  // seconds: read at a glance, gone before it is in the way

}  // namespace

void HeadsetMessage::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void HeadsetMessage::stop() {
    if (device_ != nullptr && picture_ != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, picture_);
    }
    picture_ = nullptr;
    device_ = nullptr;
    until_ = 0.0;
}

void HeadsetMessage::show(std::string_view text, double now) {
    if (device_ == nullptr || failed_) {
        return;
    }
    if (!upload(text)) {
        failed_ = true;
        log::info("headset: no messages in the headset ({})", sdl_.SDL_GetError());
        return;
    }
    until_ = now + kShownFor;
    fresh_ = true;
}

// In commands of its own, submitted at once: they reach the graphics card before the frame's copy to the headset.
bool HeadsetMessage::upload(std::string_view text) {
    const std::optional<std::vector<std::uint8_t>> pixels = messageImage(text);
    if (!pixels) {
        return false;
    }
    if (picture_ == nullptr) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;  // SDL then leaves it in the state the headset's copy expects
        info.width = kMessageWidth;
        info.height = kMessageHeight;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        picture_ = sdl_.SDL_CreateGPUTexture(device_, &info);
    }
    const SDL_GPUTransferBufferCreateInfo memory{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = static_cast<Uint32>(pixels->size()), .props = 0};
    SDL_GPUTransferBuffer *buffer = picture_ != nullptr ? sdl_.SDL_CreateGPUTransferBuffer(device_, &memory) : nullptr;
    void *bytes = buffer != nullptr ? sdl_.SDL_MapGPUTransferBuffer(device_, buffer, false) : nullptr;
    SDL_GPUCommandBuffer *commands = bytes != nullptr ? sdl_.SDL_AcquireGPUCommandBuffer(device_) : nullptr;
    bool sent = false;
    if (bytes != nullptr) {
        std::ranges::copy(*pixels, static_cast<std::uint8_t *>(bytes));
        sdl_.SDL_UnmapGPUTransferBuffer(device_, buffer);
    }
    if (commands != nullptr) {
        SDL_GPUCopyPass *pass = sdl_.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTextureTransferInfo from{
            .transfer_buffer = buffer, .offset = 0, .pixels_per_row = kMessageWidth, .rows_per_layer = kMessageHeight};
        SDL_GPUTextureRegion into{};
        into.texture = picture_;
        into.w = kMessageWidth;
        into.h = kMessageHeight;
        into.d = 1;
        sdl_.SDL_UploadToGPUTexture(pass, &from, &into, false);
        sdl_.SDL_EndGPUCopyPass(pass);
        sent = sdl_.SDL_SubmitGPUCommandBuffer(commands);
    }
    if (buffer != nullptr) {
        sdl_.SDL_ReleaseGPUTransferBuffer(device_, buffer);  // SDL keeps it until the upload is done
    }
    return sent;
}

xr::PanelImage HeadsetMessage::panel(double now) {
    if (picture_ == nullptr || now >= until_) {
        return {};
    }
    return {.image = textureResource(picture_),
            .panel = messagePanel(static_cast<double>(kMessageWidth) / kMessageHeight),
            .unchanged = !std::exchange(fresh_, false),
            .onHead = true};
}

}  // namespace dtvr::ui
