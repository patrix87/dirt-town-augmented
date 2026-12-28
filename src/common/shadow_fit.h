// shadow_fit.h - where the game's sharp shadow map lies around the player, and how much it covers.
// The game draws the sun's shadows into a sharp map of 120 m by 120 m (its setting shadow.extent, 2048 texels across)
// and a coarse one of 600 m (1024 texels). It puts the sharp one's middle half its width ahead of where its camera
// looks, 60 m, so with a level look the player stands on its very edge: what is beside and behind has the coarse map's
// shadows, and as the head turns, the sharp square turns with it over the world, as if the shadows were drawn finer
// where one looks (product owner, 2026-12-27). On a monitor its edges are mostly out of the picture.
// No platform calls.
#pragma once
#include <array>
#include <cstddef>

namespace dtvr {

// As the game asks for one of its maps' matrices (docs/game-memory.md, "The sun's shadow maps").
struct ShadowFit {
    std::array<double, 3> centre{};  // of the map, world metres
    float extentM = 0.0F;            // across it
    int texels = 0;                  // across it: the map's middle moves by whole texels, or its shadows would crawl
};

// What the mod wants of the sharp map in a run of the game's renderer.
struct ShadowWish {
    bool aroundPlayer = false;  // its middle at the camera, wherever it looks; else the game's own way
    bool twice = false;         // twice as wide and high in metres and in texels (src/stereo/shadow_atlas.h)
};

constexpr int kSunMapTexels = 2048;

// Whether these are the sharp map's numbers. The game asks for its matrix with the light's camera twice the map's width
// back from its middle; the machine's own map, of as many texels, has its 30 m back, and the coarse map fewer texels.
constexpr bool isSunMap(float extentM, float backM, int texels) {
    return texels == kSunMapTexels && extentM > 0.0F && backM == 2.0F * extentM;
}

// The sharp map as the mod wants it. camera: the one the renderer draws from, world metres.
constexpr ShadowFit wantedFit(const ShadowFit &game, const std::array<double, 3> &camera, const ShadowWish &wish) {
    ShadowFit fit = game;
    if (wish.aroundPlayer) {
        fit.centre = camera;
    }
    if (wish.twice) {
        fit.extentM *= 2.0F;
        fit.texels *= 2;
    }
    return fit;
}

}  // namespace dtvr
