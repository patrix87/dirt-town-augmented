// cab_signature.h - which machine the player sits in, known by the meshes the game draws it with: the three largest
// that keep their place and turn to the seat, such as the cab's shell, its inside and its glass. The same model has the
// same meshes in every run, whatever the driver's head does. A game update or a mod that changes the model makes it
// another machine.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include "common/geometry.h"

namespace dtvr::stereo {

// The numbers of indices of the three largest meshes, largest first; 0 where there are fewer.
using CabKey = std::array<std::uint32_t, 3>;

// Such as "18432 2106 960", for the settings file.
std::string keyText(const CabKey &key);

class CabSignature {
  public:
    // Before the game draws an eye. seat: in the world, as the figure finder gives it. from: where the game draws from,
    // in the world, metres.
    void begin(const Pose &seat, const Vector3 &from);

    // The game begins with another object.
    void objectStarts() {
        attached_ = false;
    }

    // The shader constants the game gives: an object's are 60 floats, its own matrix at 16, relative to `from`.
    void constants(std::span<const float> data);

    // The game draws the object now with this many indices or vertices; 0 when it does not tell.
    void drawn(std::uint32_t elements);

    // After the eye: nothing when no mesh kept its place to the seat.
    std::optional<CabKey> result() const;

  private:
    Vector3 from_;
    Vector3 seat_;
    std::array<Vector3, 3> seatAxes_{};
    bool attached_ = false;  // the object now keeps its place and turn to the seat
    CabKey largest_{};
};

}  // namespace dtvr::stereo
