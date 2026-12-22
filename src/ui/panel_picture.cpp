// panel_picture.cpp - a texture, a transfer buffer and one upload.
#include "ui/panel_picture.h"
#include <algorithm>

namespace dtvr::ui {

bool sendPicture(const SdlTable &sdl, SDL_GPUDevice *device, SDL_GPUTexture *&picture,
                 std::span<const std::uint8_t> pixels, std::uint32_t width, std::uint32_t height) {
    if (picture == nullptr) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        picture = sdl.SDL_CreateGPUTexture(device, &info);
    }
    const SDL_GPUTransferBufferCreateInfo memory{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = static_cast<Uint32>(pixels.size()), .props = 0};
    SDL_GPUTransferBuffer *buffer = picture != nullptr ? sdl.SDL_CreateGPUTransferBuffer(device, &memory) : nullptr;
    void *bytes = buffer != nullptr ? sdl.SDL_MapGPUTransferBuffer(device, buffer, false) : nullptr;
    SDL_GPUCommandBuffer *commands = bytes != nullptr ? sdl.SDL_AcquireGPUCommandBuffer(device) : nullptr;
    bool sent = false;
    if (bytes != nullptr) {
        std::ranges::copy(pixels, static_cast<std::uint8_t *>(bytes));
        sdl.SDL_UnmapGPUTransferBuffer(device, buffer);
    }
    if (commands != nullptr) {
        SDL_GPUCopyPass *pass = sdl.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTextureTransferInfo from{
            .transfer_buffer = buffer, .offset = 0, .pixels_per_row = width, .rows_per_layer = height};
        SDL_GPUTextureRegion into{};
        into.texture = picture;
        into.w = width;
        into.h = height;
        into.d = 1;
        sdl.SDL_UploadToGPUTexture(pass, &from, &into, false);
        sdl.SDL_EndGPUCopyPass(pass);
        sent = sdl.SDL_SubmitGPUCommandBuffer(commands);
    }
    if (buffer != nullptr) {
        sdl.SDL_ReleaseGPUTransferBuffer(device, buffer);  // SDL keeps it until the upload is done
    }
    return sent;
}

}  // namespace dtvr::ui
