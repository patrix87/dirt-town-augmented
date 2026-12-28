// mirror_rota.h - which of the machine's mirrors is drawn anew in a frame, and which keeps its last picture.
//
// One a frame, in turn (product owner, 2026-12-27: "they can lag behind a few frames, it is not an issue"): of three in
// sight each every third frame, of two every second. A mirror whose last picture is not there is drawn at once: one
// that was not in sight in the last frame, and all of them after forget().
//
// The game has its mirrors in another order as the head moves, the largest first, and drops those out of sight: so each
// is known by where its glass is from the camera, which changes little from frame to frame in a cab, and its picture
// has a place of its own for as long as it is in sight. A frame may have more than one run of the renderer, each for a
// viewer of its own (an eye, or both, and the Streamer View): the later ones draw the mirror the first one drew, so
// that both eyes see pictures of the same moment. Pure; on the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include "stereo/mirror_turn.h"

namespace dtvr::stereo {

constexpr std::size_t kMirrorViewers = 3;    // the two eyes and the Streamer View
constexpr std::size_t kKeptMirrors = 6;      // places for pictures: the viewers may see different ones at the edges
constexpr std::size_t kNoMirror = SIZE_MAX;  // no place

// Whom a run of the renderer draws for: an eye, and in One Run the other one too.
struct MirrorViewers {
    std::size_t first = 0;
    std::optional<std::size_t> other;
};

class MirrorRota {
  public:
    // A frame begins, before its first run.
    void frameStarted() {
        frame_++;
    }

    // No picture kept is to be shown again.
    void forget() {
        kept_ = {};
        count_ = 0;
    }

    // The mirrors of a run, in the game's order, at most kMostMirrors: decides which it draws.
    void listed(std::span<const MirrorGlass> glasses, const MirrorViewers &viewers);

    // Whether the run draws this one of them; else its last picture is shown.
    bool draws(std::size_t mirror) const {
        return mirror < count_ && due_.at(mirror);
    }

    // The run has drawn it, for its viewers.
    void drew(std::size_t mirror);

    // Where its picture is kept, for each viewer.
    std::size_t placeOf(std::size_t mirror) const {
        return mirror < count_ ? places_.at(mirror) : kNoMirror;
    }

    // How many mirrors the run has.
    std::size_t count() const {
        return count_;
    }

  private:
    // A mirror in sight. Frames are counted from 1; 0: never.
    struct Kept {
        MirrorGlass glass;
        std::uint64_t seen = 0;                                // the last frame it was listed in
        std::uint64_t drawn = 0;                               // and drawn in
        std::array<std::uint64_t, kMirrorViewers> pictures{};  // the frame each viewer's picture is of
    };

    std::size_t find(const MirrorGlass &glass) const;
    bool hasPicture(const Kept &kept) const;

    std::uint64_t frame_ = 1;
    std::array<Kept, kKeptMirrors> kept_{};
    std::array<std::size_t, kMostMirrors> places_{};  // of this run's mirrors, in kept_
    std::array<bool, kMostMirrors> due_{};
    std::size_t count_ = 0;
    MirrorViewers viewers_;
};

}  // namespace dtvr::stereo
