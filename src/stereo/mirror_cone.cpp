// mirror_cone.cpp - the camera behind a mirror's glass that sees what the mirror shows, and little more.
#include "stereo/mirror_cone.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace dtvr::stereo {
namespace {

// What is nearer in front of the glass than this may be left out at its edges, metres: there a turned mirror shows what
// is beside its own glass, which no camera with the glass as its window sees. What is there is the mirror's own arm and
// the machine it is on, which reach farther.
constexpr double kNearest = 0.1;

// A corner of what a mirror shows, from the glass's middle: along the picture's axes, and ahead of the glass. Metres.
struct Corner {
    double across = 0.0;
    double upwards = 0.0;
    double ahead = 0.0;
};

// The corners of all that a mirror shows its eyes, farther ahead of the glass than kNearest.
class Corners {
  public:
    void add(const Corner &corner) {
        if (count_ < corners_.size()) {
            corners_.at(count_++) = corner;
        }
    }

    std::span<const Corner> all() const {
        return std::span(corners_).first(count_);
    }

  private:
    static constexpr std::size_t kMostEyes = 3;  // both, and the camera between them
    // Of an eye's eight, those ahead of kNearest, and where the lines from these to the others cross it.
    static constexpr std::size_t kMostOfEye = 4 + 4 * 4;
    std::array<Corner, kMostEyes * kMostOfEye> corners_{};
    std::size_t count_ = 0;
};

// Where a map takes the points of a line from one point along a way: how far along it, at most farthest times the way,
// and still in the world. A mirror turned far may show, that far along, what lies beyond the horizon, where the line
// has run out to infinity and comes back from the other side: then as far out as matters.
Vector3 movedAlong(const Matrix4 &map, const Vector3 &from, const Vector3 &way, double farthest) {
    constexpr double kFarOut = 1e-3;  // of the divisor at the line's start: a thousand times as far off
    // This row of the map times (vector, one); the map is stored column by column.
    const auto row = [&](std::size_t which, const Vector3 &vector, double one) {
        const auto column = [&](std::size_t number) {
            return static_cast<double>(map.at(4 * number + which));
        };
        return column(0) * vector.x + column(1) * vector.y + column(2) * vector.z + column(3) * one;
    };
    const double start = row(3, from, 1.0);
    const double change = row(3, way, 0.0);
    const double least = start * kFarOut;
    const double along = start + change * farthest < least ? (least - start) / change : farthest;
    const Vector3 point = from + way * along;
    return Vector3{row(0, point, 1.0), row(1, point, 1.0), row(2, point, 1.0)} * (1.0 / row(3, point, 1.0));
}

// Of the corners of what the mirror shows an eye, what is farther ahead of the glass than kNearest: those that are, and
// where the lines between one that is and one that is not cross it. A mirror turned far shows some of what is behind
// its own glass, where the game draws nothing.
void addAhead(Corners &corners, std::span<const Corner> shown) {
    for (const Corner &far : shown) {
        if (!(far.ahead > kNearest)) {
            continue;
        }
        corners.add(far);
        for (const Corner &near : shown) {
            if (near.ahead < kNearest) {
                const double share = (kNearest - near.ahead) / (far.ahead - near.ahead);
                corners.add({.across = near.across + (far.across - near.across) * share,
                             .upwards = near.upwards + (far.upwards - near.upwards) * share,
                             .ahead = kNearest});
            }
        }
    }
}

// What the mirror shows an eye: the picture is seen from the eye's reflection through the glass, as far as the game
// draws, farthest metres behind the glass in the picture; each line in it, taken back into the world, is a line there
// too, so its eight corners say all.
void addShown(Corners &corners, const GlassWindow &window, const MirrorChange &picture, const Vector3 &eye,
              double farthest) {
    const Vector3 &centre = window.glass.centre;
    const Vector3 &normal = window.glass.normal;
    const double behind = dot(eye - centre, normal);  // the eye's reflection is as far behind the glass
    const Vector3 reflection = eye - normal * (2.0 * behind);
    std::array<Corner, 8> shown{};
    for (std::size_t i = 0; i < shown.size(); i++) {
        const double right = (i & 1U) != 0 ? 1.0 : -1.0;
        const double upwards = (i & 2U) != 0 ? 1.0 : -1.0;
        const double depth = (i & 4U) != 0 ? farthest : 0.0;
        const Vector3 onGlass =
            centre + window.across * (right * window.halfAcross) + window.upwards * (upwards * window.halfUpwards);
        const Vector3 from =
            movedAlong(picture.inverse, onGlass, (onGlass - reflection) * (1.0 / behind), depth) - centre;
        shown.at(i) = {
            .across = dot(from, window.across), .upwards = dot(from, window.upwards), .ahead = dot(from, normal)};
    }
    addAhead(corners, shown);
}

// Where the camera may be along one axis of the glass, this far behind it: from there, the line to each corner goes
// through the glass. For a camera at p, d behind the glass, the line to a point at x, a ahead, crosses the glass at
// (p a + x d) / (d + a).
struct Range {
    double least = 0.0;
    double most = 0.0;
};

Range rangeAt(std::span<const Corner> corners, double Corner::*axis, double half, double behind) {
    constexpr double kAnywhere = 1e9;  // metres: without a corner nothing says where
    Range range{.least = -kAnywhere, .most = kAnywhere};
    for (const Corner &corner : corners) {
        const double edge = half * (behind + corner.ahead);
        range.least = std::max(range.least, (-edge - corner.*axis * behind) / corner.ahead);
        range.most = std::min(range.most, (edge - corner.*axis * behind) / corner.ahead);
    }
    return range;
}

}  // namespace

Vector3 mirrorCamera(const GlassWindow &window, const MirrorTurn &turn, const MirrorTurns &turns, double width,
                     double reach, std::span<const Vector3> eyes) {
    // Metres behind the glass: a mirror turned so far that it looks along its own glass, or shown very wide, would need
    // the camera nearer, and all there is drawn. It may then miss something at one edge.
    constexpr double kClosest = 0.025;
    constexpr double kFarthestBehind = 1.0;  // a flat mirror's camera is as far behind it as the eye is in front
    constexpr double kMargin = 0.9;          // of the distance: some 10 % more at each edge, for objects' own bounds
    constexpr double kFarthest = 2000.0;     // metres: beyond it nothing is drawn, and floats run out
    Corners corners;
    for (const Vector3 &eye : eyes) {
        const std::optional<MirrorChange> picture = mirrorPicture(window.glass, turn, turns, width, eye);
        if (picture) {
            const double focal = mirrorFocal(width);
            const double drawn = std::clamp(reach, 1.0, kFarthest);
            // A curved mirror shows a point this far ahead of it so far behind its glass.
            addShown(corners, window, *picture, eye, focal > 0.0 ? focal * drawn / (focal + drawn) : drawn);
        }
    }
    const auto acrossAt = [&](double behind) {
        return rangeAt(corners.all(), &Corner::across, window.halfAcross, behind);
    };
    const auto upwardsAt = [&](double behind) {
        return rangeAt(corners.all(), &Corner::upwards, window.halfUpwards, behind);
    };
    const auto holds = [&](double behind) {
        const Range across = acrossAt(behind);
        const Range upwards = upwardsAt(behind);
        return across.least <= across.most && upwards.least <= upwards.most;
    };
    // At the glass itself every corner is held; the farther behind, the fewer: halved until the farthest is known.
    double least = kClosest;
    double most = kFarthestBehind;
    if (holds(most)) {
        least = most;
    }
    constexpr int kHalvings = 12;  // to a quarter of a millimetre
    for (int i = 0; i < kHalvings && least < most; i++) {
        const double middle = (least + most) / 2.0;
        (holds(middle) ? least : most) = middle;
    }
    const double behind = std::max(least * kMargin, kClosest);
    const Range across = acrossAt(behind);
    const Range upwards = upwardsAt(behind);
    // Where no place holds every corner, the mirror looks along its own glass: at the edge away from where it looks, as
    // from there the glass opens the farthest that way.
    const auto placeIn = [&](const Range &range, double half) {
        const double middle = corners.all().empty() ? 0.0 : (range.least + range.most) / 2.0;
        return range.least <= range.most ? middle : std::clamp(middle, -half, half);
    };
    return window.glass.centre + window.across * placeIn(across, window.halfAcross) +
           window.upwards * placeIn(upwards, window.halfUpwards) - window.glass.normal * behind;
}

}  // namespace dtvr::stereo
