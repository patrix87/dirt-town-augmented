// eye_twins.cpp - making, finding and releasing the other eye's copies of the game's images.
#include "stereo/eye_twins.h"
#include <algorithm>
#include "mod/game_gpu.h"
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

constexpr std::size_t kUsualTwins = 64;  // room made once: the game has some tens of images of the eye

bool sameTexture(const SDL_GPUTextureCreateInfo &one, const SDL_GPUTextureCreateInfo &other) {
    return one.type == other.type && one.format == other.format && one.usage == other.usage &&
           one.width == other.width && one.height == other.height &&
           one.layer_count_or_depth == other.layer_count_or_depth && one.num_levels == other.num_levels &&
           one.sample_count == other.sample_count;
}

}  // namespace

void EyeTwins::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
    twins_.reserve(kUsualTwins);
    const std::scoped_lock lock(releasedLock_);
    released_.reserve(kUsualTwins);
}

void EyeTwins::stop() {
    while (!twins_.empty()) {
        drop(twins_.size() - 1);
    }
}

void EyeTwins::drop(std::size_t index) {
    const Twin twin = twins_.at(index);
    if (twin.owned && twin.twin != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, twin.twin);
    }
    twins_.erase(twins_.begin() + static_cast<std::ptrdiff_t>(index));
    holds_ = !twins_.empty();
}

SDL_GPUTexture *EyeTwins::existing(const SDL_GPUTexture *source) const {
    if (source == nullptr) {
        return nullptr;
    }
    const auto found = std::ranges::find(twins_, source, &Twin::source);
    return found != twins_.end() ? found->twin : nullptr;
}

SDL_GPUTexture *EyeTwins::twinOf(const SDL_GPUTexture *source, std::optional<ImageSize> size) {
    if (source == nullptr || device_ == nullptr) {
        return nullptr;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(source);
    const ImageSize wanted = size.value_or(ImageSize{.width = info.width, .height = info.height});
    const auto found = std::ranges::find(twins_, source, &Twin::source);
    if (found != twins_.end()) {
        if (!found->owned || (found->size == wanted && sameTexture(found->info, info))) {
            return found->twin;
        }
        // Another texture of the game's at that address, or another size wanted.
        drop(static_cast<std::size_t>(found - twins_.begin()));
    }
    SDL_GPUTextureCreateInfo made = info;
    made.props = 0;  // a name or the like of the game's is not the twin's
    made.width = wanted.width;
    made.height = wanted.height;
    SDL_GPUTexture *const twin = sdl_.SDL_CreateGPUTexture(device_, &made);
    if (twin == nullptr) {
        log::info("stereo: no copy of {} x {} pixels of a {} x {} image of the eye (format {}): {}", made.width,
                  made.height, info.width, info.height, static_cast<int>(info.format), sdl_.SDL_GetError());
        return nullptr;
    }
    const std::uint64_t bytes =
        sdl_.SDL_CalculateGPUTextureFormatSize(info.format, made.width, made.height, info.layer_count_or_depth);
    twins_.push_back({.source = source, .twin = twin, .info = info, .size = wanted, .bytes = bytes, .owned = true});
    holds_ = true;
    return twin;
}

void EyeTwins::standIn(const SDL_GPUTexture *source, SDL_GPUTexture *texture) {
    if (source == nullptr || texture == nullptr) {
        return;
    }
    const auto found = std::ranges::find(twins_, source, &Twin::source);
    if (found != twins_.end() && !found->owned && found->twin == texture) {
        return;  // as it was: nearly every frame
    }
    forget(texture);  // it stands for one source only: two images of the game must not share a twin
    const auto again = std::ranges::find(twins_, source, &Twin::source);
    if (again != twins_.end()) {
        drop(static_cast<std::size_t>(again - twins_.begin()));
    }
    twins_.push_back(
        {.source = source, .twin = texture, .info = textureInfo(source), .size = {}, .bytes = 0, .owned = false});
    holds_ = true;
}

void EyeTwins::forget(const SDL_GPUTexture *texture) {
    std::erase_if(twins_, [texture](const Twin &twin) { return !twin.owned && twin.twin == texture; });
    holds_ = !twins_.empty();
}

void EyeTwins::released(const SDL_GPUTexture *texture) {
    if (!holds_) {
        return;  // else the list would grow while nothing settles it
    }
    const std::scoped_lock lock(releasedLock_);
    released_.push_back(texture);
    anyReleased_.store(true, std::memory_order_release);
}

void EyeTwins::settle() {
    if (!anyReleased_.load(std::memory_order_acquire)) {
        return;
    }
    const std::scoped_lock lock(releasedLock_);
    anyReleased_.store(false, std::memory_order_relaxed);
    for (const SDL_GPUTexture *texture : released_) {
        const auto found = std::ranges::find(twins_, texture, &Twin::source);
        if (found != twins_.end()) {
            drop(static_cast<std::size_t>(found - twins_.begin()));
        }
    }
    released_.clear();
}

std::size_t EyeTwins::count() const {
    return static_cast<std::size_t>(std::ranges::count(twins_, true, &Twin::owned));
}

std::uint64_t EyeTwins::bytes() const {
    std::uint64_t sum = 0;
    for (const Twin &twin : twins_) {
        sum += twin.bytes;
    }
    return sum;
}

}  // namespace dtvr::stereo
