// mirror_turn.cpp - the machines' mirrors turned and curved: the maths of their pictures' view-projections.
#include "stereo/mirror_turn.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include "common/settings.h"

namespace dtvr::stereo {
namespace {

constexpr std::size_t kSize = 4;
constexpr std::size_t kMatrixFloats = 16;

// In doubles, column by column as Matrix4: the products of three maps lose nothing a float would.
using Matrix4d = std::array<double, kMatrixFloats>;

double &at(Matrix4d &matrix, std::size_t row, std::size_t column) {
    return matrix.at(column * kSize + row);
}

Matrix4d identity() {
    Matrix4d matrix{};
    for (std::size_t i = 0; i < kSize; i++) {
        at(matrix, i, i) = 1.0;
    }
    return matrix;
}

Matrix4d product(const Matrix4d &lhs, const Matrix4d &rhs) {
    Matrix4d result{};
    for (std::size_t column = 0; column < kSize; column++) {
        for (std::size_t row = 0; row < kSize; row++) {
            double sum = 0.0;
            for (std::size_t k = 0; k < kSize; k++) {
                sum += lhs.at(k * kSize + row) * rhs.at(column * kSize + k);
            }
            result.at(column * kSize + row) = sum;
        }
    }
    return result;
}

Matrix4 narrow(const Matrix4d &matrix) {
    Matrix4 result{};
    std::ranges::transform(matrix, result.begin(), [](double value) { return static_cast<float>(value); });
    return result;
}

std::array<double, 3> components(const Vector3 &vector) {
    return {vector.x, vector.y, vector.z};
}

Vector3 unit(const Vector3 &vector) {
    const double length = std::sqrt(dot(vector, vector));
    return length > 0.0 ? vector * (1.0 / length) : Vector3{};
}

// X + amount ((X - c).n) along: moves each point along a direction by its distance from the glass's plane, which it
// keeps.
Matrix4d strain(const MirrorGlass &glass, const Vector3 &along, double amount) {
    Matrix4d matrix = identity();
    const std::array<double, 3> way = components(along);
    const std::array<double, 3> n = components(glass.normal);
    const double plane = dot(glass.centre, glass.normal);
    for (std::size_t row = 0; row < 3; row++) {
        for (std::size_t column = 0; column < 3; column++) {
            at(matrix, row, column) += amount * way.at(row) * n.at(column);
        }
        at(matrix, row, 3) = -amount * plane * way.at(row);
    }
    return matrix;
}

// A convex mirror's image: X goes to c + f (X - c) / (d + f), d = (X - c).n its distance in front of the glass.
// Homogeneous: (X + (d / f) c, 1 + d / f). The same with -f undoes it.
Matrix4d convex(const MirrorGlass &glass, double focal) {
    Matrix4d matrix = identity();
    const std::array<double, 3> centre = components(glass.centre);
    const std::array<double, 3> n = components(glass.normal);
    const double plane = dot(glass.centre, glass.normal);
    for (std::size_t row = 0; row < 3; row++) {
        for (std::size_t column = 0; column < 3; column++) {
            at(matrix, row, column) += centre.at(row) * n.at(column) / focal;
        }
        at(matrix, row, 3) = -centre.at(row) * plane / focal;
    }
    for (std::size_t column = 0; column < 3; column++) {
        at(matrix, 3, column) = n.at(column) / focal;
    }
    at(matrix, 3, 3) = 1.0 - plane / focal;
    return matrix;
}

// A vector turned by this angle about an axis.
Vector3 turnedAbout(const Vector3 &vector, const Vector3 &axis, double radians) {
    const double half = radians * 0.5;
    const Vector3 part = axis * std::sin(half);
    return rotate(Rotation{.x = part.x, .y = part.y, .z = part.z, .w = std::cos(half)}, vector);
}

// The reflection in a plane through the glass's centre: X - 2 ((X - c).m) m.
Matrix4d reflection(const Vector3 &centre, const Vector3 &normal) {
    Matrix4d matrix = identity();
    const std::array<double, 3> way = components(normal);
    const double plane = dot(centre, normal);
    for (std::size_t row = 0; row < 3; row++) {
        for (std::size_t column = 0; column < 3; column++) {
            at(matrix, row, column) -= 2.0 * way.at(row) * way.at(column);
        }
        at(matrix, row, 3) = 2.0 * plane * way.at(row);
    }
    return matrix;
}

// A plane as a row, (m, -m.c): positive on the side its normal points to.
using Plane = std::array<double, kSize>;

Plane planeThrough(const Vector3 &centre, const Vector3 &normal) {
    return {normal.x, normal.y, normal.z, -dot(normal, centre)};
}

// The plane a map takes this one to, from the map's inverse: the row times it.
Plane mapped(const Plane &plane, const Matrix4d &inverse) {
    Plane result{};
    for (std::size_t column = 0; column < kSize; column++) {
        for (std::size_t k = 0; k < kSize; k++) {
            result.at(column) += plane.at(k) * inverse.at(column * kSize + k);
        }
    }
    return result;
}

double side(const Plane &plane, const Vector3 &point) {
    return plane[0] * point.x + plane[1] * point.y + plane[2] * point.z + plane[3];
}

// The line of sight from the eye to the glass's centre, reflected in a glass of this normal.
Vector3 reflectedSight(const MirrorGlass &glass, const Vector3 &normal) {
    const Vector3 sight = unit(glass.centre);
    return sight - normal * (2.0 * dot(sight, normal));
}

// The glass's normal turned as the player has turned it: about the glass's own upright axis, so that it shows more to
// the machine's right, then about its level axis, up.
Vector3 turnedNormal(const MirrorGlass &glass, const MirrorTurn &turn, const Vector3 &right) {
    constexpr double kDegree = std::numbers::pi / 180.0;  // radians
    constexpr Vector3 kUp{0.0, 1.0, 0.0};
    const Vector3 &n = glass.normal;
    const Vector3 upright = unit(kUp - n * dot(kUp, n));
    if (dot(upright, upright) == 0.0) {
        return n;  // a glass that looks up or down: no axes
    }
    const Vector3 across = unit(cross(n, upright));
    // The way of each turn that moves what the glass shows that way.
    const auto wayOf = [&glass](const Vector3 &normal, const Vector3 &axis, const Vector3 &towards) {
        const Vector3 plus = reflectedSight(glass, turnedAbout(normal, axis, 1.0 * kDegree));
        const Vector3 minus = reflectedSight(glass, turnedAbout(normal, axis, -1.0 * kDegree));
        return dot(plus, towards) > dot(minus, towards) ? 1.0 : -1.0;
    };
    const double rightward = std::clamp(turn.right, -kMostMirrorTurn, kMostMirrorTurn) * kDegree;
    const double upward = std::clamp(turn.up, -kMostMirrorTurn, kMostMirrorTurn) * kDegree;
    const Vector3 sideways = turnedAbout(n, upright, wayOf(n, upright, right) * rightward);
    return turnedAbout(sideways, across, wayOf(sideways, across, kUp) * upward);
}

}  // namespace

std::optional<MirrorGlasses> readGlassBlock(std::span<const float> block) {
    constexpr std::size_t kCentresAt = kMostMirrors * kMatrixFloats;
    constexpr std::size_t kNormalsAt = kCentresAt + kMostMirrors * kSize;
    constexpr float kDrawn = 0.5f;           // the fourth float of a centre: the mirror is drawn
    constexpr double kUnitTolerance = 0.02;  // of the normal's length squared (DirtTownVR's)
    if (block.size() != kGlassBlockFloats) {
        return std::nullopt;
    }
    MirrorGlasses glasses{};
    bool any = false;
    for (std::size_t i = 0; i < kMostMirrors; i++) {
        const std::span<const float> centre = block.subspan(kCentresAt + i * kSize, kSize);
        const std::span<const float> n = block.subspan(kNormalsAt + i * kSize, kSize);
        const Vector3 normal{n[0], n[1], n[2]};
        // A mirror's picture looks out of its glass: the last row of its view-projection is the glass's normal.
        const std::span<const float> looks = block.subspan(i * kMatrixFloats, kMatrixFloats);
        const Vector3 ahead{looks[3], looks[7], looks[11]};
        const Vector3 off = ahead - normal;
        if (centre[3] < kDrawn || std::fabs(dot(normal, normal) - 1.0) > kUnitTolerance ||
            dot(off, off) > kUnitTolerance) {
            continue;
        }
        Matrix4 drawnWith{};
        std::ranges::copy(looks, drawnWith.begin());
        glasses.at(i) = MirrorGlass{
            .centre = {centre[0], centre[1], centre[2]}, .normal = unit(normal), .viewProjection = drawnWith};
        any = true;
    }
    return any ? std::optional(glasses) : std::nullopt;
}

std::optional<std::size_t> mirrorOf(const Matrix4 &viewProjection, const MirrorGlasses &glasses) {
    constexpr double kLeast = 0.97;    // cosine: about 14 degrees, as DirtTownVR's; a first sieve
    constexpr double kMostOff = 0.05;  // of the matrix's largest value: a frame's turn and the head's move
    const Vector3 looks = unit({viewProjection.at(3), viewProjection.at(7), viewProjection.at(11)});
    std::optional<std::size_t> best;
    double closest = kMostOff;
    for (std::size_t i = 0; i < kMostMirrors; i++) {
        const std::optional<MirrorGlass> &glass = glasses.at(i);
        if (!glass || dot(looks, glass->normal) <= kLeast) {
            continue;
        }
        double largest = 0.0;
        double off = 0.0;
        for (std::size_t k = 0; k < kMatrixFloats; k++) {
            largest = std::max(largest, std::fabs(static_cast<double>(glass->viewProjection.at(k))));
            off = std::max(off, std::fabs(static_cast<double>(viewProjection.at(k) - glass->viewProjection.at(k))));
        }
        if (largest > 0.0 && off / largest < closest) {
            closest = off / largest;
            best = i;
        }
    }
    return best;
}

MirrorPlace placeOf(const MirrorGlass &glass, const Vector3 &right, const Vector3 &cameraFromSeat) {
    const double aside = dot(glass.centre + cameraFromSeat, right);
    if (aside < -kCentreWidth) {
        return MirrorPlace::left;
    }
    return aside > kCentreWidth ? MirrorPlace::right : MirrorPlace::centre;
}

MirrorGlass glassNow(const MirrorGlass &last, const Matrix4 &viewProjection) {
    constexpr std::array<std::size_t, 3> kLastRow{3, 7, 11};  // x, y and z of the last row, columns stored one by one
    constexpr double kShortest = 1e-6;
    const double cosOfMost = std::cos(5.0 * std::numbers::pi / 180.0);  // a frame's turn is far less
    const Vector3 row{viewProjection.at(kLastRow[0]), viewProjection.at(kLastRow[1]), viewProjection.at(kLastRow[2])};
    const double length = std::sqrt(dot(row, row));
    if (!(length > kShortest)) {
        return last;
    }
    const Vector3 normal = row * (1.0 / length);
    const double cosine = dot(last.normal, normal);
    if (!(cosine > cosOfMost)) {
        return last;
    }
    // The shortest turn from the last normal to this one (Rodrigues, with the axis as long as the sine).
    const Vector3 axis = cross(last.normal, normal);
    const Vector3 &was = last.centre;
    const Vector3 centre = was * cosine + cross(axis, was) + axis * (dot(axis, was) / (1.0 + cosine));
    return {.centre = centre, .normal = normal, .viewProjection = last.viewProjection};
}

double shownWidth(double drawnWidth, double widening) {
    const double atStart = drawnWidth / kMirrorDrawnWider;
    return std::clamp(1.0 + (atStart - 1.0) * widening, 1.0, std::max(drawnWidth, 1.0));
}

std::optional<MirrorChange> mirrorChange(const Matrix4 &viewProjection, const MirrorGlass &glass,
                                         const MirrorTurn &turn, const MirrorTurns &turns) {
    constexpr double kLeastDistance = 1e-3;  // metres from the camera or the eye to the glass's plane
    constexpr double kNarrowest = 0.005;     // k: two hundred times as wide as flat
    constexpr double kFlat = 0.999;
    constexpr double kSeenFrom = 1.0;  // metres: the convex mirror shows far things as small as the game's from here
    // The game's camera is at c - k (c - E'): the last row of the view-projection is (n, -(1 + k) c.n).
    const double plane = dot(glass.centre, glass.normal);
    const Vector3 &eye = turns.eyeFromCamera;
    const double planeFromEye = dot(glass.centre - eye, glass.normal);
    if (plane > -kLeastDistance || planeFromEye > -kLeastDistance) {
        return std::nullopt;  // the camera or the eye is behind the glass
    }
    const double drawn = -static_cast<double>(viewProjection.at(kMatrixFloats - 1)) / plane - 1.0;
    if (!(drawn > kNarrowest && drawn < 1.0 + kNarrowest)) {
        return std::nullopt;  // not this glass's picture
    }
    // The game draws it kMirrorDrawnWider times as wide as it was shown at the start: k of the width shown now.
    const double shown = 1.0 / shownWidth(1.0 / drawn, turns.widening);
    const bool turned = turn.right != 0.0 || turn.up != 0.0;
    const bool aside = dot(eye, eye) != 0.0;  // the eye is not the camera the game draws from
    if (drawn >= kFlat && !turned && !aside) {
        return std::nullopt;
    }
    const Vector3 eyeReflection = eye + glass.normal * (2.0 * planeFromEye);  // E' = e + 2 ((c - e).n) n
    // From the world to the flat mirror's picture: turned, as the reflections in the turned glass and back in the glass
    // do, then curved.
    const Vector3 turnedGlass = turnedNormal(glass, turn, turns.right);
    Matrix4d forward = product(reflection(glass.centre, glass.normal), reflection(glass.centre, turnedGlass));
    Matrix4d backward = product(reflection(glass.centre, turnedGlass), reflection(glass.centre, glass.normal));
    if (shown < kFlat) {
        const double focal = kSeenFrom * shown / (1.0 - shown);
        forward = product(convex(glass, focal), forward);
        backward = product(backward, convex(glass, -focal));
    }
    // The game cuts off what is behind its glass's plane: the turned glass's, mapped so, is made that plane. Along the
    // lines from E' nothing moves, so the picture stays: a projective map I + E' s, with s.E' = 0 (DirtTownVR's notes
    // and Lengyel's oblique near plane do the same with the near plane).
    const Plane flatGlass = planeThrough(glass.centre, glass.normal);
    const Plane cut = mapped(planeThrough(glass.centre, turnedGlass), backward);
    const double cutAtEye = side(cut, eyeReflection);
    const double glassAtEye = side(flatGlass, eyeReflection);
    if (std::fabs(cutAtEye) > kLeastDistance) {
        Matrix4d onto = identity();
        Matrix4d back = identity();
        const std::array<double, kSize> seenFrom{eyeReflection.x, eyeReflection.y, eyeReflection.z, 1.0};
        for (std::size_t row = 0; row < kSize; row++) {
            for (std::size_t column = 0; column < kSize; column++) {
                const double shift = cut.at(column) / cutAtEye - flatGlass.at(column) / glassAtEye;
                at(onto, row, column) += seenFrom.at(row) * shift;
                at(back, row, column) -= seenFrom.at(row) * shift;
            }
        }
        forward = product(onto, forward);
        backward = product(backward, back);
    }
    if (drawn < kFlat || aside) {
        // The strain that takes E' to the game's camera, at c - k (c - its own reflection), and back: seen from there,
        // the picture is then the one seen from E'.
        const Vector3 cameraReflection = glass.normal * (2.0 * plane);
        const Vector3 drawnFrom = glass.centre + (cameraReflection - glass.centre) * drawn;
        const Vector3 along = drawnFrom - eyeReflection;
        forward = product(strain(glass, along, 1.0 / planeFromEye), forward);
        backward = product(backward, strain(glass, along, -1.0 / (drawn * plane)));
    }
    return MirrorChange{.transform = narrow(forward), .inverse = narrow(backward)};
}

bool mirrorKeysTurn(bool improvedMirrors, bool seatKnown, bool machineKnown, bool mirrorsDrawn) {
    return improvedMirrors && seatKnown && machineKnown && mirrorsDrawn;
}

bool turnsAMirror(ActionsDown down) {
    return (down.bits >> kFirstMirrorAction) != 0;
}

bool turnMirror(MirrorTurn &turn, ActionsDown down, double seconds, MirrorPlace place) {
    constexpr double kSpeed = 5.0;      // degrees of the glass a second
    constexpr double kLongFrame = 0.1;  // seconds
    // The mirror's four actions follow each other: left, right, up, down.
    const std::size_t first = kFirstMirrorAction + static_cast<std::size_t>(place) * kMirrorWays;
    const auto held = [down, first](std::size_t way) {
        return down.has(static_cast<KeyAction>(first + way)) ? 1.0 : 0.0;
    };
    const double rightward = held(1) - held(0);
    const double upward = held(2) - held(3);
    if (rightward == 0.0 && upward == 0.0) {
        return false;
    }
    const double step = kSpeed * std::clamp(seconds, 0.0, kLongFrame);
    turn.right = std::clamp(turn.right + rightward * step, -kMostMirrorTurn, kMostMirrorTurn);
    turn.up = std::clamp(turn.up + upward * step, -kMostMirrorTurn, kMostMirrorTurn);
    return true;
}

}  // namespace dtvr::stereo
