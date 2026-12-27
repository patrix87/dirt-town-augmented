// mirror_twins.cpp - which of the mirrors' images the eyes differ in, and the game's copies of them made twice.
#include "stereo/mirror_twins.h"
#include <algorithm>
#include "mod/game_gpu.h"

namespace dtvr::stereo {

void MirrorTwins::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    constexpr std::size_t kUsualImages = 8;  // room made once: the game has five
    sdl_ = sdl;
    twins_.start(device, sdl);
    apart_.reserve(kUsualImages);
}

void MirrorTwins::stop() {
    apart_.clear();
    twins_.stop();
}

void MirrorTwins::runStarts() {
    apart_.clear();
    twins_.settle();
}

SDL_GPUTexture *MirrorTwins::existing(const SDL_GPUTexture *source) const {
    return std::ranges::find(apart_, source) != apart_.end() ? twins_.existing(source) : nullptr;
}

SDL_GPUTexture *MirrorTwins::drawnInto(const SDL_GPUTexture *source) {
    SDL_GPUTexture *const twin = twins_.twinOf(source);
    if (twin != nullptr && std::ranges::find(apart_, source) == apart_.end()) {
        apart_.push_back(source);
    }
    return twin;
}

void MirrorTwins::shared(const SDL_GPUTexture *source) {
    std::erase(apart_, source);
}

void MirrorTwins::allShared() {
    apart_.clear();
}

bool MirrorTwins::copied(SDL_GPUCopyPass *pass, const TextureCopy &copy) {
    SDL_GPUTexture *const from = existing(copy.from.texture);
    SDL_GPUTexture *into = existing(copy.into.texture);
    if (from == nullptr && into == nullptr) {
        return true;  // the same for both eyes before and after
    }
    if (into == nullptr) {
        const SDL_GPUTextureCreateInfo &info = textureInfo(copy.into.texture);
        if (info.layer_count_or_depth != 1 || info.num_levels != 1) {
            return false;
        }
        into = drawnInto(copy.into.texture);
        if (into == nullptr) {
            return false;
        }
        const SDL_GPUTextureLocation all{
            .texture = copy.into.texture, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
        SDL_GPUTextureLocation twin = all;
        twin.texture = into;
        sdl_.SDL_CopyGPUTextureToTexture(pass, &all, &twin, info.width, info.height, 1, false);
    }
    SDL_GPUTextureLocation part = copy.from;
    part.texture = from != nullptr ? from : copy.from.texture;
    SDL_GPUTextureLocation place = copy.into;
    place.texture = into;
    sdl_.SDL_CopyGPUTextureToTexture(pass, &part, &place, copy.width, copy.height, copy.depth, false);
    return true;
}

}  // namespace dtvr::stereo
