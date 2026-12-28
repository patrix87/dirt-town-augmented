// mirror_rota.cpp - the mirrors of a run found among those of the last frame, and whose turn it is.
#include "stereo/mirror_rota.h"
#include <algorithm>

namespace dtvr::stereo {

// The place of the mirror this glass was in the last frame or in this one, the nearest not taken by another of this
// run.
std::size_t MirrorRota::find(const MirrorGlass &glass) const {
    constexpr double kMostMoved = 0.3;  // metres from the camera, in a frame or between the eyes
    constexpr double kSameWay = 0.9;    // the cosine of 26 degrees
    double nearest = kMostMoved * kMostMoved;
    std::size_t found = kNoMirror;
    for (std::size_t i = 0; i < kept_.size(); i++) {
        const Kept &kept = kept_.at(i);
        const Vector3 moved = glass.centre - kept.glass.centre;
        const double distance = dot(moved, moved);
        const bool taken = std::ranges::find(places_.begin(), places_.begin() + static_cast<std::ptrdiff_t>(count_),
                                             i) != places_.begin() + static_cast<std::ptrdiff_t>(count_);
        if (kept.seen != 0 && !taken && distance < nearest && dot(glass.normal, kept.glass.normal) > kSameWay) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}

// Whether every viewer of this run has the mirror's last picture: one drawn since for another viewer only is of another
// moment.
bool MirrorRota::hasPicture(const Kept &kept) const {
    const auto has = [&kept](std::size_t viewer) {
        return kept.drawn != 0 && kept.pictures.at(viewer) == kept.drawn;
    };
    return has(viewers_.first) && (!viewers_.other || has(*viewers_.other));
}

void MirrorRota::listed(std::span<const MirrorGlass> glasses, const MirrorViewers &viewers) {
    viewers_ = viewers;
    count_ = 0;
    for (Kept &kept : kept_) {
        if (kept.seen + 1 < frame_) {
            kept = {};  // out of sight for a frame: its picture is old
        }
    }
    bool any = false;
    std::size_t oldest = 0;
    const std::size_t all = std::min(glasses.size(), places_.size());
    for (std::size_t i = 0; i < all; i++) {
        std::size_t place = find(glasses[i]);
        if (place == kNoMirror) {
            const auto free = std::ranges::find(kept_, std::uint64_t{0}, &Kept::seen);
            place = free != kept_.end() ? static_cast<std::size_t>(free - kept_.begin()) : kNoMirror;
        }
        if (place == kNoMirror) {
            forget();  // never: more mirrors came into sight in a frame than there are; the next frame draws them all
            return;
        }
        Kept &kept = kept_.at(place);
        kept.glass = glasses[i];
        kept.seen = frame_;
        places_.at(i) = place;
        count_ = i + 1;
        // Drawn by an earlier run of this frame, for another viewer; or not there; or passed over too often, as one
        // that only this run sees may be.
        due_.at(i) = kept.drawn == frame_ || !hasPicture(kept) || frame_ - kept.drawn > all;
        any = any || due_.at(i);
        oldest = kept.drawn < kept_.at(places_.at(oldest)).drawn ? i : oldest;
    }
    if (!any && count_ != 0) {
        due_.at(oldest) = true;
    }
}

void MirrorRota::drew(std::size_t mirror) {
    if (mirror >= count_) {
        return;
    }
    Kept &kept = kept_.at(places_.at(mirror));
    kept.drawn = frame_;
    kept.pictures.at(viewers_.first) = frame_;
    if (viewers_.other) {
        kept.pictures.at(*viewers_.other) = frame_;
    }
}

}  // namespace dtvr::stereo
