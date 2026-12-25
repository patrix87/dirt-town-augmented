// shadow_probe.cpp - where the game's shadow maps lie around a camera, read from its shader constants: for the log.
#include "stereo/shadow_probe.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include "stereo/game_camera.h"

namespace dtvr::stereo {
namespace {

constexpr std::size_t kMatrixFloats = 16;
constexpr std::size_t kRowFloats = 4;
constexpr std::size_t kViewAt = 48;           // the view: from the world's axes to the camera's
constexpr std::size_t kPartBlockFloats = 20;  // the block of the game's vehicle parts: a matrix and four numbers
constexpr double kDegrees = 180.0 / std::numbers::pi;  // per radian
constexpr double kLeast = 1e-9;

// Row `row` of the matrix at `place`, without its last column: how that output grows along the world's axes.
Vector3 rowAt(std::span<const float> block, std::size_t place, std::size_t row) {
    return {static_cast<double>(block[place + row]), static_cast<double>(block[place + kRowFloats + row]),
            static_cast<double>(block[place + 2 * kRowFloats + row])};
}

double length(const Vector3 &vector) {
    return std::sqrt(dot(vector, vector));
}

// sun: the direction to it, of length 1.
ShadowMap readMap(std::span<const float> block, std::size_t place, const Vector3 &sun, bool used) {
    ShadowMap map{.used = used};
    // The camera is where the positions are counted from, so its place in the map is the matrix's last column.
    const auto last = [&block, place](std::size_t row) {
        return static_cast<double>(block[place + 3 * kRowFloats + row]);
    };
    const double scale = last(3);
    const double across = length(rowAt(block, place, 0));
    const Vector3 deeper = rowAt(block, place, 2);
    if (!used || std::fabs(scale) < kLeast || across < kLeast || length(deeper) < kLeast) {
        map.used = false;
        return map;
    }
    map.widthM = 2.0 * std::fabs(scale) / across;
    map.depthM = std::fabs(scale) / length(deeper);
    map.x = last(0) / scale;
    map.y = last(1) / scale;
    map.depth = last(2) / scale;
    // Towards the sun the depth falls; the map ends where it reaches 0.
    const double perMetre = -dot(deeper, sun) / scale;
    map.reachM = perMetre > kLeast ? map.depth / perMetre : 0.0;
    return map;
}

bool same(std::span<const float> lhs, std::span<const float> rhs) {
    constexpr float kRelative = 1e-5f;
    return std::ranges::equal(lhs, rhs, [](float one, float other) {
        return std::fabs(one - other) <= kRelative * std::max(1.0f, std::fabs(one));
    });
}

// A light's matrix has no perspective, a camera's has: its last row then takes from the place.
bool isLight(std::span<const float> matrix) {
    constexpr float kNone = 1e-6f;
    return std::fabs(matrix[3]) < kNone && std::fabs(matrix[kRowFloats + 3]) < kNone &&
           std::fabs(matrix[2 * kRowFloats + 3]) < kNone && std::fabs(matrix[3 * kRowFloats + 3]) > kNone;
}

}  // namespace

std::optional<ShadowMaps> readShadowMaps(std::span<const float> viewBlock) {
    if (viewBlock.size() != kViewBlockFloats) {
        return std::nullopt;
    }
    const Vector3 toSun{static_cast<double>(viewBlock[kSunAt]), static_cast<double>(viewBlock[kSunAt + 1]),
                        static_cast<double>(viewBlock[kSunAt + 2])};
    const double distance = length(toSun);
    if (!(distance > kLeast)) {
        return std::nullopt;
    }
    const Vector3 sun = toSun * (1.0 / distance);
    ShadowMaps maps;
    // In the camera's axes: x to the right, z backwards.
    const double right = dot(rowAt(viewBlock, kViewAt, 0), sun);
    const double back = dot(rowAt(viewBlock, kViewAt, 2), sun);
    maps.sunLeftDegrees = std::atan2(-right, -back) * kDegrees;
    maps.sunUpDegrees = std::asin(std::clamp(sun.y, -1.0, 1.0)) * kDegrees;
    maps.sunMap = readMap(viewBlock, kSunLightAt, sun, true);
    maps.farMap = readMap(viewBlock, kFarLightAt, sun, viewBlock[kFarShadowAt] > 0.0f);
    maps.cabMap = readMap(viewBlock, kCabLightAt, sun, viewBlock[kCabShadowAt + 1] > 0.0f);
    if (maps.cabMap.used) {
        const double middle = static_cast<double>(viewBlock[kCabBoxAt]);
        const double half = std::max(std::fabs(static_cast<double>(viewBlock[kCabBoxAt + 1])), kLeast);
        maps.cabBox = std::max(
            {std::fabs(maps.cabMap.x), std::fabs(maps.cabMap.y), std::fabs(maps.cabMap.depth - middle) / half});
    }
    return maps;
}

void ShadowWatch::start(const ShadowView &view) {
    view_ = view;
    count_ = 0;
    maps_.reset();
    watching_ = true;
}

void ShadowWatch::stop() {
    watching_ = false;
}

bool ShadowWatch::complete() const {
    return !watching_ && maps_.has_value();
}

void ShadowWatch::note(std::span<const float> matrix) {
    if (!isLight(matrix)) {
        return;
    }
    const std::span seen = std::span(lights_).first(count_);
    const bool known = std::ranges::any_of(seen, [matrix](const Matrix4 &light) { return same(light, matrix); });
    if (!known && count_ < lights_.size()) {
        std::ranges::copy(matrix, lights_.at(count_).begin());
        count_++;
    }
}

void ShadowWatch::vertexBlock(std::span<const float> block) {
    if (!watching_) {
        return;
    }
    if (block.size() == kPartBlockFloats) {
        note(block.first(kMatrixFloats));
    } else if (block.size() == kViewBlockFloats) {
        note(block.subspan(kSunLightAt, kMatrixFloats));
    }
}

void ShadowWatch::pixelView(std::span<const float> viewBlock) {
    if (!watching_ || maps_) {
        return;
    }
    maps_ = readShadowMaps(viewBlock);
    if (maps_) {
        constexpr std::array kPlaces{kSunLightAt, kFarLightAt, kCabLightAt};
        for (std::size_t i = 0; i < kPlaces.size(); i++) {
            std::ranges::copy(viewBlock.subspan(kPlaces.at(i), kMatrixFloats), ofView_.at(i).begin());
        }
    }
}

const std::optional<ShadowMaps> &ShadowWatch::maps() const {
    return maps_;
}

std::size_t ShadowWatch::lights() const {
    return count_;
}

std::size_t ShadowWatch::lightsOfView() const {
    if (!maps_) {
        return 0;
    }
    const std::span seen = std::span(lights_).first(count_);
    return static_cast<std::size_t>(std::ranges::count_if(seen, [this](const Matrix4 &light) {
        return std::ranges::any_of(ofView_, [&light](const Matrix4 &view) { return same(light, view); });
    }));
}

}  // namespace dtvr::stereo
