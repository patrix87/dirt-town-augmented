// mirror_pass.cpp - the mod's change of a mirror's picture, put into the game's blocks of shader constants.
#include "stereo/mirror_pass.h"
#include <algorithm>
#include <cmath>

namespace dtvr::stereo {
namespace {

constexpr std::size_t kMatrixFloats = 16;
constexpr std::size_t kRowFloats = 4;  // shader constants are laid out in rows of four floats

Matrix4 matrixAt(std::span<const float> block, std::size_t place) {
    Matrix4 matrix{};
    std::ranges::copy(block.subspan(place, kMatrixFloats), matrix.begin());
    return matrix;
}

}  // namespace

MirrorPass::MirrorPass(const ViewMatrices &mirror, const MirrorChange &change)
    : from_(mirror.viewProjection), fromInverse_(mirror.inverse),
      with_(multiply(mirror.viewProjection, change.transform)), withInverse_(multiply(change.inverse, mirror.inverse)),
      correction_(multiply(with_, mirror.inverse)) {}

// The last row of M's inverse times the matrix: (0, 0, 0, 1) for M times an object's place, which has no perspective.
bool MirrorPass::isDerived(std::span<const float> matrix) const {
    constexpr double kTolerance = 1e-3;
    double size = 0.0;
    for (std::size_t column = 0; column < kRowFloats; column++) {
        double last = 0.0;
        for (std::size_t k = 0; k < kRowFloats; k++) {
            last += static_cast<double>(fromInverse_.at(k * kRowFloats + kRowFloats - 1)) *
                    static_cast<double>(matrix[column * kRowFloats + k]);
        }
        const double wanted = column == kRowFloats - 1 ? 1.0 : 0.0;
        if (std::fabs(last - wanted) > kTolerance) {
            return false;
        }
        size += std::fabs(static_cast<double>(matrix[column * kRowFloats + 3]));
    }
    return size > kTolerance;  // not empty
}

std::size_t MirrorPass::apply(std::span<const float> block, std::span<float> out, bool forPixels) const {
    const auto holds = [block](std::size_t place, const Matrix4 &matrix) {
        return std::ranges::equal(block.subspan(place, kMatrixFloats), matrix);
    };
    // The matrices written do not overlap those read after them, so the game's block reads the same as the copy.
    bool copied = out.data() == block.data();
    const auto put = [block, out, &copied](std::size_t place, const Matrix4 &matrix) {
        if (!copied) {
            std::ranges::copy(block, out.begin());
            copied = true;
        }
        std::ranges::copy(matrix, out.subspan(place).begin());
    };
    const bool viewBlock = block.size() == kViewBlockFloats;
    std::size_t changed = 0;
    std::size_t place = 0;
    while (place + kMatrixFloats <= block.size()) {
        if (forPixels && viewBlock && place == 0 && holds(place, from_)) {
            place += kMatrixFloats;  // the pixels' view-projection, kept
            continue;
        }
        if (holds(place, from_)) {
            put(place, with_);
        } else if (holds(place, fromInverse_)) {
            put(place, withInverse_);
        } else if (isDerived(block.subspan(place, kMatrixFloats))) {
            put(place, multiply(correction_, matrixAt(block, place)));
        } else {
            place += kRowFloats;
            continue;
        }
        changed++;
        place += kMatrixFloats;
    }
    return changed;
}

}  // namespace dtvr::stereo
