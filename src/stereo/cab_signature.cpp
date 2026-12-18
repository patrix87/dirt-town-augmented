// cab_signature.cpp - the largest meshes that move with the seat.
#include "stereo/cab_signature.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

namespace dtvr::stereo {
namespace {

constexpr std::size_t kObjectFloats = 60;
constexpr std::size_t kModelAt = 16;  // the object's own matrix in its block, by columns
constexpr std::size_t kColumn = 4;

Vector3 column(std::span<const float> block, std::size_t index) {
    const std::span values = block.subspan(kModelAt + index * kColumn, 3);
    return {values[0], values[1], values[2]};
}

}  // namespace

std::string keyText(const CabKey &key) {
    return std::format("{} {} {}", key[0], key[1], key[2]);
}

void CabSignature::begin(const Pose &seat, const Vector3 &from) {
    from_ = from;
    seat_ = seat.place;
    seatAxes_ = {rotate(seat.turn, {1.0, 0.0, 0.0}), rotate(seat.turn, {0.0, 1.0, 0.0}),
                 rotate(seat.turn, {0.0, 0.0, 1.0})};
    attached_ = false;
    largest_ = {};
}

// A mesh of the cab has its axes along the seat's, in any order, and is near it. Its own origin may be the machine's,
// a few metres from the seat.
void CabSignature::constants(std::span<const float> data) {
    constexpr double kAligned = 0.9999;  // of the cosine: 0.8 degrees
    constexpr double kNear = 5.0;        // metres
    if (data.size() != kObjectFloats) {
        return;
    }
    const Vector3 toObject = from_ + column(data, 3) - seat_;
    attached_ = dot(toObject, toObject) < kNear * kNear;
    for (std::size_t i = 0; i < 3 && attached_; i++) {
        const Vector3 axis = column(data, i);
        const double length = std::sqrt(dot(axis, axis));
        attached_ = length > 0.0 && std::ranges::any_of(seatAxes_, [&axis, length](const Vector3 &seatAxis) {
                        return std::fabs(dot(axis, seatAxis)) > kAligned * length;
                    });
    }
}

void CabSignature::drawn(std::uint32_t elements) {
    if (!attached_ || elements <= largest_.back()) {
        return;
    }
    largest_.back() = elements;
    std::ranges::sort(largest_, std::greater{});
}

std::optional<CabKey> CabSignature::result() const {
    return largest_.front() == 0 ? std::nullopt : std::optional(largest_);
}

}  // namespace dtvr::stereo
