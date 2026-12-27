// connection_state.h - what to do next about the headset: look for it, open its session, wait until the player asks for
// it again. Pure logic, without OpenXR's headers, for the mod (src/xr/headset_link.h) and the tests.
// The rules: creating an OpenXR instance starts the player's VR software, so one is created only when the player asks
// for VR: by starting the game for it, then by a key. While an instance lives, asking it for a headset starts nothing:
// that is done again and again.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace dtvr::xr {

// What came of looking for a headset.
enum class SearchResult : std::uint8_t {
    found,
    absent,        // the VR software runs, and has no headset now
    neverHere,     // this VR software has no headset for games at all
    noRuntime,     // no VR software, or it did not start: there is no instance
    instanceLost,  // the VR software has closed
    failed,        // another error
};

// What came of opening the session with a headset that was found.
enum class SessionResult : std::uint8_t {
    open,
    otherCard,  // the headset is connected to another graphics card than the game's
    instanceLost,
    failed,
};

// Why a session ended.
enum class Ending : std::uint8_t {
    lost,          // the headset dropped out, and may come back
    failed,        // a call failed for another reason
    exiting,       // the player or the VR software asked the game to leave VR
    instanceLost,  // the VR software is closing
};

// What the player is told on the game's window.
enum class Notice : std::uint8_t {
    none,
    searching,  // the player asked: an attempt runs
    noHeadset,  // the VR software has none
    noRuntime,  // no VR software answered
    lost,       // the headset dropped out: VR comes back by itself
    closed,     // the VR software has closed VR
    left,       // the player left VR: the game goes on, on the desktop
    otherCard,  // the headset is on another graphics card
    keepsFailing,
};

class ConnectionState {
  public:
    enum class State : std::uint8_t {
        off,        // the player has not asked for VR: nothing is done
        creating,   // an instance is being created and asked for a headset, once
        looking,    // the instance is asked for a headset every few seconds
        opening,    // a headset was found: its session is to be opened at the start of a frame
        connected,  // the session is open
        leaving,    // the player left VR: until the session has ended
        waiting,    // until the player asks again
    };

    enum class Action : std::uint8_t {
        nothing,
        create,        // drop the instance there is, create one and ask it for a headset
        look,          // ask the instance every few seconds
        openSession,   // on the render thread
        leaveSession,  // ask the VR software to end it
        dropInstance,  // so that the VR software can close, and nothing keeps it open
    };

    struct Step {
        Action action = Action::nothing;
        Notice notice = Notice::none;
        bool operator==(const Step &) const = default;
    };

    State state() const {
        return state_;
    }

    // The player asks for VR, whatever the way. One attempt each time; nothing while one runs, a headset is connected
    // or VR is being left.
    Step playerAsks() {
        if (state_ != State::off && state_ != State::looking && state_ != State::waiting) {
            return {};
        }
        state_ = State::creating;
        failures_.fill(kNever);
        toldLost_ = false;
        return {.action = Action::create, .notice = Notice::searching};
    }

    // The player leaves VR for the desktop. However the session then ends, nothing connects until they ask again.
    Step playerLeaves() {
        if (state_ != State::connected) {
            return {};
        }
        state_ = State::leaving;
        return {.action = Action::leaveSession};
    }

    // now: seconds, for these three.
    Step searched(SearchResult result, double now) {
        const bool asked = state_ == State::creating;  // by the player, and not by the mod's own looking
        if (!asked && state_ != State::looking) {
            return {};
        }
        switch (result) {
            case SearchResult::found:
                state_ = State::opening;
                return {.action = Action::openSession};
            case SearchResult::absent:
                state_ = State::looking;
                return {.action = Action::look, .notice = asked ? Notice::noHeadset : Notice::none};
            case SearchResult::neverHere:
                return waitForPlayer(Notice::noHeadset);
            case SearchResult::noRuntime:
                return waitForPlayer(Notice::noRuntime);
            case SearchResult::instanceLost:
                return waitForPlayer(Notice::closed);
            case SearchResult::failed:
                break;
        }
        return afterFailure(now, asked ? Notice::noHeadset : Notice::none);
    }

    Step sessionOpened(SessionResult result, double now) {
        if (state_ != State::opening) {
            return {};
        }
        switch (result) {
            case SessionResult::open:
                state_ = State::connected;
                return {};
            case SessionResult::otherCard:
                return waitForPlayer(Notice::otherCard);
            case SessionResult::instanceLost:
                return waitForPlayer(Notice::closed);
            case SessionResult::failed:
                break;
        }
        return afterFailure(now, Notice::none);
    }

    // ran: the headset took a frame in this session. One lost before that counts as a failure, or a runtime whose every
    // session is lost at once would be asked for ever.
    Step sessionEnded(Ending why, bool ran, double now) {
        if (state_ == State::leaving) {
            return waitForPlayer(Notice::left);
        }
        if (state_ != State::connected) {
            return {};
        }
        if (ran) {
            toldLost_ = false;
        }
        if (why == Ending::exiting || why == Ending::instanceLost) {
            return waitForPlayer(Notice::closed);
        }
        const Notice notice = std::exchange(toldLost_, true) ? Notice::none : Notice::lost;
        if (why == Ending::lost && ran) {
            state_ = State::looking;
            return {.action = Action::look, .notice = notice};
        }
        return afterFailure(now, notice);
    }

  private:
    static constexpr std::size_t kMostFailures = 3;  // in kWithin seconds: then only when asked
    static constexpr double kWithin = 60.0;
    static constexpr double kNever = -std::numeric_limits<double>::infinity();

    Step waitForPlayer(Notice notice) {
        state_ = State::waiting;
        return {.action = Action::dropInstance, .notice = notice};
    }

    // Looks again, but not for ever: a call that always fails would open and end sessions without an end.
    Step afterFailure(double now, Notice notice) {
        std::ranges::rotate(failures_, failures_.begin() + 1);
        failures_.back() = now;
        if (now - failures_.front() <= kWithin) {
            return waitForPlayer(Notice::keepsFailing);
        }
        state_ = State::looking;
        return {.action = Action::look, .notice = notice};
    }

    State state_ = State::off;
    std::array<double, kMostFailures> failures_{kNever, kNever, kNever};  // when, the oldest first
    bool toldLost_ = false;  // that the headset dropped out, since it last showed the game
};

}  // namespace dtvr::xr
