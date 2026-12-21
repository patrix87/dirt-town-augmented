// edge_smoothing.h - the edges in each eye's picture smoothed with SMAA 1x, after the game has drawn the eye: three
// passes of the mod's own over the whole picture, in the game's commands, into a texture of the mod.
// Everything runs on the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include "mod/sdl_table.h"

namespace dtvr::stereo {

class EdgeSmoothing {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // Whether it smooths: false before start() and after a failure, which the log tells once.
    bool works() const {
        return device_ != nullptr && !off_;
    }

    // An eye's picture (0 left, 1 right) is whole in `picture`, a texture that can be sampled, whose bytes are sRGB
    // values: draws it with its edges smoothed, in these commands, into a texture of the mod made like it, which is
    // returned and stays as it is until the same eye's next call. `picture` is only read. nullptr: nothing was
    // drawn, and the picture is to be shown as it is.
    // showEdges: the texture gets what SMAA found instead, to look at: the picture dimmed, and in colours over it
    // the edges (red: to the pixel on the left, green: to the one above) and the pixels it would mix (blue with them).
    // Three passes either way, and no copy of the picture.
    // The textures are made at the first call and when the picture's size or format changes; a frame allocates
    // nothing.
    SDL_GPUTexture *smooth(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, std::size_t eye, bool showEdges);

  private:
    // One of the three passes: a triangle over all of `into`, with these textures.
    struct Pass {
        SDL_GPUTexture *into = nullptr;
        SDL_GPUGraphicsPipeline *pipeline = nullptr;
        bool cleared = false;  // to nothing first, as the pass leaves pixels out
    };

    bool prepare(const SDL_GPUTextureCreateInfo &picture);
    bool createSamplers();
    bool createTables();
    bool upload(SDL_GPUTexture *table, std::span<const unsigned char> bytes, Uint32 width, Uint32 height);
    bool createPipelines(SDL_GPUTextureFormat picture);
    SDL_GPUShader *createVertexShader();
    SDL_GPUGraphicsPipeline *edgesViewPipeline();
    SDL_GPUGraphicsPipeline *createPipeline(SDL_GPUShader *vertexShader, std::span<const std::uint8_t> code,
                                            const char *entry, Uint32 textures, SDL_GPUTextureFormat format);
    bool createTextures(const SDL_GPUTextureCreateInfo &picture);
    bool draw(SDL_GPUCommandBuffer *commands, const Pass &pass, std::span<const SDL_GPUTextureSamplerBinding> textures);
    void releaseTextures();
    void releasePipelines();
    void turnOff(const char *why);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    bool off_ = false;                       // after a failure, until the game ends
    bool noEdgesView_ = false;               // its pipeline could not be made: not tried again
    SDL_GPUSampler *mixing_ = nullptr;       // gives a mix of the pixels around a place
    SDL_GPUSampler *single_ = nullptr;       // gives the pixel at a place
    SDL_GPUTexture *areaTable_ = nullptr;    // SMAA's: how much of a pixel an edge of some shape covers
    SDL_GPUTexture *searchTable_ = nullptr;  // SMAA's: how far an edge goes on, from two pixels read at once
    SDL_GPUGraphicsPipeline *edgesPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline *weightsPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline *blendPipeline_ = nullptr;
    SDL_GPUGraphicsPipeline *edgesViewPipeline_ = nullptr;  // in the place of the blend, to look at the edges
    SDL_GPUTextureFormat blendFormat_ = SDL_GPU_TEXTUREFORMAT_INVALID;  // of the picture the last two draw into
    // Of the pictures' size. The edges and the weights are used by one eye after the other.
    SDL_GPUTexture *edges_ = nullptr;
    SDL_GPUTexture *weights_ = nullptr;
    std::array<SDL_GPUTexture *, 2> smoothed_{};
    SDL_GPUTextureCreateInfo smoothedInfo_{};
};

}  // namespace dtvr::stereo
