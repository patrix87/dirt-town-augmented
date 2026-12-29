// figure_memory.h - the player's own figure from the game's memory, before the game draws.
// The game draws a figure from a list of its own, which has the figure's place and turn. The mod looks for the place it
// knows from the drawing, sees whether it is right before each drawing, and then reads it there. No address or order is
// built in, only how the two are laid out. Where that is not found, the caller has to go on asking the renderer.
// Runs on the game's render thread.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "common/geometry.h"
#include "gamedata/player_places.h"
#include "stereo/figure_finder.h"

namespace dtvr::stereo {

// A part of the game's memory, in its own addresses.
struct MemoryRange {
    std::uint64_t from = 0;
    std::size_t bytes = 0;
};

// The game's list of what it draws in this frame, read from the world its renderer is given; nothing when it does not
// look like one.
std::optional<MemoryRange> drawListIn(const void *world, const gamedata::DrawListPlaces &places);

// Where the player's figure's place is in this frame's draw list, by the game's table of figures, as the address the
// figure is read at; nothing when the table does not have it.
std::optional<std::uint64_t> listedFigure(const void *world, const gamedata::DrawListPlaces &list,
                                          const gamedata::FigurePlaces &figures);

// A dirt bike or a snowmobile, as the game draws it in a frame.
struct Ride {
    std::optional<Pose> rider;  // where the game draws the rider, in step with the bike's parts; none without one
};

// That machine of the game's machine list, by the game's table of dirt bikes and snowmobiles in this frame; nothing
// when it is neither. A few copies of memory, some microseconds.
std::optional<Ride> rideOn(const void *world, const gamedata::DrawListPlaces &list, const gamedata::RidePlaces &rides,
                           std::int32_t machine);

class FigureMemory {
  public:
    explicit FigureMemory(Role role) : role_(role) {}

    // Before the game draws a frame: the figure, once it is known where to read it. With the game's own camera, and
    // the walker of the frame before.
    std::optional<Pose> read(const Pose &gameCamera, const std::optional<Pose> &last = std::nullopt);

    // Before read, in each frame: where the game's table of figures says the figure is. It is read there once that
    // was right in a frame's drawing, with no search; never, when it was not right in the first 30 frames.
    void listed(std::optional<std::uint64_t> place) {
        listed_ = place;
    }

    bool wantsListed() const {
        return !listedGivenUp_;
    }

    // The figure where that table has it in this frame, right or not: where to look for it in what the game draws.
    std::optional<Pose> listedNow() const;

    // The figure in the same frame, when the renderer had to be asked. Looks for it in the list the game draws from,
    // when that is known, else in a part of all the memory in each frame.
    void learn(const Pose &figure, const std::optional<MemoryRange> &drawList);

    // The figure the game has drawn in the same frame: a place that was read wrongly is not read again.
    void check(const Pose &drawn);

    // There is no such figure now. Places stay, as the next one may be in the same ones.
    void leave();

  private:
    struct Place {
        std::uint64_t address = 0;
        std::optional<Pose> figure;  // read there before this frame
        int right = 0;               // frames in which it was right
        int moving = 0;              // of them, those in which the figure moved
    };

    void checkListed(const Pose &drawn);
    void keepRight(const Pose &figure);
    void countRight(const Pose &figure);
    void search(const Pose &figure);
    void searchPart(std::uint64_t from, std::size_t size, const Pose &figure);

    Role role_;
    std::vector<Place> places_;
    std::vector<double> part_;  // a copy of the memory being searched
    std::uint64_t searchedTo_ = 0;
    int searches_ = 0;                     // of all the memory, since something was found
    std::optional<Pose> known_;            // the figure in the frame before
    bool reading_ = false;                 // the last one came from here
    bool checked_ = false;                 // the last frame's drawing showed it
    bool counted_ = false;                 // this frame's figure is counted
    std::optional<std::uint64_t> listed_;  // by the game's table of figures, this frame
    int listedWrong_ = 0;                  // frames in a row
    bool listedTrusted_ = false;           // right in the last frame's drawing
    bool listedEverRight_ = false;
    bool listedGivenUp_ = false;
};

}  // namespace dtvr::stereo
