// mirror_fit.cpp - how much a mirror shows the driver, and the width that evens a machine's outside mirrors out.
#include "stereo/mirror_fit.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dtvr::stereo {
namespace {

// In proportion to the angle a glass of the same size shows at this width.
double shows(double width, const MirrorSight &sight) {
    return sight.squareCosine * (width - 1.0 + sight.nearness);
}

bool farFrom(const MirrorSight &now, const MirrorSight &kept) {
    constexpr double kMost = 0.1;  // of the value kept
    return std::fabs(now.squareCosine - kept.squareCosine) > kMost * kept.squareCosine ||
           std::fabs(now.nearness - kept.nearness) > kMost * kept.nearness;
}

}  // namespace

std::optional<MirrorSight> sightOf(const MirrorGlass &glass, const Vector3 &cameraFromSeat) {
    constexpr double kLeastCosine = 0.2;     // 78 degrees aslant
    constexpr double kLeastDistance = 0.05;  // metres
    const Vector3 fromEyes = glass.centre + cameraFromSeat;
    const double distance = std::sqrt(dot(fromEyes, fromEyes));
    const double ahead = -dot(fromEyes, glass.normal);
    if (!(ahead > kLeastDistance) || !(ahead > kLeastCosine * distance)) {
        return std::nullopt;
    }
    const double cosine = ahead / distance;
    return MirrorSight{.squareCosine = cosine * cosine, .nearness = 1.0 / ahead};
}

double fittedWidth(double width, const MirrorSight &glass, const MirrorSight &widest) {
    constexpr double kMostWider = 2.0;
    const double asMuch = shows(width, widest) / glass.squareCosine + 1.0 - glass.nearness;
    return std::clamp(asMuch, width, width * kMostWider);
}

bool MirrorFits::learn(const MirrorGlass &glass, const MirrorTurns &turns) {
    const MirrorPlace place = placeOf(glass, turns.right, turns.cameraFromSeat);
    if (place == MirrorPlace::centre) {
        return false;
    }
    const std::optional<MirrorSight> sight = sightOf(glass, turns.cameraFromSeat);
    std::optional<MirrorSight> &kept = sights_.at(static_cast<std::size_t>(place));
    if (!sight || (kept && !farFrom(*sight, *kept))) {
        return false;
    }
    kept = sight;
    return true;
}

double MirrorFits::widthOf(MirrorPlace place, double width) const {
    const std::optional<MirrorSight> &own = sights_.at(static_cast<std::size_t>(place));
    if (!own) {
        return width;
    }
    MirrorSight widest = *own;
    for (const std::optional<MirrorSight> &other : sights_) {
        if (other && shows(width, *other) > shows(width, widest)) {
            widest = *other;
        }
    }
    return fittedWidth(width, *own, widest);
}

}  // namespace dtvr::stereo
