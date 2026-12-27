// headset_link.cpp - each step of the connection carried out, and said in the log.
#include "xr/headset_link.h"
#include "mod/log.h"

namespace dtvr::xr {

void HeadsetLink::askNow(ID3D12CommandQueue *queue, double now) {
    queue_ = queue;
    static_cast<void>(state_.playerAsks());
    carryOut(state_.searched(finder_.searchNow(), now), now);
}

void HeadsetLink::follow(double now) {
    if (const std::optional<Headset::Ended> ended = headset_.takeEnded()) {
        carryOut(state_.sessionEnded(ended->why, ended->ran, now), now);
    }
    if (const std::optional<SearchResult> result = finder_.takeNews()) {
        carryOut(state_.searched(*result, now), now);
    }
}

bool HeadsetLink::ask(ID3D12CommandQueue *queue, double now) {
    const ConnectionState::Step step = state_.playerAsks();
    if (step.action == ConnectionState::Action::nothing) {
        return false;
    }
    queue_ = queue;
    log::write("headset: the player asks for it");
    carryOut(step, now);
    return true;
}

void HeadsetLink::leave(double now) {
    carryOut(state_.playerLeaves(), now);
}

void HeadsetLink::carryOut(ConnectionState::Step step, double now) {
    using Action = ConnectionState::Action;
    if (step.action == Action::openSession) {
        step = state_.sessionOpened(headset_.open(finder_.take(), queue_.Get()), now);
    }
    if (step.notice != Notice::none) {
        notice_ = step.notice;
    }
    switch (step.action) {
        case Action::nothing:
        case Action::openSession:  // carried out above, and never what follows from itself
            break;
        case Action::leaveSession:
            headset_.leave();
            break;
        case Action::create:
            finder_.create(headset_.takeRuntime());
            break;
        case Action::look:
            log::write("headset: not connected; the game is played flat until the VR software has one");
            finder_.look(headset_.takeRuntime());
            break;
        case Action::dropInstance:
            log::write("headset: not connected; the game is played flat until the player asks for it again");
            finder_.drop(headset_.takeRuntime());
            break;
    }
}

void HeadsetLink::stop() {
    finder_.stop();
    headset_.stop();
}

}  // namespace dtvr::xr
