// stereo_view.h - the game in the headset: has the game's renderer draw the scene once for each eye, and shows both.
// Everything runs on the game's render thread, from the game's own SDL calls (src/mod/sdl_hooks.cpp).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <SDL3/SDL_gpu.h>
#include <d3d12.h>
#include "stereo/eye_camera.h"
#include "stereo/game_camera.h"
#include "stereo/renderer_finder.h"
#include "stereo/resize_finder.h"
#include "xr/headset.h"

namespace dtvr::stereo {

// The real SDL's functions the mod itself calls.
struct SdlGpu {
    decltype(&SDL_CreateGPUTexture) createTexture = nullptr;
    decltype(&SDL_ReleaseGPUTexture) releaseTexture = nullptr;
    decltype(&SDL_BeginGPUCopyPass) beginCopyPass = nullptr;
    decltype(&SDL_CopyGPUTextureToTexture) copyTexture = nullptr;
    decltype(&SDL_EndGPUCopyPass) endCopyPass = nullptr;
};

// The game's scene renderer. The last argument is a second command buffer for the post-processing.
using RenderFunction = void (*)(void *renderer, void *commands, void *world, const GameCamera *camera, float time,
                                void *postCommands);

// The game's function that sets the size its scene is drawn at: each side times the scale.
using ResizeFunction = void (*)(void *renderer, std::uint32_t width, std::uint32_t height, float scale);

struct SceneSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    float scale = 1.0f;
};

// The arguments of one call of the renderer.
struct RenderCall {
    void *renderer = nullptr;
    void *commands = nullptr;
    void *world = nullptr;
    const GameCamera *camera = nullptr;
    float time = 0.0f;
    void *postCommands = nullptr;
};

class StereoView {
  public:
    // False without a headset: nothing else does anything then.
    bool start(SDL_GPUDevice *device, ID3D12CommandQueue *queue, const SdlGpu &sdl);
    void stop();

    // The game asks for its next window image, with the command buffer that will show it.
    void windowRequested(SDL_GPUCommandBuffer *commands);

    // The game has submitted a command buffer.
    void submitted(SDL_GPUCommandBuffer *commands);

    // The game begins drawing into a texture.
    void passStarted(const SDL_GPUColorTargetInfo *targets, Uint32 count);

    // The game gives shader constants: what to give the shaders instead, valid until the next call.
    std::span<const std::byte> constants(std::span<const std::byte> data);

    // The game calls its renderer, from this address.
    void render(RenderFunction original, const RenderCall &call, const void *from);

    // The size to draw at instead of the game's: the headset's, for the scene.
    SceneSize sceneSize(const void *renderer, const SceneSize &wanted);

  private:
    const xr::EyeViews *beginFrame();
    void endFrame();
    void recenterOnKey(const xr::EyeViews &views);
    bool drawEye(RenderFunction original, const RenderCall &call, const EyeView &view, std::size_t index);
    bool keepImage(SDL_GPUCommandBuffer *commands, std::size_t index);
    bool prepareEyeTextures(const SDL_GPUTextureCreateInfo &like);
    void releaseEyeTextures();
    void followRenderers(void *renderer);

    SDL_GPUDevice *device_ = nullptr;
    SdlGpu sdl_;
    xr::Headset headset_;
    RendererFinder finder_;
    ResizeFinder resizeFinder_;
    std::optional<TrackingOrigin> origin_;

    // This frame.
    const xr::EyeViews *views_ = nullptr;
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_GPUCommandBuffer *sceneCommands_ = nullptr;  // both eyes are drawn with it

    // The game draws the scene and small previews with several renderers; the scene's has the largest image.
    void *sceneRenderer_ = nullptr;
    void *largestRenderer_ = nullptr;        // so far in this frame
    SDL_GPUTextureCreateInfo sceneImage_{};  // what the scene's drew into
    SDL_GPUTextureCreateInfo largestImage_{};

    // While an eye is drawn.
    const EyeCamera *eye_ = nullptr;
    SDL_GPUTexture *target_ = nullptr;                // the last image a render call drew into
    std::optional<ViewReplacement> replacement_;      // the game's view of the eye's camera, and the eye's
    std::array<float, kViewBlockFloats> replaced_{};  // constants with the eye's view

    std::array<SDL_GPUTexture *, 2> eyeTextures_{};
    SDL_GPUTextureCreateInfo eyeTextureInfo_{};

    double outlineScale_ = 1.0;     // of the eye being drawn
    std::size_t replacements_ = 0;  // matrices, in the eye being drawn
    bool windowSubmitted_ = false;
    bool sceneSubmitted_ = false;
    bool recenterHeld_ = false;  // the key is down
    bool described_ = false;     // the first stereo frame is in the log
};

}  // namespace dtvr::stereo
