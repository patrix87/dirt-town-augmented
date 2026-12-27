// connection_state_test.cpp - the unit tests of the headset's connection: when it is looked for by itself, when only
// the player's key starts the VR software again, when it gives up, and what the player is told.
#include <array>
#include <string>
#include "common/texts.h"
#include "test.h"
#include "xr/connection_state.h"
#include "xr/connection_words.h"

using dtvr::xr::ConnectionState;
using dtvr::xr::Ending;
using dtvr::xr::Notice;
using dtvr::xr::SearchResult;
using dtvr::xr::SessionResult;
using Action = ConnectionState::Action;
using State = ConnectionState::State;
using Step = ConnectionState::Step;

namespace {

// A connection with its session open, from the start of the game at `now`, seconds.
ConnectionState connectedAt(double now) {
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    static_cast<void>(state.searched(SearchResult::found, now));
    static_cast<void>(state.sessionOpened(SessionResult::open, now));
    return state;
}

// The looking finds the headset again and its session opens.
void reconnect(ConnectionState &state, double now) {
    static_cast<void>(state.searched(SearchResult::found, now));
    static_cast<void>(state.sessionOpened(SessionResult::open, now));
}

}  // namespace

TEST(until_the_player_asks_for_vr_nothing_is_done) {
    ConnectionState state;
    CHECK(state.state() == State::off);
    CHECK(state.searched(SearchResult::found, 1.0) == Step{});
}

TEST(a_headset_there_at_the_start_is_connected) {
    ConnectionState state;
    CHECK(state.playerAsks().action == Action::create);
    CHECK(state.searched(SearchResult::found, 1.0) == Step{.action = Action::openSession});
    CHECK(state.sessionOpened(SessionResult::open, 1.0) == Step{});
    CHECK(state.state() == State::connected);
    CHECK(state.playerAsks() == Step{});
}

TEST(an_absent_headset_is_told_once_and_looked_for_until_it_answers) {
    constexpr double kLater = 3.0;  // seconds
    constexpr double kLast = 5.0;
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    CHECK((state.searched(SearchResult::absent, 1.0) == Step{.action = Action::look, .notice = Notice::noHeadset}));
    CHECK((state.searched(SearchResult::absent, kLater) == Step{.action = Action::look}));
    CHECK(state.searched(SearchResult::found, kLast) == Step{.action = Action::openSession});
}

TEST(without_vr_software_only_the_key_tries_again_one_attempt_a_press) {
    constexpr double kLater = 9.0;  // seconds
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    CHECK((state.searched(SearchResult::noRuntime, 1.0) ==
           Step{.action = Action::dropInstance, .notice = Notice::noRuntime}));
    CHECK(state.state() == State::waiting);
    CHECK((state.playerAsks() == Step{.action = Action::create, .notice = Notice::searching}));
    CHECK(state.playerAsks() == Step{});  // while the attempt runs
    CHECK(state.searched(SearchResult::found, kLater) == Step{.action = Action::openSession});
    CHECK(state.playerAsks() == Step{});
}

TEST(the_key_asks_with_a_new_instance_also_while_the_old_one_is_asked) {
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    static_cast<void>(state.searched(SearchResult::absent, 1.0));
    CHECK(state.playerAsks().action == Action::create);
    CHECK(state.searched(SearchResult::absent, 2.0).notice == Notice::noHeadset);  // the player asked: told again
}

TEST(a_headset_that_drops_out_comes_back_by_itself) {
    ConnectionState state = connectedAt(0.0);
    constexpr int kTimes = 10;  // as often as it likes
    for (int i = 1; i <= kTimes; i++) {
        CHECK((state.sessionEnded(Ending::lost, true, i) == Step{.action = Action::look, .notice = Notice::lost}));
        reconnect(state, i + 0.5);
        CHECK(state.state() == State::connected);
    }
}

TEST(vr_software_that_closes_or_asks_the_game_to_leave_waits_for_the_key) {
    constexpr double kEnds = 10.0;  // seconds
    constexpr double kAnswer = 12.0;
    constexpr double kGone = 9.0;
    for (const Ending why : {Ending::exiting, Ending::instanceLost}) {
        ConnectionState state = connectedAt(0.0);
        CHECK((state.sessionEnded(why, true, kEnds) == Step{.action = Action::dropInstance, .notice = Notice::closed}));
        CHECK(state.state() == State::waiting);
        CHECK(state.searched(SearchResult::found, kAnswer) == Step{});  // an answer from before counts no more
        CHECK(state.playerAsks().action == Action::create);
    }
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    static_cast<void>(state.searched(SearchResult::absent, 1.0));
    CHECK((state.searched(SearchResult::instanceLost, kGone) ==
           Step{.action = Action::dropInstance, .notice = Notice::closed}));
}

TEST(a_call_that_always_fails_is_given_up_after_three_times_in_a_minute) {
    constexpr std::array<double, 3> kFails{10.0, 13.0, 15.0};  // seconds
    constexpr double kBack = 12.0;
    constexpr double kKeyPressed = 20.0;
    constexpr double kAfterKey = 21.0;
    ConnectionState state = connectedAt(0.0);
    CHECK(
        (state.sessionEnded(Ending::failed, true, kFails[0]) == Step{.action = Action::look, .notice = Notice::lost}));
    reconnect(state, kBack);
    CHECK((state.sessionEnded(Ending::failed, false, kFails[1]) == Step{.action = Action::look}));  // told already
    static_cast<void>(state.searched(SearchResult::found, kFails[2]));
    CHECK((state.sessionOpened(SessionResult::failed, kFails[2]) ==
           Step{.action = Action::dropInstance, .notice = Notice::keepsFailing}));
    CHECK(state.state() == State::waiting);
    // The key counts afresh.
    static_cast<void>(state.playerAsks());
    reconnect(state, kKeyPressed);
    CHECK(state.sessionEnded(Ending::failed, true, kAfterKey).action == Action::look);
}

TEST(failures_far_apart_are_not_added_up) {
    ConnectionState state = connectedAt(0.0);
    constexpr double kApart = 40.0;  // seconds: never three in a minute
    constexpr int kTimes = 5;
    for (int i = 1; i <= kTimes; i++) {
        CHECK(state.sessionEnded(Ending::failed, true, i * kApart).action == Action::look);
        reconnect(state, i * kApart + 2.0);
    }
}

TEST(a_session_lost_before_its_first_frame_counts_as_a_failure) {
    constexpr std::array<double, 2> kBack{3.0, 6.0};  // seconds
    constexpr std::array<double, 2> kLost{4.0, 7.0};
    ConnectionState state = connectedAt(0.0);
    CHECK(state.sessionEnded(Ending::lost, false, 1.0).action == Action::look);
    reconnect(state, kBack[0]);
    CHECK(state.sessionEnded(Ending::lost, false, kLost[0]).action == Action::look);
    reconnect(state, kBack[1]);
    CHECK(state.sessionEnded(Ending::lost, false, kLost[1]).notice == Notice::keepsFailing);
}

TEST(the_player_leaves_vr_and_nothing_connects_until_they_ask_again) {
    ConnectionState state = connectedAt(0.0);
    CHECK(state.playerLeaves() == Step{.action = Action::leaveSession});
    CHECK(state.state() == State::leaving);
    CHECK(state.playerLeaves() == Step{} && state.playerAsks() == Step{});  // while the session ends
    CHECK((state.sessionEnded(Ending::exiting, true, 1.0) ==
           Step{.action = Action::dropInstance, .notice = Notice::left}));
    CHECK(state.state() == State::waiting);
    CHECK(state.searched(SearchResult::found, 2.0) == Step{});
    CHECK((state.playerAsks() == Step{.action = Action::create, .notice = Notice::searching}));
}

TEST(a_headset_that_drops_out_as_the_player_leaves_does_not_come_back) {
    for (const Ending why : {Ending::lost, Ending::failed, Ending::instanceLost}) {
        ConnectionState state = connectedAt(0.0);
        static_cast<void>(state.playerLeaves());
        CHECK((state.sessionEnded(why, true, 1.0) == Step{.action = Action::dropInstance, .notice = Notice::left}));
    }
}

TEST(only_an_open_session_can_be_left) {
    ConnectionState state;
    CHECK(state.playerLeaves() == Step{} && state.state() == State::off);
    static_cast<void>(state.playerAsks());
    CHECK(state.playerLeaves() == Step{} && state.state() == State::creating);
    static_cast<void>(state.searched(SearchResult::absent, 1.0));
    CHECK(state.playerLeaves() == Step{} && state.state() == State::looking);
}

TEST(a_headset_on_another_graphics_card_is_said_once_and_not_asked_for) {
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    static_cast<void>(state.searched(SearchResult::found, 1.0));
    CHECK((state.sessionOpened(SessionResult::otherCard, 1.0) ==
           Step{.action = Action::dropInstance, .notice = Notice::otherCard}));
    CHECK(state.state() == State::waiting);
}

TEST(vr_software_without_headsets_for_games_is_not_asked_again) {
    ConnectionState state;
    static_cast<void>(state.playerAsks());
    CHECK((state.searched(SearchResult::neverHere, 1.0) ==
           Step{.action = Action::dropInstance, .notice = Notice::noHeadset}));
}

TEST(the_messages_name_the_vr_software_and_the_players_key) {
    CHECK(dtvr::xr::knownName("SteamVR/OpenXR") == "SteamVR");
    CHECK(dtvr::xr::knownName("VirtualDesktopXR (Bundled)") == "VirtualDesktopXR");
    CHECK(dtvr::xr::knownName("Oculus") == "Oculus");
    CHECK(dtvr::xr::knownName("") == "OpenXR");
    dtvr::Texts texts;
    texts.read(
        "message_no_headset = No headset with {runtime}, press {key}\nmessage_desktop = On the desktop, {key} for VR\n");
    CHECK(dtvr::xr::connectionWords(texts, Notice::noHeadset, "SteamVR/OpenXR", "Ctrl+F10") ==
          std::string("No headset with SteamVR, press Ctrl+F10"));
    CHECK(dtvr::xr::connectionWords(texts, Notice::left, "", "F10") == std::string("On the desktop, F10 for VR"));
    CHECK(!dtvr::xr::connectionWords(texts, Notice::none, "SteamVR", "F10"));
}
