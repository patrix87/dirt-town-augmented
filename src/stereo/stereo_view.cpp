// stereo_view.cpp - one frame in the headset: where the eyes are, the game's renderer once for each, and both pictures
// to the headset once the game has sent its commands to the graphics card.
#include "stereo/stereo_view.h"
#include <algorithm>
#include <windows.h>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/render_hook.h"

namespace dtvr::stereo {
namespace {

constexpr int kRecenterKey = VK_F7;

// What the game shows on a screen has 8 bits per colour; what it works with before that has more.
bool isPicture(const SDL_GPUTextureCreateInfo &info) {
    return info.sample_count == SDL_GPU_SAMPLECOUNT_1 && (info.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                                                          info.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB);
}

Uint64 area(const SDL_GPUTextureCreateInfo &info) {
    return static_cast<Uint64>(info.width) * info.height;
}

bool gameHasKeyboard() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

}  // namespace

bool StereoView::start(SDL_GPUDevice *device, ID3D12CommandQueue *queue, const SdlGpu &sdl) {
    device_ = device;
    sdl_ = sdl;
    return headset_.start(queue);
}

void StereoView::stop() {
    headset_.stop();
    releaseEyeTextures();
}

void StereoView::windowRequested(SDL_GPUCommandBuffer *commands) {
    if (void *renderer = finder_.frameEnded(); renderer != nullptr) {
        hookRenderer(renderer, *this);
    }
    if (void *resize = resizeFinder_.frameEnded(); resize != nullptr) {
        hookResize(resize);
    }
    if (windowCommands_ != nullptr) {
        endFrame();  // the last one never reached the graphics card
    }
    if (largestRenderer_ != nullptr) {
        sceneRenderer_ = largestRenderer_;
        sceneImage_ = largestImage_;
        largestRenderer_ = nullptr;
        largestImage_ = {};
    }
    beginFrame();
    windowCommands_ = commands;
}

// The game may ask for its window image before or after it draws the scene: whichever comes first begins the frame.
const xr::EyeViews *StereoView::beginFrame() {
    if (!headset_.inFrame()) {
        views_ = headset_.beginFrame();
        if (views_ != nullptr) {
            recenterOnKey(*views_);
        }
    }
    return views_;
}

void StereoView::recenterOnKey(const xr::EyeViews &views) {
    constexpr unsigned int kDown = 0x8000;
    const bool held = (static_cast<unsigned int>(GetAsyncKeyState(kRecenterKey)) & kDown) != 0 && gameHasKeyboard();
    if (!origin_ || (held && !recenterHeld_)) {
        origin_ = originAt(views[0], views[1]);
        log::write("stereo: recentered");
    }
    recenterHeld_ = held;
}

void StereoView::submitted(SDL_GPUCommandBuffer *commands) {
    windowSubmitted_ = windowSubmitted_ || (commands != nullptr && commands == windowCommands_);
    sceneSubmitted_ = sceneSubmitted_ || (commands != nullptr && commands == sceneCommands_);
    if (windowSubmitted_ && (sceneCommands_ == nullptr || sceneSubmitted_)) {
        endFrame();
    }
}

void StereoView::endFrame() {
    if (sceneSubmitted_) {
        const xr::EyeImages images{textureResource(eyeTextures_[0]), textureResource(eyeTextures_[1])};
        headset_.endFrame(&images);
    } else {
        headset_.endFrame(nullptr);
    }
    views_ = nullptr;
    windowCommands_ = nullptr;
    sceneCommands_ = nullptr;
    windowSubmitted_ = false;
    sceneSubmitted_ = false;
}

void StereoView::passStarted(const SDL_GPUColorTargetInfo *targets, Uint32 count) {
    if (targets == nullptr || count == 0 || targets->texture == nullptr) {
        return;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(targets->texture);
    if (isPicture(info)) {
        target_ = targets->texture;
    }
    if (eye_ != nullptr && !described_) {
        log::info("stereo: the game draws into {} x {}, format {}", info.width, info.height,
                  static_cast<int>(info.format));
    }
}

std::span<const std::byte> StereoView::constants(std::span<const std::byte> data) {
    const std::span floats(reinterpret_cast<const float *>(data.data()), data.size() / sizeof(float));
    const std::optional<ViewMatrices> view = readViewBlock(floats);
    if (view && headset_.running()) {
        finder_.viewUploaded();
    }
    if (eye_ == nullptr) {
        return data;
    }
    if (view && !replacement_ && isViewOf(*view, eye_->camera)) {
        replacement_.emplace(*view, eyeMatrices(*eye_, depthRange(*view)));
    }
    if (!replacement_ || floats.size_bytes() != data.size() || floats.size() > replaced_.size()) {
        return data;
    }
    const std::span copy = std::span(replaced_).first(floats.size());
    std::ranges::copy(floats, copy.begin());
    const std::size_t replaced = replacement_->apply(copy);
    if (view && replaced != 0) {
        copy[kOutlineWidthAt] *= static_cast<float>(outlineScale_);
    }
    replacements_ += replaced;
    return replaced == 0 ? data : std::as_bytes(copy);
}

SceneSize StereoView::sceneSize(const void *renderer, const SceneSize &wanted) {
    if (renderer != sceneRenderer_ || !headset_.running()) {
        return wanted;
    }
    const xr::ImageSize eye = headset_.eyeSize();
    return {.width = eye.width, .height = eye.height, .scale = 1.0f};
}

void StereoView::render(RenderFunction original, const RenderCall &call, const void *from) {
    target_ = nullptr;
    const bool scene = call.renderer == sceneRenderer_ && sceneCommands_ == nullptr;
    const xr::EyeViews *views = scene ? beginFrame() : nullptr;
    if (views == nullptr) {
        original(call.renderer, call.commands, call.world, call.camera, call.time, call.postCommands);
        followRenderers(call.renderer);
        return;
    }
    resizeFinder_.rendererCalled(from, call.renderer, static_cast<double>(sceneImage_.width) / sceneImage_.height);
    // The left eye last: the game then shows it in its window.
    const bool right = drawEye(original, call, (*views)[1], 1);
    const bool left = drawEye(original, call, (*views)[0], 0);
    followRenderers(call.renderer);
    if (right && left) {
        sceneCommands_ = static_cast<SDL_GPUCommandBuffer *>(call.commands);
        described_ = true;
    }
}

// One call of the game's renderer, with the eye's camera, and its picture kept. The post-processing goes into the same
// commands as the scene: in others, it would run after both eyes, on the last one's picture.
bool StereoView::drawEye(RenderFunction original, const RenderCall &call, const EyeView &view, std::size_t index) {
    if (!origin_) {
        return false;
    }
    const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
    const EyeCamera eye = eyeCamera(*call.camera, *origin_, view, aspect);
    target_ = nullptr;
    replacement_.reset();
    outlineScale_ = pictureScale(*call.camera, view);
    replacements_ = 0;
    eye_ = &eye;
    original(call.renderer, call.commands, call.world, &eye.camera, call.time, call.commands);
    eye_ = nullptr;
    if (!described_) {
        log::info("stereo: eye {}: {} matrices replaced", index, replacements_);
    }
    return keepImage(static_cast<SDL_GPUCommandBuffer *>(call.commands), index);
}

bool StereoView::keepImage(SDL_GPUCommandBuffer *commands, std::size_t index) {
    if (target_ == nullptr || !prepareEyeTextures(textureInfo(target_))) {
        return false;
    }
    SDL_GPUCopyPass *pass = sdl_.beginCopyPass(commands);
    const SDL_GPUTextureLocation from{.texture = target_, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    const SDL_GPUTextureLocation into{
        .texture = eyeTextures_.at(index), .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    sdl_.copyTexture(pass, &from, &into, eyeTextureInfo_.width, eyeTextureInfo_.height, 1, false);
    sdl_.endCopyPass(pass);
    return true;
}

bool StereoView::prepareEyeTextures(const SDL_GPUTextureCreateInfo &like) {
    if (eyeTextures_[0] != nullptr && like.width == eyeTextureInfo_.width && like.height == eyeTextureInfo_.height &&
        like.format == eyeTextureInfo_.format) {
        return true;
    }
    headset_.finishCopies();
    releaseEyeTextures();
    eyeTextureInfo_ = {};
    eyeTextureInfo_.type = SDL_GPU_TEXTURETYPE_2D;
    eyeTextureInfo_.format = like.format;
    // To be sampled: SDL then leaves it in the ALL_SHADER_RESOURCE state the headset expects.
    eyeTextureInfo_.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    eyeTextureInfo_.width = like.width;
    eyeTextureInfo_.height = like.height;
    eyeTextureInfo_.layer_count_or_depth = 1;
    eyeTextureInfo_.num_levels = 1;
    for (SDL_GPUTexture *&texture : eyeTextures_) {
        texture = sdl_.createTexture(device_, &eyeTextureInfo_);
    }
    if (eyeTextures_[0] == nullptr || eyeTextures_[1] == nullptr) {
        log::info("stereo: no textures of {} x {} for the eyes", like.width, like.height);
        releaseEyeTextures();
        return false;
    }
    log::info("stereo: {} x {} pixels per eye", like.width, like.height);
    return true;
}

void StereoView::releaseEyeTextures() {
    for (SDL_GPUTexture *&texture : eyeTextures_) {
        if (texture != nullptr) {
            sdl_.releaseTexture(device_, texture);
            texture = nullptr;
        }
    }
}

void StereoView::followRenderers(void *renderer) {
    if (target_ != nullptr && area(textureInfo(target_)) > area(largestImage_)) {
        largestRenderer_ = renderer;
        largestImage_ = textureInfo(target_);
    }
}

}  // namespace dtvr::stereo
