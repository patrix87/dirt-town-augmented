// sized_images.cpp - the game's passes of the eye's picture drawn into copies of its images of another size.
#include "stereo/sized_images.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include "mod/game_gpu.h"

namespace dtvr::stereo {
namespace {

constexpr std::size_t kMostTargets = 4;  // SDL's: colour images of a pass

ImageSize sizeOf(const SDL_GPUTexture *texture) {
    const SDL_GPUTextureCreateInfo &info = textureInfo(texture);
    return {.width = info.width, .height = info.height};
}

}  // namespace

void SizedImages::runStarts(ImageSize scene, ImageSize wanted) {
    twins_.settle();
    scene_ = scene;
    wanted_ = wanted;
    wider_ = 1.0;
    higher_ = 1.0;
    failed_ = false;
}

// As many times halved as the game's image is of its scene. nullptr when the image is not of the eye, or SDL cannot
// make the copy.
SDL_GPUTexture *SizedImages::copyOf(const SDL_GPUTexture *texture) {
    const std::optional<ImageSize> size = resized(sizeOf(texture), scene_, wanted_);
    return size ? twins_.twinOf(texture, *size) : nullptr;
}

// A pass of the eye's picture gets the copies, all of them or none: a pass draws into images of one size. They are
// drawn into in this command buffer only, so they need no cycling, which would keep several of each.
void SizedImages::passBegins(std::span<SDL_GPUColorTargetInfo> targets, SDL_GPUDepthStencilTargetInfo *depth) {
    wider_ = 1.0;
    higher_ = 1.0;
    std::array<ImageSize, kMostTargets> sizes{};
    if (targets.size() > sizes.size()) {
        failed_ = true;
        return;
    }
    std::ranges::transform(targets, sizes.begin(), [](const SDL_GPUColorTargetInfo &target) {
        return target.texture != nullptr ? sizeOf(target.texture) : ImageSize{};
    });
    const bool hasDepth = depth != nullptr && depth->texture != nullptr;
    const std::optional<ImageSize> depthSize = hasDepth ? std::optional(sizeOf(depth->texture)) : std::nullopt;
    if (passKind(std::span(sizes).first(targets.size()), depthSize, scene_) != PassKind::eye) {
        return;
    }
    std::array<SDL_GPUTexture *, kMostTargets> copies{};
    std::ranges::transform(targets, copies.begin(), [this](const SDL_GPUColorTargetInfo &target) {
        return target.texture != nullptr && target.resolve_texture == nullptr ? copyOf(target.texture) : nullptr;
    });
    const std::span made = std::span(copies).first(targets.size());
    SDL_GPUTexture *const depthCopy = hasDepth ? copyOf(depth->texture) : nullptr;
    if (std::ranges::find(made, nullptr) != made.end() || (hasDepth && depthCopy == nullptr)) {
        failed_ = true;
        return;
    }
    const ImageSize from = depthSize.value_or(sizes.front());
    const ImageSize into = sizeOf(hasDepth ? depthCopy : copies.front());
    wider_ = static_cast<double>(into.width) / from.width;
    higher_ = static_cast<double>(into.height) / from.height;
    for (std::size_t i = 0; i < targets.size(); i++) {
        targets[i].texture = made[i];
        targets[i].cycle = false;
    }
    if (hasDepth) {
        depth->texture = depthCopy;
        depth->cycle = false;
    }
}

SDL_GPUTexture *SizedImages::read(SDL_GPUTexture *texture) {
    SDL_GPUTexture *const copy = twins_.existing(texture);
    return copy != nullptr ? copy : texture;
}

// A copy, a blit, an upload or a compute pass names a place in pixels, which the game's shaders and its own sums have
// for its own size: none of its passes of the eye did in the census of its runs (docs/architecture.md, Eye drawing).
void SizedImages::moved(const SDL_GPUTexture *texture) {
    failed_ = failed_ || twins_.existing(texture) != nullptr;
}

void SizedImages::scale(SDL_GPUViewport &viewport) const {
    viewport.x = static_cast<float>(viewport.x * wider_);
    viewport.y = static_cast<float>(viewport.y * higher_);
    viewport.w = static_cast<float>(viewport.w * wider_);
    viewport.h = static_cast<float>(viewport.h * higher_);
}

// Every pixel that the game's covers a part of.
void SizedImages::scale(SDL_Rect &scissor) const {
    const auto first = [](int place, double larger) {
        return static_cast<int>(std::floor(place * larger));
    };
    const auto end = [](int place, double larger) {
        return static_cast<int>(std::ceil(place * larger));
    };
    const int x = first(scissor.x, wider_);
    const int y = first(scissor.y, higher_);
    scissor.w = end(scissor.x + scissor.w, wider_) - x;
    scissor.h = end(scissor.y + scissor.h, higher_) - y;
    scissor.x = x;
    scissor.y = y;
}

}  // namespace dtvr::stereo
