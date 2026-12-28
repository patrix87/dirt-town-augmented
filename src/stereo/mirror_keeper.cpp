// mirror_keeper.cpp - the copies between the game's image of the mirrors and those the mod keeps.
#include "stereo/mirror_keeper.h"
#include <algorithm>
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"

namespace dtvr::stereo {

void MirrorKeeper::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
}

void MirrorKeeper::release() {
    for (SDL_GPUTexture *&texture : kept_) {
        if (texture != nullptr) {
            sdl_.SDL_ReleaseGPUTexture(device_, texture);
            texture = nullptr;
        }
    }
    rota_.forget();
}

void MirrorKeeper::stop() {
    release();
    gaveUp_ = false;
}

void MirrorKeeper::runStarts(const MirrorViewers &viewers, ImageSize scene, const MirrorTwins &twins) {
    if (scene.width != scene_.width || scene.height != scene_.height) {
        scene_ = scene;
        rota_.forget();
    }
    viewers_ = viewers;
    twins_ = &twins;
}

void MirrorKeeper::listed(std::span<const gamedata::ListedMirror> mirrors, std::uint32_t side) {
    if (side != side_) {
        release();
        side_ = side;
    }
    if (mirrors.size() < 2 || gaveUp_) {
        rota_.forget();  // drawn in every run: no picture is kept
        return;
    }
    std::array<MirrorGlass, gamedata::kMostListed> glasses{};
    const std::size_t count = std::min(mirrors.size(), glasses.size());
    for (std::size_t i = 0; i < count; i++) {
        glasses.at(i) = {.centre = mirrors[i].centre, .normal = mirrors[i].normal};
    }
    rota_.listed(std::span(glasses).first(count), viewers_);
}

bool MirrorKeeper::draws(std::size_t mirror) const {
    return rota_.count() == 0 || rota_.draws(mirror);
}

// The texture this viewer's pictures are kept in, made like the game's image the first time.
bool MirrorKeeper::prepare(const SDL_GPUTexture *pictures, std::size_t viewer) {
    SDL_GPUTexture *&texture = kept_.at(viewer);
    if (texture != nullptr) {
        return true;
    }
    SDL_GPUTextureCreateInfo info = textureInfo(pictures);
    if (info.height != side_ || info.width < side_ || info.layer_count_or_depth != 1 || info.num_levels != 1) {
        return false;
    }
    info.props = 0;
    info.width = side_ * static_cast<Uint32>(kKeptMirrors);
    texture = sdl_.SDL_CreateGPUTexture(device_, &info);
    return texture != nullptr;
}

void MirrorKeeper::copy(SDL_GPUCopyPass *pass, const Place &from, const Place &into) const {
    const auto locationOf = [this](const Place &place) {
        return SDL_GPUTextureLocation{.texture = place.texture,
                                      .mip_level = 0,
                                      .layer = 0,
                                      .x = static_cast<Uint32>(place.index) * side_,
                                      .y = 0,
                                      .z = 0};
    };
    const SDL_GPUTextureLocation source = locationOf(from);
    const SDL_GPUTextureLocation target = locationOf(into);
    sdl_.SDL_CopyGPUTextureToTexture(pass, &source, &target, side_, side_, 1, false);
}

bool MirrorKeeper::drawn(std::size_t mirror, SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) {
    const std::size_t place = rota_.placeOf(mirror);
    const bool ready = !gaveUp_ && pictures != nullptr && place != kNoMirror && prepare(pictures, viewers_.first) &&
                       (!viewers_.other || prepare(pictures, *viewers_.other));
    SDL_GPUCopyPass *const pass = ready ? sdl_.SDL_BeginGPUCopyPass(commands) : nullptr;
    if (pass == nullptr) {
        rota_.forget();
        if (!std::exchange(gaveUp_, true)) {
            log::info("mirrors: their pictures cannot be kept; each is drawn in every frame ({})", sdl_.SDL_GetError());
        }
        return false;
    }
    copy(pass, {.texture = pictures}, {.texture = kept_.at(viewers_.first), .index = place});
    if (viewers_.other) {
        SDL_GPUTexture *const twin = twins_->existing(pictures);  // none: both see the game's
        copy(pass, {.texture = twin != nullptr ? twin : pictures},
             {.texture = kept_.at(*viewers_.other), .index = place});
    }
    sdl_.SDL_EndGPUCopyPass(pass);
    rota_.drew(mirror);
    return true;
}

void MirrorKeeper::allDrawn(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) {
    SDL_GPUCopyPass *const pass = sdl_.SDL_BeginGPUCopyPass(commands);
    if (pass == nullptr) {
        return;
    }
    const auto putBack = [&](std::size_t viewer, SDL_GPUTexture *into) {
        for (std::size_t i = 0; i < rota_.count(); i++) {
            copy(pass, {.texture = kept_.at(viewer), .index = rota_.placeOf(i)}, {.texture = into, .index = i});
        }
    };
    putBack(viewers_.first, pictures);
    if (viewers_.other) {
        if (SDL_GPUTexture *const twin = twins_->existing(pictures); twin != nullptr) {
            putBack(*viewers_.other, twin);
        }
    }
    sdl_.SDL_EndGPUCopyPass(pass);
}

}  // namespace dtvr::stereo
