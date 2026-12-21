// hidden_area.h - the part of each eye's picture that the lenses never show is not shaded: the mod draws it into the
// eye's depth image first, at the depth nothing is in front of, so the game's depth test drops what it draws there.
// Everything but pipelineCreated() runs on the game's render thread.
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "mod/sdl_table.h"
#include "stereo/hidden_mesh.h"
#include "xr/headset.h"

namespace dtvr::stereo {

class HiddenArea {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl);
    void stop();

    // The game creates a pipeline: how it tests depth tells which end of the depth range is the near one. Any thread,
    // also without a headset.
    void pipelineCreated(const SDL_GPUGraphicsPipelineCreateInfo &info);

    // Before the eyes are drawn: takes the areas as the headset tells them now, for eyes with these edges. They go to
    // the graphics card only when they have changed.
    void update(const xr::Headset &headset, const xr::EyeViews &views);

    // The game has begun a pass that draws an eye's scene (0 left, 1 right), with a depth image. Where the pass clears
    // that image, the eye's hidden area is drawn into it: one draw, before anything of the game's.
    void draw(SDL_GPURenderPass *pass, std::size_t eye, std::span<const SDL_GPUColorTargetInfo> targets,
              const SDL_GPUDepthStencilTargetInfo &depth);

    // After the eye the monitor shows is drawn into image, in these commands: its hidden area black, where the game's
    // later passes left whatever they made of what was not drawn. Only when the area was left out in this frame.
    void blacken(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *image, std::size_t eye);

  private:
    static constexpr std::size_t kMostTargets = 4;   // colour images in a pass, SDL's limit
    static constexpr std::size_t kDepthFormats = 5;  // SDL's formats for depth images

    // What a pass draws into, which a pipeline is made for.
    struct PassFormats {
        SDL_GPUTextureFormat depth = SDL_GPU_TEXTUREFORMAT_INVALID;
        SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
        std::array<SDL_GPUTextureFormat, kMostTargets> colours{};
        std::size_t colourCount = 0;
        bool operator==(const PassFormats &) const = default;
    };

    struct Pipeline {
        PassFormats formats;
        SDL_GPUGraphicsPipeline *pipeline = nullptr;
    };

    // An eye's corners in the buffer: first those at depth 1, then as many at depth 0.
    struct Range {
        Uint32 first = 0;
        Uint32 count = 0;
    };

    std::optional<DepthTests> depthTests(SDL_GPUTextureFormat format) const;
    void report(std::size_t format, const SDL_GPUDepthStencilTargetInfo &depth, const DepthTests &tests, bool drawn);
    bool upload(std::span<const MaskVertex> vertices);
    bool createShaders();
    SDL_GPUGraphicsPipeline *pipelineFor(const PassFormats &formats);
    SDL_GPUGraphicsPipeline *createPipeline(const PassFormats &formats);
    SDL_GPUGraphicsPipeline *blackPipelineFor(SDL_GPUTextureFormat format);
    void releaseBuffer();
    void turnOff(const char *why);

    // The game's pipelines so far, by the format of their depth image.
    std::array<std::atomic<std::uint32_t>, kDepthFormats> greater_{};
    std::array<std::atomic<std::uint32_t>, kDepthFormats> less_{};

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    bool off_ = false;  // after a failure, until the game ends
    SDL_GPUShader *vertexShader_ = nullptr;
    SDL_GPUShader *pixelShader_ = nullptr;
    SDL_GPUShader *blackShader_ = nullptr;
    SDL_GPUGraphicsPipeline *blackPipeline_ = nullptr;
    SDL_GPUTextureFormat blackFormat_ = SDL_GPU_TEXTUREFORMAT_INVALID;  // of the picture blackPipeline_ draws into
    std::array<bool, 2> drawn_{};                                       // left out of each eye in this frame
    std::vector<Pipeline> pipelines_;
    SDL_GPUBuffer *buffer_ = nullptr;  // both eyes' corners
    std::array<Range, 2> ranges_{};
    std::optional<std::uint32_t> version_;        // of the headset's areas in the buffer
    xr::EyeViews views_{};                        // whose edges the buffer was made for
    std::array<bool, kDepthFormats> reported_{};  // the log says what is done with depth images of this format
};

}  // namespace dtvr::stereo
