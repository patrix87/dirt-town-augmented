// boarding_test.cpp - the view recenters by itself once as the player gets into or out of a vehicle, and only then.
#include <cstdint>
#include <optional>
#include "stereo/boarding.h"
#include "test.h"

using dtvr::stereo::Boarding;

namespace {

constexpr double kFrame = 1.0 / 90.0;  // seconds
constexpr std::int32_t kLoader = 4;
constexpr std::int32_t kBike = 7;
constexpr int kWhile = 200;  // frames, longer than anything is waited for

// A game played frame by frame, that began on foot.
struct Play {
    Boarding boarding;
    int world = 0;
    const void *site = &world;
    double now = 0.0;

    Play() {
        CHECK(frames(Boarding::kOnFoot, true, kWhile) == 0);
    }

    bool frame(const std::optional<std::int32_t> &place, bool arrived, bool ready = true) {
        now += kFrame;
        return boarding.update({.site = site, .place = place, .arrived = arrived, .ready = ready, .now = now});
    }

    // How often it recentered in so many frames.
    int frames(const std::optional<std::int32_t> &place, bool arrived, int count) {
        int times = 0;
        for (int i = 0; i < count; i++) {
            times += frame(place, arrived) ? 1 : 0;
        }
        return times;
    }
};

}  // namespace

TEST(boarding_recenters_once_in_the_first_frame_at_the_new_place) {
    Play play;
    CHECK(!play.frame(kLoader, false));  // seated, and the view still behind the machine
    CHECK(!play.frame(kLoader, false));
    CHECK(play.frame(kLoader, true));
    CHECK(play.frames(kLoader, true, kWhile) == 0);
    CHECK(play.frames(kLoader, false, kWhile) == 0);  // the chase view chosen,
    CHECK(play.frames(kLoader, true, kWhile) == 0);   // and the cab again
    CHECK(play.frame(kBike, true));                   // from one straight into another
    CHECK(play.frame(Boarding::kOnFoot, true));       // off it, with the walker found at once
    CHECK(play.frames(Boarding::kOnFoot, true, kWhile) == 0);
}

TEST(boarding_does_not_wait_forever_for_the_view) {
    Play play;
    const double since = play.now;
    int frames = 0;
    while (!play.frame(kLoader, false) && frames < kWhile) {
        frames++;
    }
    CHECK_NEAR(play.now - since, Boarding::kLongest, 2.0 * kFrame);
    CHECK(play.frames(kLoader, true, kWhile) == 0);  // the cab later on is only another view
}

TEST(boarding_waits_for_a_frame_with_the_headsets_views) {
    Play play;
    CHECK(!play.frame(kBike, true, false));
    CHECK(!play.frame(kBike, true, false));
    CHECK(play.frame(kBike, true, true));
    CHECK(!play.frame(kBike, true, true));
}

TEST(boarding_ignores_a_place_missing_or_wrong_for_a_moment) {
    constexpr int kFew = 5;
    Play play;
    CHECK(play.frame(kLoader, true));
    CHECK(play.frames(std::nullopt, false, kFew) == 0);
    CHECK(play.frames(kLoader, true, kFew) == 0);
    CHECK(play.frames(kBike, false, 1) == 0);  // for a frame, with the view not there
    CHECK(play.frames(kLoader, true, kWhile) == 0);
    // Got out while the place could not be read: still a change.
    CHECK(play.frames(std::nullopt, false, kFew) == 0);
    CHECK(play.frame(Boarding::kOnFoot, true));
}

TEST(boarding_is_not_a_site_that_loads) {
    Play play;
    CHECK(play.frames(std::nullopt, false, kWhile) == 0);  // the main menu
    CHECK(play.frames(kLoader, true, kWhile) == 0);        // a site that begins in a machine
    int other = 0;
    play.site = &other;  // another site at once
    CHECK(play.frames(Boarding::kOnFoot, true, kWhile) == 0);
    CHECK(play.frame(kLoader, true));
}
