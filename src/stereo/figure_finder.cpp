// figure_finder.cpp - picking the player's own figure among those the game draws.
#include "stereo/figure_finder.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dtvr::stereo {
namespace {

constexpr std::size_t kJointFloats = 1280;  // 80 matrices: only figures have them
constexpr std::size_t kModelAt = 16;        // the object's matrix in its block, by columns
constexpr std::size_t kColumn = 4;

Vector3 column(std::span<const float> matrix, std::size_t index) {
    const std::span values = matrix.subspan(index * kColumn, 3);
    return {values[0], values[1], values[2]};
}

}  // namespace

// The game draws the walker 4 to 6 % larger at times, after the player got out of a machine (2026-12-17): its axes are
// as long as each other, but not 1.
std::optional<Pose> figurePose(const Vector3 &place, const Vector3 &left, const Vector3 &above, const Vector3 &ahead) {
    constexpr double kTolerance = 0.01;  // of the length
    constexpr double kSmallest = 0.8;
    constexpr double kLargest = 1.25;
    const double size = std::sqrt(dot(above, above));
    const auto isAsLong = [size](const Vector3 &axis) {
        return std::fabs(std::sqrt(dot(axis, axis)) - size) < kTolerance * size;
    };
    if (size < kSmallest || size > kLargest || !isAsLong(left) || !isAsLong(ahead)) {
        return std::nullopt;
    }
    const double unit = 1.0 / size;
    return Pose{.place = place, .turn = rotationToAxes(left * -unit, above * unit, ahead * -unit)};
}

bool isSame(const Pose &lhs, const Pose &rhs) {
    constexpr double kSamePlace = 1e-4;  // metres
    constexpr double kSameTurn = 1e-3;   // of a unit vector
    const Vector3 apart = lhs.place - rhs.place;
    const Vector3 turned = rotate(lhs.turn, kForward) - rotate(rhs.turn, kForward);
    return dot(apart, apart) < kSamePlace * kSamePlace && dot(turned, turned) < kSameTurn * kSameTurn;
}

namespace {

// How far a head is from straight above a seat. In seven machines it was 0.9 to 1.6 m above, and up to 0.4 m beside
// when the driver looked back. A passenger sits further aside.
std::optional<double> headAside(const Pose &seat, const Vector3 &head) {
    constexpr double kLowest = 0.5;
    constexpr double kHighest = 2.0;
    constexpr double kFarthestAside = 0.6;
    const Vector3 above = rotate(seat.turn, {0.0, 1.0, 0.0});
    const Vector3 toHead = head - seat.place;
    const double height = dot(toHead, above);
    const Vector3 beside = toHead - above * height;
    const double aside = std::sqrt(dot(beside, beside));
    if (height < kLowest || height > kHighest || aside > kFarthestAside) {
        return std::nullopt;
    }
    return aside;
}

// How far a figure is from being the walker. Seated by the game's memory, the walker is not looked for; where that
// memory is not read, the game's camera behind a machine is the walker's (near 0.3 m), so the driver is told apart by
// its lean. Headset tests of 2026-12-17: the walker stood upright to 0.0000 degrees, its chest
// 5.4 to 5.7 m ahead of the game's camera and up to 1 m from the middle of its view, 1 m ahead when the player looked
// up; a parked loader's driver leaned 0.26 degrees, 9 to 13 m ahead, and the rider of the dirt bike 0.14 and more.
// Once found, the walker is the upright figure where it was a frame before, wherever the camera looks.
std::optional<double> walkerOff(const Pose &figure, const Pose &camera, const std::optional<Pose> &last) {
    constexpr double kMostLean = 1.7e-4;  // radians, 0.01 degrees; a figure's axes are floats
    constexpr double kStep = 0.5;         // metres in a frame: running, and the game's steps of 1/60 s
    constexpr double kNearest = 0.5;      // metres ahead
    constexpr double kFarthest = 7.0;     // metres ahead
    constexpr double kMostAside = 1.5;    // metres
    if (leanOf(figure) > kMostLean) {
        return std::nullopt;
    }
    if (last) {
        const Vector3 moved = figure.place - last->place;
        if (dot(moved, moved) < kStep * kStep) {
            return std::sqrt(dot(moved, moved));  // under kStep: before any new one
        }
    }
    const ChestOffset chest = chestOffset(figure, camera);
    if (chest.along < kNearest || chest.along > kFarthest || chest.aside > kMostAside) {
        return std::nullopt;
    }
    return kStep + chest.aside;
}

}  // namespace

double leanOf(const Pose &figure) {
    const double upright = dot(rotate(figure.turn, {0.0, 1.0, 0.0}), {0.0, 1.0, 0.0});
    return std::acos(std::clamp(upright, -1.0, 1.0));
}

ChestOffset chestOffset(const Pose &walker, const Pose &camera) {
    constexpr double kChest = 1.0;  // metres above the feet
    const Vector3 toChest = walker.place + Vector3{0.0, kChest, 0.0} - camera.place;
    const Vector3 ahead = rotate(camera.turn, kForward);
    const double along = dot(toChest, ahead);
    const Vector3 beside = toChest - ahead * along;
    return {.along = along, .aside = std::sqrt(dot(beside, beside))};
}

std::optional<double> offRole(Role role, const Pose &figure, const Pose &camera, const std::optional<Pose> &last) {
    switch (role) {
        case Role::driver:
            return headAside(figure, camera.place);
        case Role::walker:
            return walkerOff(figure, camera, last);
        case Role::rider:
            return last && isSame(figure, *last) ? std::optional(0.0) : std::nullopt;
    }
    return std::nullopt;
}

void FigureFinder::note(const Pose &figure) {
    search_.figures++;
    const ChestOffset chest = chestOffset(figure, gameCamera_);
    if (chest.along > 0.0 && (!search_.nearest || chest.aside < search_.nearest->aside)) {
        search_.nearest = chest;
        search_.nearestLean = leanOf(figure);
    }
}

void FigureFinder::started(const Vector3 &from, Role role, const Pose &gameCamera, const std::optional<Pose> &last) {
    from_ = from;
    role_ = role;
    gameCamera_ = gameCamera;
    last_ = last;
    object_ = {};
    found_.reset();
    figure_.reset();
    lastFigure_.reset();
    search_ = {};
}

void FigureFinder::constants(std::span<const float> data) {
    const std::span model = std::span<const float>(object_).subspan(kModelAt, kModelFloats);
    if (data.size() == object_.size()) {
        std::ranges::copy(data, object_.begin());
        const bool samePlace = lastFigure_ && std::ranges::equal(model, lastFigureAt_);
        figure_ = samePlace ? lastFigure_ : std::nullopt;
        return;
    }
    if (data.size() != kJointFloats) {
        return;
    }
    // The game's matrices are relative to where it draws from.
    figure_ = figurePose(from_ + column(model, 3), column(model, 0), column(model, 1), column(model, 2));
    if (figure_) {
        lastFigure_ = figure_;
        std::ranges::copy(model, lastFigureAt_.begin());
        if (noting_) {
            note(*figure_);
        }
    } else if (noting_) {
        search_.unknown++;
        const auto length = [&model](std::size_t index) {
            const Vector3 axis = column(model, index);
            return std::sqrt(dot(axis, axis));
        };
        search_.unknownAxes = {length(0), length(1), length(2)};
    }
    const auto off = figure_ ? offRole(role_, *figure_, gameCamera_, last_) : std::nullopt;
    if (off && (!found_ || *off < off_)) {
        off_ = *off;
        found_ = figure_;
    }
}

}  // namespace dtvr::stereo
