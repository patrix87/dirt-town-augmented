// mirror_turn.cpp - the machines' mirrors turned and curved: the maths of their pictures' view-projections.
#include "stereo/mirror_turn.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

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

constexpr double kLeastDistance = 1e-3;  // metres from the camera or the eye to the glass's plane

}  // namespace

MirrorPlace placeOf(const MirrorGlass &glass, const Vector3 &right, const Vector3 &cameraFromSeat) {
    const double aside = dot(glass.centre + cameraFromSeat, right);
    if (aside < -kCentreWidth) {
        return MirrorPlace::left;
    }
    return aside > kCentreWidth ? MirrorPlace::right : MirrorPlace::centre;
}

namespace {

// A map and its inverse.
struct Map {
    Matrix4d forward{};
    Matrix4d backward{};
};

// From the world to the flat mirror's picture: turned, as the reflections in the turned glass and back in the glass do,
// then curved.
Map pictureMap(const MirrorGlass &glass, const Vector3 &turnedGlass, double width) {
    Map map{.forward = product(reflection(glass.centre, glass.normal), reflection(glass.centre, turnedGlass)),
            .backward = product(reflection(glass.centre, turnedGlass), reflection(glass.centre, glass.normal))};
    if (const double focal = mirrorFocal(width); focal > 0.0) {
        map.forward = product(convex(glass, focal), map.forward);
        map.backward = product(map.backward, convex(glass, -focal));
    }
    return map;
}

// The eye's reflection in the glass: e + 2 ((c - e).n) n.
Vector3 reflected(const Vector3 &eye, const MirrorGlass &glass) {
    return eye + glass.normal * (2.0 * dot(glass.centre - eye, glass.normal));
}

// The game cuts off what is behind its glass's plane: the turned glass's, mapped so, is made that plane. Along the
// lines from the eye's reflection nothing moves, so the picture stays: a projective map I + E' s, with s.E' = 0
// (DirtTownVR's notes and Lengyel's oblique near plane do the same with the near plane).
void cutAtTurnedGlass(Map &map, const MirrorGlass &glass, const Vector3 &turnedGlass, const Vector3 &eyeReflection) {
    const Plane flatGlass = planeThrough(glass.centre, glass.normal);
    const Plane cut = mapped(planeThrough(glass.centre, turnedGlass), map.backward);
    const double cutAtEye = side(cut, eyeReflection);
    const double glassAtEye = side(flatGlass, eyeReflection);
    if (std::fabs(cutAtEye) <= kLeastDistance) {
        return;
    }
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
    map.forward = product(onto, map.forward);
    map.backward = product(map.backward, back);
}

}  // namespace

double mirrorFocal(double width) {
    constexpr double kFlat = 1.001;
    constexpr double kSeenFrom = 1.0;  // metres: the convex mirror shows far things as small as the game's from here
    return width > kFlat ? kSeenFrom / (width - 1.0) : 0.0;
}

std::optional<MirrorChange> mirrorPicture(const MirrorGlass &glass, const MirrorTurn &turn, const MirrorTurns &turns,
                                          double width, const Vector3 &eye) {
    if (dot(glass.centre - eye, glass.normal) > -kLeastDistance) {
        return std::nullopt;
    }
    const Map map = pictureMap(glass, turnedNormal(glass, turn, turns.right), width);
    return MirrorChange{.transform = narrow(map.forward), .inverse = narrow(map.backward)};
}

std::optional<MirrorChange> mirrorChange(const MirrorGlass &glass, const Vector3 &drawnFrom, const MirrorTurn &turn,
                                         const MirrorTurns &turns, double width, const Vector3 &eye) {
    const double planeFromEye = dot(glass.centre - eye, glass.normal);
    const double cameraFromPlane = dot(drawnFrom - glass.centre, glass.normal);
    if (planeFromEye > -kLeastDistance || cameraFromPlane > -kLeastDistance) {
        return std::nullopt;
    }
    const Vector3 eyeReflection = reflected(eye, glass);
    const Vector3 turnedGlass = turnedNormal(glass, turn, turns.right);
    Map map = pictureMap(glass, turnedGlass, width);
    cutAtTurnedGlass(map, glass, turnedGlass, eyeReflection);
    // The strain that takes E' to the game's camera, and back: seen from there, the picture is then the one seen from
    // E'.
    const Vector3 along = drawnFrom - eyeReflection;
    map.forward = product(strain(glass, along, 1.0 / planeFromEye), map.forward);
    map.backward = product(map.backward, strain(glass, along, -1.0 / cameraFromPlane));
    return MirrorChange{.transform = narrow(map.forward), .inverse = narrow(map.backward)};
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
