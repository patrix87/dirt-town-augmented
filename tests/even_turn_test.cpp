// even_turn_test.cpp - the player's turning of the view shown in even steps, whatever refreshes are missed.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <vector>
#include "common/even_turn.h"
#include "common/live_settings.h"
#include "common/settings.h"
#include "common/turn_evenness.h"
#include "stereo/look_around.h"
#include "stereo/walk_view.h"
#include "test.h"

namespace {

constexpr double kDegree = std::numbers::pi / 180.0;
constexpr std::int64_t kRefreshNs = 6'944'444;  // 144 Hz
constexpr double kRefresh = 6'944'444e-9;       // seconds
constexpr double kSpeed = 120.0 * kDegree;      // a second, a stick's
constexpr double kSlight = 0.01 * kDegree;      // too little to see
constexpr double kRounding = 1e-12;             // radians
constexpr float kFloatRounding = 1e-6f;

struct Shown {
    double game = 0.0;     // radians
    double view = 0.0;     // radians
    double seconds = 0.0;  // since the last frame
};

// A stick held for some frames and let go, with refreshes missed now and then: every frame's headings. late: the game
// turns before the headset is waited for, by the frame before's time.
std::vector<Shown> turnStick(bool late, int held, int after) {
    constexpr std::array<int, 11> kRefreshes{1, 1, 2, 1, 2, 2, 1, 1, 1, 2, 1};  // each frame is shown for
    dtvr::TurnTimer timer;
    dtvr::EvenTurn even;
    std::vector<Shown> frames;
    std::int64_t now = 0;
    constexpr double kStart = 3.0;  // radians: it goes around
    double heading = kStart;
    double before = kRefresh;
    for (int i = 0; i < held + after; i++) {
        const int refreshes = kRefreshes.at(static_cast<std::size_t>(i) % kRefreshes.size());
        now += refreshes * kRefreshNs;
        const double step = refreshes * kRefresh;
        heading += i > 0 && i < held ? kSpeed * (late ? before : step) : 0.0;
        before = step;
        const std::optional<dtvr::TurnFrame> frame = timer.next(now, !late);
        frames.push_back({.game = heading, .view = frame ? even.update(heading, *frame) : heading, .seconds = step});
        if (!frame) {
            even.reset();
        }
    }
    return frames;
}

}  // namespace

TEST(even_turn_shows_a_stick_evenly_whatever_refreshes_are_missed) {
    constexpr int kHeld = 200;
    constexpr int kLearned = 100;  // frames, a second
    constexpr double kSeen = 0.8 * kDegree;
    for (const bool late : {false, true}) {
        const std::vector<Shown> frames = turnStick(late, kHeld, 0);
        double most = 0.0;
        double gameMost = 0.0;
        for (std::size_t i = kLearned; i < frames.size(); i++) {
            const double even = kSpeed * frames[i].seconds;
            most = std::max(most, std::fabs(frames[i].view - frames[i - 1].view - even));
            gameMost = std::max(gameMost, std::fabs(frames[i].game - frames[i - 1].game - even));
            // Behind the game's, but no more than the time it is shown late by.
            CHECK(frames[i].view < frames[i].game);
            CHECK(frames[i].game - frames[i].view < kSpeed * dtvr::EvenTurn::kBehind + kSlight);
        }
        CHECK(most < kSlight);
        CHECK(!late || gameMost > kSeen);  // a refresh's turn, which was seen
    }
}

TEST(even_turn_stops_without_swinging_back) {
    constexpr int kHeld = 100;
    constexpr int kAfter = 60;
    for (const bool late : {false, true}) {
        const std::vector<Shown> frames = turnStick(late, kHeld, kAfter);
        for (std::size_t i = 1; i < frames.size(); i++) {
            CHECK(frames[i].view >= frames[i - 1].view - kRounding);
            CHECK(frames[i].view <= frames[i].game + kRounding);
        }
        CHECK(std::fabs(frames.back().view - frames.back().game) < kSlight);
    }
}

TEST(even_turn_shows_a_jump_at_once_and_is_never_far_behind) {
    const dtvr::TurnFrame frame{.shown = kRefresh, .game = kRefresh, .late = false};
    constexpr double kTurn = 5.0 * kDegree;
    constexpr double kElsewhere = 90.0 * kDegree;
    constexpr double kFlick = 30.0 * kDegree;  // a frame
    constexpr int kFlicks = 5;
    dtvr::EvenTurn even;
    CHECK(even.update(0.0, frame) == 0.0);
    const double shown = even.update(kTurn, frame);
    CHECK(shown >= 0.0 && shown < kTurn);
    CHECK(even.update(kElsewhere, frame) == kElsewhere);  // put somewhere else
    CHECK(even.update(kElsewhere, frame) == kElsewhere);  // and nothing goes on from before
    double heading = kElsewhere;
    for (int i = 0; i < kFlicks; i++) {
        heading += kFlick;
        CHECK(heading - even.update(heading, frame) <= dtvr::EvenTurn::kFarthest + kRounding);
    }
    // Once around, the same heading as the game may give it: no jump.
    even.reset();
    constexpr double kBeside = std::numbers::pi - 0.01;  // of half a turn
    CHECK(even.update(kBeside, frame) == kBeside);
    const double around = even.update(-kBeside, frame);
    CHECK(around <= -kBeside && around >= kBeside - 2.0 * std::numbers::pi - kRounding);
}

TEST(turn_timer_tells_steps_and_starts_over_after_a_pause) {
    constexpr double kNear = 1e-9;  // seconds
    // When frames are shown, refreshes: one is missed before the second and before the fourth of these.
    constexpr std::array<std::int64_t, 4> kShownAt{2, 4, 5, 7};
    dtvr::TurnTimer timer;
    CHECK(!timer.next(kRefreshNs, false));
    const auto near = [](double value, double wanted) {
        return std::fabs(value - wanted) < kNear;
    };
    std::optional<dtvr::TurnFrame> frame = timer.next(kShownAt[0] * kRefreshNs, false);
    CHECK(frame && frame->late && near(frame->shown, kRefresh) && near(frame->game, kRefresh));
    frame = timer.next(kShownAt[1] * kRefreshNs, false);  // a refresh was missed: the game knows it a frame later
    CHECK(frame && near(frame->shown, 2 * kRefresh) && near(frame->game, kRefresh));
    frame = timer.next(kShownAt[2] * kRefreshNs, false);
    CHECK(frame && near(frame->shown, kRefresh) && near(frame->game, 2 * kRefresh));
    frame = timer.next(kShownAt[3] * kRefreshNs, true);  // waited for at the last frame's end: the game knew it
    CHECK(frame && !frame->late && near(frame->shown, 2 * kRefresh) && near(frame->game, 2 * kRefresh));
    CHECK(!timer.next(kShownAt[3] * kRefreshNs, true));  // the same frame again
    CHECK(!timer.next(107 * kRefreshNs, true));          // loading
    CHECK(timer.next(108 * kRefreshNs, true));
    timer.reset();
    CHECK(!timer.next(109 * kRefreshNs, true));
}

TEST(walk_view_and_look_around_show_the_players_turn_evenly) {
    const dtvr::TurnFrame frame{.shown = kRefresh, .game = kRefresh, .late = false};
    constexpr float kYaw = 0.05f;  // radians
    constexpr float kFartherYaw = 0.1f;
    constexpr double kFrameTime = 0.01;  // seconds
    constexpr double kMouse = 10.0;      // counts
    dtvr::stereo::GameCamera game;
    dtvr::stereo::WalkView walk;
    const dtvr::Pose walker{};
    CHECK(walk.camera(game, walker, 0.0, frame).yaw == 0.0f);
    game.yaw = kYaw;
    const float shown = walk.camera(game, walker, 0.0, frame).yaw;
    CHECK(shown >= 0.0f && shown < game.yaw);
    CHECK(std::fabs(walk.behind().heading - (game.yaw - shown)) < kFloatRounding);
    CHECK(walk.camera(game, walker, 0.0).yaw == game.yaw);  // not evened out
    CHECK(walk.behind().heading == 0.0);
    // In the cab the machine's own turn is not the player's: the view turns with the seat at once.
    dtvr::stereo::LookAround look;
    dtvr::stereo::LookInput input;
    dtvr::stereo::GameCamera seat;
    look.update(seat, seat, input, 0.0, frame);
    seat.yaw = kYaw;
    look.update(seat, seat, input, kFrameTime, frame);
    CHECK(std::fabs(look.turned(seat).yaw - seat.yaw) < kFloatRounding);
    // The player's is evened out.
    dtvr::stereo::GameCamera looking = seat;
    looking.yaw = kFartherYaw;
    input.mouseMoved(kMouse, 0.0, false);
    look.update(looking, seat, input, 2.0 * kFrameTime, frame);
    CHECK(look.turned(seat).yaw < looking.yaw);
    CHECK(look.turned(seat).yaw + look.behind().heading - looking.yaw < kFloatRounding);
    look.center();
    CHECK(std::fabs(look.turned(seat).yaw - seat.yaw) < kFloatRounding);
}

TEST(turn_evenness_tells_the_games_steps_from_the_shown) {
    dtvr::TurnEvenness evenness;
    double heading = 0.0;
    double shown = 0.0;
    constexpr int kFrames = 100;
    constexpr double kLonger = 1.5;    // of a step
    constexpr double kUneven = 100.0;  // percent: from half a step to one and a half
    constexpr double kClose = 0.1;
    for (int i = 0; i < kFrames; i++) {
        heading += kSpeed * kRefresh * (i % 2 == 0 ? 0.5 : kLonger);
        shown += kSpeed * kRefresh;
        evenness.add(heading, shown, kRefresh);
    }
    const std::optional<dtvr::TurnEvenness::Report> report = evenness.take();
    CHECK(report && std::fabs(report->gamePart - kUneven) < kClose && report->shownPart < kClose);
    CHECK(report && std::fabs(report->speed - kSpeed / kDegree) < kClose && report->frames == kFrames - 2);
    CHECK(!evenness.take());  // nothing turned since
}
