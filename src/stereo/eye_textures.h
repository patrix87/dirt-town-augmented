// eye_textures.h - how the mod's textures for a picture are made, like the image the game draws that picture into.
#pragma once
#include <SDL3/SDL_gpu.h>

namespace dtvr::stereo {

// Whether a texture of the mod can be given to SDL in the place of this image of the game: one flat picture.
inline bool canStandIn(const SDL_GPUTextureCreateInfo &image) {
    return image.type == SDL_GPU_TEXTURETYPE_2D && image.layer_count_or_depth == 1 &&
           image.sample_count == SDL_GPU_SAMPLECOUNT_1;
}

// How the mod's texture for an eye is made, for a picture in this image of the game.
inline SDL_GPUTextureCreateInfo eyeTextureLike(const SDL_GPUTextureCreateInfo &image) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = image.format;
    info.width = image.width;
    info.height = image.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    if (canStandIn(image)) {
        // Whatever the game does with its image, it can do with this one.
        info.usage = image.usage;
        info.num_levels = image.num_levels;
    }
    // To be sampled: SDL then leaves it in the ALL_SHADER_RESOURCE state the headset expects, after each use.
    info.usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    return info;
}

inline bool isSameTexture(const SDL_GPUTextureCreateInfo &one, const SDL_GPUTextureCreateInfo &other) {
    return one.type == other.type && one.format == other.format && one.usage == other.usage &&
           one.width == other.width && one.height == other.height &&
           one.layer_count_or_depth == other.layer_count_or_depth && one.num_levels == other.num_levels &&
           one.sample_count == other.sample_count;
}

}  // namespace dtvr::stereo
