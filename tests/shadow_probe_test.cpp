// shadow_probe_test.cpp - reading where the game's shadow maps lie around a camera from its view block.
#include "test.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>
#include "stereo/game_camera.h"
#include "stereo/shadow_probe.h"

using dtvr::Matrix4;
using dtvr::Vector3;

namespace {

constexpr double kTolerance = 1e-3;
constexpr std::size_t kViewAt = 48;
constexpr std::size_t kPartBlockFloats = 20;

// A shadow map as a light's matrix describes it.
struct Map {
    double widthM = 0.0;
    double depthM = 0.0;
    double x = 0.0;      // the camera's place in it
    double depth = 0.0;  // the camera's
};

constexpr Map kSunMap{.widthM = 100.0, .depthM = 400.0, .x = 0.25, .depth = 0.5};
constexpr Map kFarMap{.widthM = 1000.0, .depthM = 800.0, .x = 0.0, .depth = 0.25};
constexpr Map kCabMap{.widthM = 8.0, .depthM = 20.0, .x = 0.5, .depth = 0.6};
constexpr Map kMovedMap{.widthM = 100.0, .depthM = 400.0, .x = 0.26, .depth = 0.5};
constexpr float kCabBoxMiddle = 0.5f;  // depth
constexpr float kCabBoxHalf = 0.25f;
constexpr double kSunLeftDegrees = 90.0;
constexpr double kSunUpDegrees = 45.0;

bool close(double value, double wanted) {
    return std::fabs(value - wanted) < kTolerance;
}

// A light's matrix for a sun to the left of a camera that looks along -z, 45 degrees up, with the camera at (x, 0) in
// its map.
Matrix4 lightMatrix(const Map &map) {
    const double widthM = map.widthM;
    const double depthM = map.depthM;
    const double x = map.x;
    const double depth = map.depth;
    const double slant = std::sqrt(0.5);
    const Vector3 across{0.0, 0.0, 2.0 / widthM};
    const Vector3 upwards{slant * 2.0 / widthM, slant * 2.0 / widthM, 0.0};
    const Vector3 deeper{slant / depthM, -slant / depthM, 0.0};  // away from the sun at (-1, 1, 0)
    const auto narrow = [](double value) {
        return static_cast<float>(value);
    };
    return {narrow(across.x), narrow(upwards.x),
            narrow(deeper.x), 0.0f,
            narrow(across.y), narrow(upwards.y),
            narrow(deeper.y), 0.0f,
            narrow(across.z), narrow(upwards.z),
            narrow(deeper.z), 0.0f,
            narrow(x),        0.0f,
            narrow(depth),    1.0f};
}

std::vector<float> viewBlock() {
    std::vector<float> block(dtvr::stereo::kViewBlockFloats, 0.0f);
    constexpr Matrix4 kNoTurn{1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                              0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    std::ranges::copy(kNoTurn, block.begin() + kViewAt);
    block[dtvr::stereo::kSunAt] = -2.0f;
    block[dtvr::stereo::kSunAt + 1] = 2.0f;
    std::ranges::copy(lightMatrix(kSunMap), block.begin() + dtvr::stereo::kSunLightAt);
    std::ranges::copy(lightMatrix(kFarMap), block.begin() + dtvr::stereo::kFarLightAt);
    std::ranges::copy(lightMatrix(kCabMap), block.begin() + dtvr::stereo::kCabLightAt);
    return block;
}

}  // namespace

TEST(shadow_maps_are_read_from_the_view_block) {
    std::vector<float> block = viewBlock();
    const auto maps = dtvr::stereo::readShadowMaps(block);
    CHECK(maps.has_value());
    if (!maps) {
        return;
    }
    CHECK(close(maps->sunLeftDegrees, kSunLeftDegrees) && close(maps->sunUpDegrees, kSunUpDegrees));
    CHECK(maps->sunMap.used && close(maps->sunMap.widthM, kSunMap.widthM) &&
          close(maps->sunMap.depthM, kSunMap.depthM));
    CHECK(close(maps->sunMap.x, kSunMap.x) && close(maps->sunMap.y, 0.0) && close(maps->sunMap.depth, kSunMap.depth));
    // The part of the map's depth that lies between the camera and the sun.
    CHECK(close(maps->sunMap.reachM, kSunMap.depth * kSunMap.depthM));
    CHECK(!maps->farMap.used && !maps->cabMap.used);

    block[dtvr::stereo::kFarShadowAt] = 1.0f;
    block[dtvr::stereo::kCabShadowAt + 1] = 1.0f;
    block[dtvr::stereo::kCabBoxAt] = kCabBoxMiddle;
    block[dtvr::stereo::kCabBoxAt + 1] = kCabBoxHalf;
    const auto all = dtvr::stereo::readShadowMaps(block);
    CHECK(all && all->farMap.used && close(all->farMap.reachM, kFarMap.depth * kFarMap.depthM));
    // In the box: sideways the camera is farther out than in depth.
    CHECK(all && all->cabMap.used && close(all->cabBox, kCabMap.x));
}

TEST(shadow_maps_need_a_view_block_with_a_sun) {
    std::vector<float> block = viewBlock();
    CHECK(!dtvr::stereo::readShadowMaps(std::span(block).first(block.size() - 1)));
    block[dtvr::stereo::kSunAt] = 0.0f;
    block[dtvr::stereo::kSunAt + 1] = 0.0f;
    CHECK(!dtvr::stereo::readShadowMaps(block));
}

TEST(light_matrices_of_the_maps_are_compared_with_the_pixels) {
    const std::vector<float> view = viewBlock();
    std::array<float, kPartBlockFloats> parts{};
    dtvr::stereo::ShadowWatch watch;
    // Nothing is taken before the renderer starts.
    std::ranges::copy(lightMatrix(kSunMap), parts.begin());
    watch.vertexBlock(parts);
    CHECK(watch.lights() == 0);
    watch.start();
    // The sun's map, twice, and the cab's: two different ones.
    watch.vertexBlock(parts);
    watch.vertexBlock(view);
    std::ranges::copy(lightMatrix(kCabMap), parts.begin());
    watch.vertexBlock(parts);
    // A camera's matrix, with perspective, is not a light's.
    parts[3] = 1.0f;
    watch.vertexBlock(parts);
    // A map drawn for another place than the pixels look it up for.
    std::ranges::copy(lightMatrix(kMovedMap), parts.begin());
    watch.vertexBlock(parts);
    CHECK(watch.lights() == 3 && watch.lightsOfView() == 0 && !watch.maps());
    watch.pixelView(view);
    CHECK(!watch.complete());
    watch.stop();
    CHECK(watch.complete() && watch.maps().has_value() && watch.lightsOfView() == 2);
    watch.start();
    CHECK(watch.lights() == 0 && !watch.maps() && !watch.complete());
}
