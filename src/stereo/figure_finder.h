// figure_finder.h - where the player's own figure is, from what the game draws: the driver of the cab the player looks
// out of, the walker the game's camera follows on foot, or the rider. The game draws a figure with one matrix for the
// whole of it and with its joints apart. The head, the neck and the breathing only move joints, so the matrix is the
// place on the seat: it stayed within 0.0 mm in parked machines while the mouse turned the head (recorded 2026-12-16).
// Nothing here depends on the machine, so mods' machines work too.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include "common/geometry.h"

namespace dtvr::stereo {

// How a figure sits or stands, from its place and its own axes, in the world: it looks along the third. Turned as a
// camera is, with -z ahead. Nothing when these are not the axes of a figure.
std::optional<Pose> figurePose(const Vector3 &place, const Vector3 &left, const Vector3 &above, const Vector3 &ahead);

// Whether two are in the same place, within a tenth of a millimetre, and turned the same way.
bool isSame(const Pose &lhs, const Pose &rhs);

enum class Role : std::uint8_t {
    driver,  // has the head at the game's camera
    walker,  // stands upright ahead of the game's camera, then where it was
    rider,   // of the dirt bike or the snowmobile: exactly where the game's table has it
};

// How far a figure is from where the one in this role should be, metres; nothing when it cannot be that one. camera:
// the game's. last: the walker in the frame before, which it follows, or the rider in this one, read from the table.
std::optional<double> offRole(Role role, const Pose &figure, const Pose &camera,
                              const std::optional<Pose> &last = std::nullopt);

// Where a figure's chest is from a camera, metres: along its view, and aside from the middle of it.
struct ChestOffset {
    double along = 0.0;
    double aside = 0.0;
};

ChestOffset chestOffset(const Pose &walker, const Pose &camera);

// How far a figure leans from upright, radians.
double leanOf(const Pose &figure);

// What one search saw, for the log when it found nothing.
struct FigureSearch {
    int figures = 0;                     // drawn
    int unknown = 0;                     // given joints, without the axes of a figure
    std::optional<ChestOffset> nearest;  // the figure nearest the middle of the view, ahead of it
    double nearestLean = 0.0;            // radians
    Vector3 unknownAxes;                 // the lengths of the last unknown one's axes
};

class FigureFinder {
  public:
    // The game begins to draw from this place in the world, metres. Whose figure to look for, with the game's own
    // camera, and the walker of the frame before or the rider of this one.
    void started(const Vector3 &from, Role role, const Pose &gameCamera,
                 const std::optional<Pose> &last = std::nullopt);

    // The shader constants the game gives while it draws.
    void constants(std::span<const float> data);

    // The game begins with another object: what it draws from now on is no figure, until it gives joints again, or an
    // object in the very place of the last figure. The game draws a figure in parts, and gives the joints only once.
    void objectStarts() {
        figure_.reset();
    }

    // The figure the game draws now, any of them.
    const std::optional<Pose> &figure() const {
        return figure_;
    }

    // The one in the role, in what was drawn. A driver's place is between the hips and the seat, turned as the seat is,
    // with -z ahead; a walker's is between the feet.
    const std::optional<Pose> &found() const {
        return found_;
    }

    // Whether what each search saw is kept, for the log: some sums for every figure of every eye.
    void noteSearches(bool noting) {
        noting_ = noting;
    }

    const FigureSearch &search() const {
        return search_;
    }

  private:
    void note(const Pose &figure);

    static constexpr std::size_t kObjectFloats = 60;  // of an object: first a matrix with the view in it, then its own
    static constexpr std::size_t kModelFloats = 16;

    Vector3 from_;
    Pose gameCamera_;
    std::optional<Pose> last_;
    Role role_ = Role::driver;
    std::array<float, kObjectFloats> object_{};  // the last one given
    std::optional<Pose> found_;
    std::optional<Pose> figure_;
    std::optional<Pose> lastFigure_;                  // since started
    std::array<float, kModelFloats> lastFigureAt_{};  // its object's own matrix
    double off_ = 0.0;                                // how far the one found is from where it should be, metres
    FigureSearch search_;
    bool noting_ = false;
};

}  // namespace dtvr::stereo
