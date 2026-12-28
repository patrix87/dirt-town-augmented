// shadow_atlas.cpp - the copy of the game's shadow maps of twice their size, and what is changed for it.
#include "stereo/shadow_atlas.h"
#include <utility>
#include "common/shadow_fit.h"
#include "mod/game_gpu.h"
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

constexpr Uint32 kTimes = 2;

}  // namespace

bool isShadowAtlas(const SDL_GPUTextureCreateInfo &info) {
    constexpr Uint32 kHeight = kSunMapTexels;
    constexpr Uint32 kWidth = 3072;              // the sharp map and the coarse one
    constexpr Uint32 kWithMachine = 5120;        // and the machine's between them
    constexpr SDL_GPUTextureUsageFlags kUsage =  // drawn into as depth, and read
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    return info.height == kHeight && (info.width == kWidth || info.width == kWithMachine) &&
           (info.usage & kUsage) == kUsage;
}

bool ShadowAtlas::runStarts(bool wanted) {
    twins_.settle();
    if (!wanted && twins_.count() != 0) {
        twins_.stop();  // turned off: its memory goes back
        logged_ = false;
    }
    wanted_ = wanted && !gaveUp_;
    doubling_ = wanted_ && texelKnown_;
    inPass_ = false;
    return doubling_;
}

void ShadowAtlas::runEnds() {
    wanted_ = false;
    doubling_ = false;
    inPass_ = false;
}

// A choice of the player's that cannot be done here: said once, and the game's own size from the next run on. The rest
// of this one is drawn as it began.
void ShadowAtlas::giveUp(const char *why) {
    if (!std::exchange(gaveUp_, true)) {
        log::info("sharper shadows: the shadow maps keep the game's size: {}", why);
    }
}

std::span<const std::byte> ShadowAtlas::constants(std::span<const std::byte> given, bool forPixels) {
    if (!wanted_ || given.size() != sizeof block_) {
        return given;
    }
    const std::span floats(reinterpret_cast<const float *>(given.data()), kViewBlockFloats);
    if (!doubling_) {
        texelKnown_ = texelKnown_ || (forPixels && countsShadowTexels(floats));
        return given;
    }
    return forPixels && forTwiceTheTexels(floats, block_) ? std::as_bytes(std::span(block_)) : given;
}

void ShadowAtlas::passBegins(std::span<SDL_GPUColorTargetInfo> targets, SDL_GPUDepthStencilTargetInfo *depth) {
    inPass_ = false;
    if (!doubling_ || !targets.empty() || depth == nullptr || depth->texture == nullptr) {
        return;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(depth->texture);
    if (!isShadowAtlas(info)) {
        return;
    }
    SDL_GPUTexture *const twice =
        twins_.twinOf(depth->texture, ImageSize{.width = info.width * kTimes, .height = info.height * kTimes});
    if (twice == nullptr) {
        // This frame's shadows are looked up in the game's image with the copy's texels: a frame of rougher edges.
        giveUp("no memory for them at twice the size");
        return;
    }
    depth->texture = twice;
    depth->cycle = false;  // drawn into in this command buffer only: several of each would be kept
    inPass_ = true;
    if (!std::exchange(logged_, true)) {
        constexpr double kBytesPerMb = 1024.0 * 1024.0;
        log::info("sharper shadows: the game's shadow maps drawn at {} x {} instead of {} x {} ({:.0f} MB)",
                  info.width * kTimes, info.height * kTimes, info.width, info.height,
                  static_cast<double>(twins_.bytes()) / kBytesPerMb);
    }
}

SDL_GPUTexture *ShadowAtlas::read(SDL_GPUTexture *texture) {
    SDL_GPUTexture *const twice = doubling_ ? twins_.existing(texture) : nullptr;
    return twice != nullptr ? twice : texture;
}

// The game only draws and reads its shadow maps, as the census of its runs shows.
void ShadowAtlas::moved(const SDL_GPUTexture *texture) {
    if (doubling_ && twins_.existing(texture) != nullptr) {
        giveUp("the game copies them");
    }
}

void ShadowAtlas::scale(SDL_GPUViewport &viewport) const {
    if (!inPass_) {
        return;
    }
    constexpr auto kLarger = static_cast<float>(kTimes);
    viewport.x *= kLarger;
    viewport.y *= kLarger;
    viewport.w *= kLarger;
    viewport.h *= kLarger;
}

void ShadowAtlas::scale(SDL_Rect &scissor) const {
    if (!inPass_) {
        return;
    }
    constexpr auto kLarger = static_cast<int>(kTimes);
    scissor.x *= kLarger;
    scissor.y *= kLarger;
    scissor.w *= kLarger;
    scissor.h *= kLarger;
}

}  // namespace dtvr::stereo
