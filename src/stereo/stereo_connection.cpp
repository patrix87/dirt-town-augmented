// stereo_connection.cpp - the headset coming and going while the game runs, and the key that switches between VR and
// the desktop: what is set up as a headset connects, at the start or later, and what the player is told on the game's
// window when there is none. On the game's render thread.
#include <limits>
#include "mod/log.h"
#include "stereo/stereo_view.h"
#include "xr/connection_words.h"

namespace dtvr::stereo {
namespace {

constexpr double kMsPerSecond = 1000.0;

}  // namespace

// As the game starts, for VR: the first attempt, before the game's textures and machines are made. DLSS's and FSR's
// detail of the textures is set only here, as it goes into the game's samplers as the game makes them.
void StereoView::startConnection() {
    vrAsked_ = true;
    link_.askNow(queue_, nowMs() / kMsPerSecond);
    connectionNotice_ = link_.takeNotice();
    if (headset_.connected()) {
        headsetConnected();
    } else {
        loadedFlat_ = true;
        log::write("flat: the game is played flat, with the mod's choices, until a headset connects");
    }
}

// Once a frame, before anything of it is drawn, while no headset is connected: a frame's first moment is when a session
// can be opened. In a game launched flat one branch until the player first asks for VR, else that and an atomic load.
void StereoView::followConnection() {
    if (!vrAsked_ || headset_.connected()) {
        return;
    }
    if (link_.hasNews()) {
        const double seconds = nowMs() / kMsPerSecond;
        link_.follow(seconds);
        if (headset_.connected()) {
            headsetConnected();
            // In a game launched flat the first time it goes to VR: the game stands still for that moment, with the
            // message that a headset is looked for, and only once there is one.
            loadSmoothing(PlayMode::vr);
            log::write("stereo: a headset connected while the game runs");
            if (std::exchange(loadedFlat_, false)) {
                sayWhatStays();
            }
        }
        if (const std::optional<xr::Notice> notice = link_.takeNotice()) {
            connectionNotice_ = notice;
        }
        measureHeadset();  // sampled while one is connected, else nothing
    }
    // While the game loads, its window stands still or is black: the message waits for the first scene, the main
    // menu's.
    if (connectionNotice_ && sceneRenderer_ != nullptr && !headset_.connected()) {
        tellConnection(*connectionNotice_);
        connectionNotice_.reset();
    }
}

// A session was opened: everything that depends on this headset, or on there being one, as if it had been there from
// the start. The rest follows it each frame by itself: the size of the eyes and their hidden area, the game's clock,
// the Frame Rate Limit, the settings of VR's column and the mirrors' turns once it shows the game.
void StereoView::headsetConnected() {
    // Its room is not the last one's: the view starts from where the head is as it first shows the game.
    origin_.reset();
    menuPlace_.reset();
    wornMs_.reset();
    waitedMs_ = 0.0;
    oneCameraCovers_.reset();
    connectionNotice_.reset();
    message_.hide();  // on the window: that there was none
    if (!std::exchange(interfaceStarted_, true)) {
        interface_.start(device_, sdl_);
    }
    interface_.redFirst(!headset_.takes(DXGI_FORMAT_B8G8R8A8_UNORM));
    playWatch_.headsetConnected(headset_.isSteamVr());
}

// What a headset cannot change any more in a game that loaded without one, launched flat or as there was none, in the
// log for a player's report.
void StereoView::sayWhatStays() const {
    if (settings_.modes[PlayMode::vr].seatTravel != settings_.modes[PlayMode::desktop].seatTravel) {
        log::write("stereo: the driver's seat keeps the travel the game loaded its machines with, which was read "
                   "before this headset: VR's own from the next start of the game with it");
    }
    if (enlarges(settings_.modes[PlayMode::vr].smoothing) && textureBias_.load() == 0.0f) {
        log::write("stereo: the textures are a little softer than with this headset there from the start, as the game "
                   "made its texture samplers without the finer detail for the enlarging");
    }
}

// The player's key: from VR to the desktop, or from the desktop to VR, also to try again without a headset. Nothing
// while an attempt runs or VR is being left: a press is not kept, as the answer may take seconds.
void StereoView::switchVr(double now) {
    if (headset_.connected()) {
        link_.leave(now);
        return;
    }
    if (!link_.ask(queue_, now)) {
        return;
    }
    vrAsked_ = true;
    connectionNotice_.reset();
    if (const std::optional<xr::Notice> notice = link_.takeNotice()) {
        tellConnection(*notice);
    }
}

// Once a frame: a notice at the top of the game's window while VR runs and the headset does not show the game, as it is
// off the head or on standby: the VR software then slows the game down (45 frames a second with SteamVR; product owner,
// 2026-12-27). Not for a moment without a picture, and not over the menu, after which its words may be others. Its
// picture is made once each time; else two comparisons a frame.
void StereoView::followVrNotice(double now) {
    constexpr double kLasting = 2.0;  // seconds
    if (!headset_.connected() || worn() || sceneRenderer_ == nullptr || menu_.isOpen()) {
        unwornSince_.reset();
        if (std::exchange(vrNoticeShown_, false)) {
            vrNotice_.hide();
        }
        return;
    }
    if (!unwornSince_) {
        unwornSince_ = now;
    }
    if (!vrNoticeShown_ && now - *unwornSince_ >= kLasting) {
        vrNoticeShown_ = true;
        const std::string words =
            texts_.of(Text::messageHeadsetOff, {{"key", comboText(settings_.keys.of(KeyAction::switchVr))}});
        vrNotice_.show(words, now, std::numeric_limits<double>::infinity());
        log::info("stereo: the player is told: {}", words);
    }
}

void StereoView::tellConnection(xr::Notice notice) {
    const std::optional<std::string> words =
        xr::connectionWords(texts_, notice, link_.runtimeName(), comboText(settings_.keys.of(KeyAction::switchVr)));
    if (words) {
        // The player asked for the desktop: read at a glance. The others are news.
        message_.show(*words, nowMs() / kMsPerSecond,
                      notice == xr::Notice::left ? ui::KeyMessage::kGlance : ui::KeyMessage::kSentence);
        log::info("stereo: the player is told: {}", *words);
    }
}

}  // namespace dtvr::stereo
