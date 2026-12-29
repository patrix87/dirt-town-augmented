// boarding.h - when the view recenters by itself: once, as the player gets into or out of a vehicle, in the first frame
// in which the view is at its new place, so that the player sees one cut. Pure code: nothing here knows the game.
#pragma once
#include <cstdint>
#include <optional>

namespace dtvr::stereo {

class Boarding {
  public:
    static constexpr std::int32_t kOnFoot = -1;
    // The view is waited for this long at most, seconds: the seat is found one or two frames after the game shows its
    // cab, and the rider of the first bike after as many. Where neither is found the view stays behind the machine.
    static constexpr double kLongest = 0.5;
    // After this long without knowing where the player is, seconds, as in the main menu and while a site loads, the
    // next place is where the player starts and no change.
    static constexpr double kForgotten = 1.0;

    // What a frame tells. There may be frames that tell nothing.
    struct Frame {
        const void *site = nullptr;         // the game's world: another one is another site
        std::optional<std::int32_t> place;  // the vehicle the player is in or on, by its number, or kOnFoot
        bool arrived = false;               // the view is where it stays in that place
        bool ready = true;                  // the view can be recentered in this frame
        double now = 0.0;                   // seconds
    };

    // For each frame. Whether to recenter now. A place that lasts only while the view is not there yet, as a name read
    // wrongly for a frame, changes nothing.
    bool update(const Frame &frame) {
        if (!frame.place) {
            return false;
        }
        const bool goesOn = knownAt_ && frame.now - *knownAt_ <= kForgotten && frame.site == site_;
        knownAt_ = frame.now;
        site_ = frame.site;
        if (!goesOn || *frame.place == place_) {
            place_ = *frame.place;
            changedAt_.reset();
            return false;
        }
        changedAt_ = changedAt_.value_or(frame.now);
        const bool there = frame.arrived || frame.now - *changedAt_ >= kLongest;
        if (!there || !frame.ready) {
            return false;
        }
        place_ = *frame.place;
        changedAt_.reset();
        return true;
    }

  private:
    const void *site_ = nullptr;
    std::int32_t place_ = kOnFoot;     // that the view was last recentered for, or began in
    std::optional<double> knownAt_;    // when the player's place was last known, seconds
    std::optional<double> changedAt_;  // since when it is another than place_
};

}  // namespace dtvr::stereo
