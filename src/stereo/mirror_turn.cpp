// mirror_turn.cpp - the machines' mirrors turned and curved: the maths of their pictures' view-projections.
#include "stereo/mirror_turn.h"
#include <algorithm>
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

// A turn by this angle about an axis through the glass's centre.
Matrix4d turnAbout(const Vector3 &centre, const Vector3 &axis, double radians) {
    const double half = radians * 0.5;
    const Vector3 part = axis * std::sin(half);
    const Rotation rotation{.x = part.x, .y = part.y, .z = part.z, .w = std::cos(half)};
    Matrix4d matrix = identity();
    const std::array<Vector3, 3> columns{rotate(rotation, {1.0, 0.0, 0.0}), rotate(rotation, {0.0, 1.0, 0.0}),
                                         rotate(rotation, {0.0, 0.0, 1.0})};
    for (std::size_t column = 0; column < 3; column++) {
        const std::array<double, 3> values = components(columns.at(column));
        for (std::size_t row = 0; row < 3; row++) {
            at(matrix, row, column) = values.at(row);
        }
    }
    const std::array<double, 3> moved = components(centre - rotate(rotation, centre));
    for (std::size_t row = 0; row < 3; row++) {
        at(matrix, row, 3) = moved.at(row);
    }
    return matrix;
}

// The turn of what the glass shows as a map of the world, and the other way: what the eye saw along r it sees along
// the turn of r, so the world turns the other way. Out turns the view away from the eye's side, up turns it up; a
// mirror straight ahead or behind has no side, and is only turned up and down.
struct Turns {
    Matrix4d forward = identity();
    Matrix4d backward = identity();
};

Turns turnsOf(const MirrorGlass &glass, const MirrorTurn &turn) {
    constexpr double kLeastSide = 0.05;  // metres of the glass's centre beside the line of sight it reflects
    constexpr Vector3 kUp{0.0, 1.0, 0.0};
    const Vector3 &n = glass.normal;
    const Vector3 upright = unit(kUp - n * dot(kUp, n));  // the glass's own vertical axis
    const Vector3 across = unit(cross(n, upright));
    const Vector3 sight = unit(glass.centre);
    const Vector3 reflected = sight - n * (2.0 * dot(sight, n));
    const Vector3 flat{glass.centre.x, 0.0, glass.centre.z};
    const Vector3 ahead = unit({reflected.x, 0.0, reflected.z});
    const Vector3 side = flat - ahead * dot(flat, ahead);  // from the line of sight to the glass, level
    const double outSign =
        std::sqrt(dot(side, side)) < kLeastSide ? 0.0 : std::copysign(1.0, dot(cross(upright, reflected), side));
    const double upSign = std::copysign(1.0, dot(cross(across, reflected), kUp));
    const auto radians = [](double degrees) {
        constexpr double kDegree = std::numbers::pi / 180.0;  // radians
        return 2.0 * std::clamp(degrees, -kMostMirrorTurn, kMostMirrorTurn) * kDegree;
    };
    const double outAngle = outSign * radians(turn.out);
    const double upAngle = upSign * radians(turn.up);
    Turns turns;
    if (upright.x == 0.0 && upright.y == 0.0 && upright.z == 0.0) {
        return turns;  // a glass that looks up or down: no axes
    }
    turns.backward = product(turnAbout(glass.centre, upright, outAngle), turnAbout(glass.centre, across, upAngle));
    turns.forward = product(turnAbout(glass.centre, across, -upAngle), turnAbout(glass.centre, upright, -outAngle));
    return turns;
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
        glasses.at(i) = MirrorGlass{.centre = {centre[0], centre[1], centre[2]}, .normal = unit(normal)};
        any = true;
    }
    return any ? std::optional(glasses) : std::nullopt;
}

std::optional<std::size_t> mirrorOf(const Matrix4 &viewProjection, const MirrorGlasses &glasses) {
    constexpr double kLeast = 0.97;  // cosine: about 14 degrees, as DirtTownVR's
    const Vector3 looks = unit({viewProjection.at(3), viewProjection.at(7), viewProjection.at(11)});
    std::optional<std::size_t> best;
    double closest = kLeast;
    for (std::size_t i = 0; i < kMostMirrors; i++) {
        const std::optional<MirrorGlass> &glass = glasses.at(i);
        if (glass && dot(looks, glass->normal) > closest) {
            closest = dot(looks, glass->normal);
            best = i;
        }
    }
    return best;
}

std::optional<MirrorChange> mirrorChange(const Matrix4 &viewProjection, const MirrorGlass &glass,
                                         const MirrorTurn &turn) {
    constexpr double kLeastDistance = 1e-3;  // metres from the eye to the glass's plane
    constexpr double kNarrowest = 0.02;      // k: fifty times as wide as flat
    constexpr double kFlat = 0.999;
    constexpr double kSeenFrom = 1.0;  // metres: the convex mirror shows far things as small as the game's from here
    // The game's camera is at c - k (c - E'): the last row of the view-projection is (n, -(1 + k) c.n).
    const double plane = dot(glass.centre, glass.normal);
    if (plane > -kLeastDistance) {
        return std::nullopt;  // the eye is behind the glass
    }
    const double k = -static_cast<double>(viewProjection.at(kMatrixFloats - 1)) / plane - 1.0;
    if (!(k > kNarrowest && k < 1.0 + kNarrowest)) {
        return std::nullopt;  // not this glass's picture
    }
    const bool curved = k < kFlat;
    if (!curved && turn.out == 0.0 && turn.up == 0.0) {
        return std::nullopt;
    }
    Matrix4d forward = identity();
    Matrix4d backward = identity();
    if (curved) {
        // The strain that takes the game's camera to the eye's reflection E' = 2 (c.n) n, and back.
        const Vector3 reflection = glass.normal * (2.0 * plane);
        const Vector3 along = reflection - glass.centre;
        const double spread = (1.0 - k) / (k * dot(along, glass.normal));
        const double focal = kSeenFrom * k / (1.0 - k);
        forward = product(strain(glass, along, -spread * k), convex(glass, focal));
        backward = product(convex(glass, -focal), strain(glass, along, spread));
    }
    const Turns turns = turnsOf(glass, turn);
    return MirrorChange{.transform = narrow(product(forward, turns.forward)),
                        .inverse = narrow(product(turns.backward, backward))};
}

bool turnMirrors(MirrorTurn &turn, ActionsDown down, double seconds) {
    constexpr double kSpeed = 5.0;      // degrees of the glass a second
    constexpr double kLongFrame = 0.1;  // seconds
    const auto way = [down](KeyAction more, KeyAction less) {
        return (down.has(more) ? 1.0 : 0.0) - (down.has(less) ? 1.0 : 0.0);
    };
    const double out = way(KeyAction::mirrorsOut, KeyAction::mirrorsIn);
    const double upward = way(KeyAction::mirrorsUp, KeyAction::mirrorsDown);
    if (out == 0.0 && upward == 0.0) {
        return false;
    }
    const double step = kSpeed * std::clamp(seconds, 0.0, kLongFrame);
    turn.out = std::clamp(turn.out + out * step, -kMostMirrorTurn, kMostMirrorTurn);
    turn.up = std::clamp(turn.up + upward * step, -kMostMirrorTurn, kMostMirrorTurn);
    return true;
}

}  // namespace dtvr::stereo
