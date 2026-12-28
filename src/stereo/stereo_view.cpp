// stereo_view.cpp - one frame in the headset: where the eyes are, the game's renderer once for each, and both pictures
// and the interface to the headset once the game has sent its commands to the graphics card.
#include "stereo/stereo_view.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include "mod/game_clock.h"
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "mod/monitor_rate.h"
#include "mod/record_hooks.h"
#include "common/aim_ray.h"
#include "common/direction_words.h"
#include "common/graphics_loss.h"
#include "common/walk_way.h"
#include "gamedata/aim_hook.h"
#include "gamedata/aim_spot_hook.h"
#include "gamedata/change_view_hook.h"
#include "gamedata/look_behind_hook.h"
#include "gamedata/mirror_draw_hook.h"
#include "gamedata/mirror_hook.h"
#include "gamedata/reader_hook.h"
#include "gamedata/shadow_hook.h"
#include "gamedata/sound_hook.h"
#include "gamedata/step_hook.h"
#include "gamedata/chain_entry.h"
#include "gamedata/walk_hook.h"
#include "mod/mod_texts.h"
#include "mod/module_paths.h"
#include "stereo/eye_textures.h"
#include "stereo/image_redirect.h"
#include "stereo/mirror_crop.h"
#include "stereo/outline_tags.h"
#include "stereo/render_hook.h"
#include "ui/message_image.h"
#include "ui/panel_layout.h"

namespace dtvr::stereo {
namespace {

Uint64 area(const SDL_GPUTextureCreateInfo &info) {
    return static_cast<Uint64>(info.width) * info.height;
}

// What is nearer than this in a frame whose view is fixed to a cab's seat moves with the seat: the cab's inside. A
// guess, to be set by a test in the headset: levers, the dashboard and the window frames are within it, the ground
// beside a small machine and a long bonnet may be on the wrong side of it.
constexpr double kCabReachM = 2.5;

// The dirt bike's name in the game, which its eye offset is kept under.
constexpr std::string_view kDirtBike = "dirtbike";

}  // namespace

bool StereoView::start(SDL_GPUDevice *device, ID3D12CommandQueue *queue, const SdlTable &sdl, const Settings &settings,
                       bool flat) {
    started_ = settings;
    wanted_ = settings;
    settings_ = settings;
    noteForLoss();
    mirrorTurns_.percent = mode().mirrorView;
    sharedKeys_ = settings.keys;
    device_ = device;
    queue_ = queue;
    sdl_ = sdl;
    playerMachine_.find();
    playScreen_.find();
    findDrawList();
    figures_.noteSearches(settings_.debug);
    controllers_.start(sdl_, settings_.keys);
    walkView_.lookUpAndDown(settings_.lookUpOnFoot);
    if (settings_.debug) {
        startFrameTable();
        stepsTimed_ = gamedata::timeSteps();  // the log says how it went
    }
    if (flat) {
        log::write("flat: the launcher asked to play flat; the headset is not started");
    }
    startFollowing();
    headset_.useOwnQueue(settings_.ownHeadsetQueue);
    hiddenArea_.start(device, sdl);  // its shaders only when a headset first tells its hidden area
    if (!flat) {
        startConnection();
    } else {
        loadedFlat_ = true;
        log::write("flat: the game is played flat, with the mod's choices");
    }
    measureHeadset();
    setMeasuring(settings_.debug);     // the graphics card's times on the desktop too
    smoothing_.start(device, sdl);     // its textures only when it first smooths: the player can switch it on in play
    replay_.start(device, sdl);        // its twins only as One Run first draws
    mirrorKeeper_.start(device, sdl);  // its copies only with two mirrors in sight
    shadows_.start(device, sdl);       // its copy only with Sharper Shadows
    streamer_.images.start(device, sdl);  // nor any of these three before the Streamer View does
    streamer_.edges.start(device, sdl, "the Streamer View's");
    streamer_.overFrames.start(device, sdl, queue, SmoothedPictures::streamer);
    frameSmoothing_.start(device, sdl, queue);
    // The mode played first: VR, which the headset shows the game in, or the desktop when launched flat.
    loadSmoothing(flat ? PlayMode::desktop : PlayMode::vr);
    if (headset_.connected()) {
        prepareEnlarging();
    }
    message_.start(device, sdl);
    vrNotice_.start(device, sdl);
    windowMessage_.start(device, sdl);
    menu_.start(device, sdl);         // nothing is made until it first opens
    performance_.start(device, sdl);  // nor until it is first shown
    gamedata::blockChainEntry(mode().blockChainEntry);
    hookOnFoot();
    gamedata::hookChangeView();
    gamedata::hookLookBehind();
    static_cast<void>(gamedata::hookShadows());  // the log says how it went
    gamedata::soundFollowsHead(settings_.soundFollowsHead);
    if (settings_.improvedMirrors) {
        static_cast<void>(gamedata::hookMirrors());
        static_cast<void>(gamedata::hookMirrorDraws());
    }
    log::info("stereo: the cab camera: {} in VR, {} on the desktop",
              settings_.modes[PlayMode::vr].seatCamera ? "the mod's, fixed above the seat" : "the game's own",
              settings_.modes[PlayMode::desktop].seatCamera ? "the mod's, fixed above the seat" : "the game's own");
    texts_ = modTexts(modFolder() / kLanguageFolder, settings_.language);
    if (settings_.performanceView) {
        showPerformance(true);
    }
    return true;
}

// NVIDIA's NGX takes two to three seconds to start, AMD's FSR loads 58 MB: when either is the player's choice for a
// mode, while the game loads or as a headset connects, before it shows the game. Else as the key for the smoothing, the
// menu or the other mode first gets to it, and never without it. Loaded already: nothing.
void StereoView::loadSmoothing(PlayMode mode) {
    const Smoothing chosen = settings_.modes[mode].smoothing;
    if (chosen == Smoothing::dlaa || isDlss(chosen) || isFsr(chosen)) {
        frameSmoothing_.works(frameModeOf(chosen).resolver);
    }
}

// Once, at start, when DLSS is the player's choice: the size the game will draw each eye at, and with it how much
// finer the game's textures are to be read, which its samplers are given as the game makes them
// (src/mod/sdl_hooks.cpp). So DLSS is only a choice the game starts with.
void StereoView::prepareEnlarging() {
    const Smoothing chosen = settings_.modes[PlayMode::vr].smoothing;  // the headset's: the desktop's never set it
    if (!enlarges(chosen)) {
        return;
    }
    const PictureSize shown = shownSize();
    const bool runs = frameSmoothing_.works(frameModeOf(chosen).resolver);
    const PictureSize drawn = runs ? frameSmoothing_.drawnSize(frameModeOf(chosen), shown) : shown;
    if (!runs || drawn == shown) {
        log::write("stereo: the enlarging cannot run here, as the lines above say: the eyes are shown as the game "
                   "draws them");
        return;
    }
    // NVIDIA's guide's bias, for AMD's FSR too: AMD's is a level finer still, which only sharpens textures more.
    textureBias_ = stereo::textureBias(drawn, shown);
    log::info("stereo: the game started with {} ({}): its texture samplers will read {:.2f} mip levels finer, for the "
              "detail of the picture it makes, and the key for the smoothing gets to it in its turn",
              isFsr(chosen) ? "AMD FSR" : "DLSS", settings_text::smoothingText(chosen), -textureBias_.load());
}

// What smooths over frames for a choice of smoothing: the mod's own pass, or DLSS in NVIDIA's mode.
FrameMode StereoView::frameModeOf(Smoothing smoothing) {
    switch (smoothing) {
        case Smoothing::taa:
            return {.resolver = Resolver::taa};
        case Smoothing::dlssQuality:
            return {.resolver = Resolver::dlss, .upscale = UpscaleMode::quality};
        case Smoothing::dlssBalanced:
            return {.resolver = Resolver::dlss, .upscale = UpscaleMode::balanced};
        case Smoothing::dlssPerformance:
            return {.resolver = Resolver::dlss, .upscale = UpscaleMode::performance};
        case Smoothing::dlssUltra:
            return {.resolver = Resolver::dlss, .upscale = UpscaleMode::ultra};
        case Smoothing::fsrNative:
            return {.resolver = Resolver::fsr, .upscale = UpscaleMode::native};
        case Smoothing::fsrQuality:
            return {.resolver = Resolver::fsr, .upscale = UpscaleMode::quality};
        case Smoothing::fsrBalanced:
            return {.resolver = Resolver::fsr, .upscale = UpscaleMode::balanced};
        case Smoothing::fsrPerformance:
            return {.resolver = Resolver::fsr, .upscale = UpscaleMode::performance};
        default:
            return {.resolver = Resolver::dlss, .upscale = UpscaleMode::native};
    }
}

// The size of each eye's picture as the headset is shown it: the headset's, times the player's resolution setting.
PictureSize StereoView::shownSize() const {
    const xr::ImageSize eye = headset_.eyeSize();
    return {.width = sideAt(settings_.resolution, eye.width), .height = sideAt(settings_.resolution, eye.height)};
}

void StereoView::stop() {
    game_clock::report();
    playWatch_.stop();
    if (performance_.shown()) {
        showPerformance(false);  // what it saw, in the log
    }
    performance_.stop();
    menu_.stop();
    controllers_.stop();
    message_.stop();
    vrNotice_.stop();
    windowMessage_.stop();
    smoothedImages_ = {};
    smoothedWindow_ = nullptr;
    otherWindow_ = nullptr;
    smoothing_.stop();
    frameSmoothing_.stop();
    hiddenArea_.stop();
    link_.stop();       // with the thread that looks for a headset, and its session
    interface_.stop();  // nothing without a headset
    releaseEyeTextures();
    releaseStreamer();
    streamer_.edges.stop();
    streamer_.overFrames.stop();
    replay_.stop();
    mirrorKeeper_.stop();
    shadows_.stop();
    if (frameTable_.is_open()) {
        frameTable_ << times_.takeRows();  // the frames since the last timing line
        frameTable_.close();
    }
}

void StereoView::windowRequested(SDL_GPUCommandBuffer *commands) {
    if (void *renderer = finder_.frameEnded(); renderer != nullptr) {
        hookRenderer(renderer, *this);
    }
    if (void *resize = resizeFinder_.frameEnded(); resize != nullptr) {
        hookResize(resize);
    }
    if (windowCommands_ != nullptr) {
        endFrame();  // the last one never reached the graphics card
    }
    if (largestRenderer_ != nullptr) {
        sceneRenderer_ = largestRenderer_;
        sceneImage_ = largestImage_;
        largestRenderer_ = nullptr;
        largestImage_ = {};
    }
    interface_.beginFrame(beginFrame() != nullptr);
    windowCommands_ = commands;
}

// The game may ask for its window image before or after it draws the scene: whichever comes first begins the frame.
const xr::EyeViews *StereoView::beginFrame() {
    if (!asked_) {
        followConnection();
        asked_ = true;  // once, also when the headset wants no picture: it makes the game wait each time
        waitedAhead_ = headset_.waitedAhead();  // at the last frame's end, with the game's clock
        const double before = waitBegins();
        views_ = headset_.beginFrame();
        waitEnded(FrameTimes::Part::headset, before);
        if (!waitedAhead_) {
            startClockFrame();
        }
        if (views_ != nullptr) {
            wornMs_ = nowMs();
        } else {
            headset_.flatFrameBegins();  // while measuring, the graphics card's times of a flat frame
        }
        notePlayMode();
        handleKeys(views_);
    }
    return views_;
}

// Once a frame, as it begins: VR while the headset shows the game, else the desktop, for the whole frame. The values
// the player keeps for each mode (src/common/settings.h, ModeSettings, and the mirrors' turns) are the new mode's from
// this frame on: the headset taken off is the desktop at once. Between frames, so nothing drawn mixes the two. One
// reading of the clock; on a change, a division for the mirrors' width, and the log says it. A smoothing over frames
// that the mode has and the other had not is made as it is first used, as by its key: a moment's wait, once.
void StereoView::notePlayMode() {
    const PlayMode now = worn() ? PlayMode::vr : PlayMode::desktop;
    if (now == std::exchange(playMode_, now)) {
        return;
    }
    gamedata::blockChainEntry(mode().blockChainEntry);
    if (now == PlayMode::desktop) {
        playWatch_.save();  // the headset was taken off: a moment that no frame in it is late for
    }
    mirrorTurns_.percent = mode().mirrorView;
    mirrorKeeper_.forget();
    log::info("stereo: played {} now, with that mode's settings (smoothing {}) and its mirrors' turns",
              playModeWords(now), settings_text::smoothingText(mode().smoothing));
    noteForLoss();
}

// How the game is played now, for the log should the graphics card be lost: as the mode or a setting changes, never in
// every frame, as it writes the settings out (some tens of microseconds).
void StereoView::noteForLoss() {
    std::string how(playModeWords(playMode_));
    if (playMode_ == PlayMode::vr) {
        const PictureSize eye = shownSize();
        how += std::format(", each eye {} x {} pixels", eye.width, eye.height);
    }
    graphicsLoss_.playedWith(how + ", with " + graphicsSettingsText(settings_, playMode_));
}

// Once a frame, right after the wait for the headset: with the Steady Game Clock setting, while the headset runs, the
// game's clock moves on by the step of the display times (src/mod/game_clock.h); else one branch.
void StereoView::startClockFrame() {
    game_clock::frameStarts(headset_.connected() && settings_.steadyClock, headset_.shownAt());
}

// The view starts anew from where the player's head is and looks: ahead and level in a cab and on a bike, level on
// foot, where ahead is the game's camera's. The camera offset stays. views: this frame's, before the eyes are placed by
// them; nullptr flat, where there is no head. A few sums, once.
void StereoView::recenter(const xr::EyeViews *views) {
    if (views != nullptr) {
        origin_ = originAt(views->at(0), views->at(1));
    }
    look_.center();
    walkView_.level();
}

// Where the player is, for boarding_: the number of the vehicle they are in or on, or on foot. Nothing in the menus,
// and while the game's memory does not say one thing: while the player rides, their name can be the walker's.
std::optional<std::int32_t> StereoView::playerPlace() const {
    if (isRiding()) {
        return gameView_ ? std::optional(gameView_->machine) : std::nullopt;
    }
    if (seated_) {
        return playerMachine_.index();
    }
    const bool walks = onFoot_ && (!gameView_ || gameView_->followed == gamedata::Followed::walker);
    return walks ? std::optional(Boarding::kOnFoot) : std::nullopt;
}

// Whether the view is where it stays, now that the player is where they are: with first person at the figure's eyes,
// and in a cab at the seat, or the game's own camera there when that is chosen. atEyes: at the walker's or the rider's
// in this frame.
bool StereoView::viewArrived(bool inMachine, bool atEyes) const {
    if (inMachine) {
        return viewIsFixed_ || !mode().seatCamera;
    }
    const bool hasEyes = !seated_ || hasCab_ || isRiding();  // else no view from them is known, and it stays behind
    return atEyes || !mode().firstPerson || !hasEyes;
}

// Each frame of the scene, before its view is made: the recentering by itself as the player gets into or out of a
// vehicle (product owner, 2026-12-28). In the headset only in a frame that has its views. A few comparisons.
void StereoView::recenterOnBoarding(const void *world, bool arrived, double now) {
    const bool ready = views_ != nullptr || !worn();
    if (!boarding_.update({.site = world, .place = playerPlace(), .arrived = arrived, .ready = ready, .now = now})) {
        return;
    }
    recenter(views_);
    log::write(onFoot_ && !isRiding() ? "stereo: recentered, as the player got out of a vehicle"
                                      : "stereo: recentered, as the player got into a vehicle");
}

// Each frame of the scene, before its view is made: a tap of the game's Look behind, with which the game has just put
// its camera ahead, recenters the mod's view too, everywhere the game does it. In the same frame, and with nothing that
// trails the game's camera: the player sees one cut. In the headset only in a frame that has its views, which it waits
// for. On the desktop without a message: it is the game's own control. One flag read.
void StereoView::recenterWithGame(double now) {
    if ((views_ == nullptr && worn()) || !gamedata::takeLookBehindTap()) {
        return;
    }
    recenter(views_);
    softCab_.reset();
    chase_.reset();
    footLook_.pause();  // the game's jump is no turn of the mouse's
    if (views_ != nullptr) {
        message_.show(texts_.of(Text::messageRecentered), now);
    }
    log::write("stereo: recentered, as the game centred its view");
}

// Each frame: the game's own control to change the view switches first person of the mode played, on foot and on a
// bike, where the game has one view. In a machine with a cab the game changes its view itself, and there, in the mod's
// menu and where the player's place is not known the press is used up: it does nothing later. One flag read.
void StereoView::followChangeView(double now) {
    const bool pressed = gamedata::takeChangeView();
    const bool oneView = onFoot_ || (seated_ && !hasCab_) || isRiding();
    if (!pressed || !oneView || menu_.isOpen()) {
        return;
    }
    bool &firstPerson = mode().firstPerson;
    firstPerson = !firstPerson;
    wanted_.modes[playMode_].firstPerson = firstPerson;
    askAgainAt_ = now;  // the walker is looked for at once, not a moment after a search that did not find it
    log::write(firstPerson ? "stereo: first person on foot" : "stereo: third person on foot");
    message_.show(texts_.of(firstPerson ? Text::messageFirstPersonOn : Text::messageFirstPersonOff), now);
    save();
}

// Each frame, with the headset's views or flat (views: nullptr), where there is no head to recenter: the key then
// only brings the view back ahead.
void StereoView::handleKeys(const xr::EyeViews *views) {
    held_ = actionsDown(settings_.keys, {.keys = sdl_.SDL_GetKeyboardState(nullptr),
                                         .buttons = controllers_.read(menu_.joystickUse())});
    const double now = static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND;
    handleMenu(views, now);
    gamedata::lookBehindPlayed(playMode_ == PlayMode::vr, menu_.isOpen());
    followVrNotice(now);
    if (performanceKey_.pressed(held_.has(KeyAction::performance))) {
        nextPerformance();
    }
    if (performance_.shown()) {
        performance_.frame(performanceStats_, worn(), nowMs());
    }
    const bool recenterPressed = recenterKey_.pressed(held_.has(KeyAction::recenter));
    if (recenterPressed || (views != nullptr && !origin_)) {
        if (origin_ || views == nullptr) {  // not the first frame's, which the player did not ask for
            message_.show(texts_.of(Text::messageRecentered), now);
        }
        recenter(views);
        log::write("stereo: recentered");
    }
    if (switchVrKey_.pressed(held_.has(KeyAction::switchVr))) {
        switchVr(now);
    }
    // These switch the setting of the mode played now.
    followChangeView(now);
    if (smoothingKey_.pressed(held_.has(KeyAction::smoothing))) {
        switchSmoothing(now);
    }
    if (horizonKey_.pressed(held_.has(KeyAction::horizon))) {
        mode().levelHorizon = !mode().levelHorizon;
        wanted_.modes[playMode_].levelHorizon = mode().levelHorizon;
        log::write(mode().levelHorizon ? "stereo: level horizon" : "stereo: the view leans with the cab");
        message_.show(texts_.of(mode().levelHorizon ? Text::messageHorizonOn : Text::messageHorizonOff), now);
        save();
    }
}

namespace {

// The launcher's name of a DLSS or FSR choice, for the message in the headset.
Text vendorName(Smoothing smoothing) {
    switch (smoothing) {
        case Smoothing::dlssUltra:
            return Text::smoothDlssUltra;
        case Smoothing::dlssBalanced:
            return Text::smoothDlssBalanced;
        case Smoothing::dlssPerformance:
            return Text::smoothDlssPerformance;
        case Smoothing::fsrNative:
            return Text::smoothFsrNative;
        case Smoothing::fsrQuality:
            return Text::smoothFsrQuality;
        case Smoothing::fsrBalanced:
            return Text::smoothFsrBalanced;
        case Smoothing::fsrPerformance:
            return Text::smoothFsrPerformance;
        default:
            return Text::smoothDlssQuality;
    }
}

// What smooths a choice over frames; nothing for off and SMAA.
std::optional<Resolver> resolverOf(Smoothing smoothing) {
    if (smoothing == Smoothing::taa) {
        return Resolver::taa;
    }
    if (smoothing == Smoothing::dlaa || isDlss(smoothing)) {
        return Resolver::dlss;
    }
    return isFsr(smoothing) ? std::optional(Resolver::fsr) : std::nullopt;
}

}  // namespace

// The key for the smoothing: the next choice in the round (src/common/settings.h) that runs here: off, SMAA, the
// mod's TAA, DLAA and every DLSS where an NVIDIA RTX card has it, every AMD FSR, and back to off. Each way of smoothing
// is made, or found not to run, when the key first gets to it: a moment's wait, once.
void StereoView::switchSmoothing(double now) {
    const SmoothingWorks every{.taa = true, .dlss = true, .fsr = true};
    Smoothing next = mode().smoothing;
    for (std::size_t tried = 0; tried < kSmoothingRound.size(); tried++) {
        next = nextSmoothing(next, every);
        if (chooseSmoothing(next, now, true)) {
            break;
        }
    }
    noteForLoss();
    save();
}

// The smoothing of the mode played from the next frame on, by the key or the in-game menu: whether it runs here. Its
// way of smoothing is made, or found not to run, the first time it is chosen. When the game did not start with a choice
// that enlarges, the game's textures are a little softer with one, as its samplers were made without the finer detail:
// the game then draws at another size from the next frame on, as when the headset is put on. told: the key's message
// shows it.
bool StereoView::chooseSmoothing(Smoothing choice, double now, bool told) {
    if (const std::optional<Resolver> needs = resolverOf(choice); needs && !frameSmoothing_.works(*needs)) {
        return false;
    }
    mode().smoothing = choice;
    wanted_.modes[playMode_].smoothing = choice;
    const auto show = [&](const std::string &text) {
        if (told) {
            message_.show(text, now);
        }
    };
    if (choice == Smoothing::taa) {
        log::write("stereo: edges smoothed over frames (TAA)");
        show(texts_.of(Text::messageSmoothingTaa));
    } else if (isDlss(choice) || isFsr(choice)) {
        log::info("stereo: edges smoothed over frames ({}){}", settings_text::smoothingText(choice),
                  enlarges(choice) && textureBias_.load() == 0.0f
                      ? "; the textures a little softer, as the game did not start with a choice that enlarges"
                      : "");
        show(texts_.of(Text::messageSmoothingDlss, {{"mode", texts_.of(vendorName(choice))}}));
    } else if (choice == Smoothing::off) {
        log::write("stereo: edges not smoothed by the mod");
        show(texts_.of(Text::messageSmoothingOff));
    } else {
        const bool smaa = choice == Smoothing::smaa;
        log::write(smaa ? "stereo: edges smoothed (SMAA)" : "stereo: edges smoothed over frames (DLAA)");
        show(texts_.of(smaa ? Text::messageSmoothingSmaa : Text::messageSmoothingDlaa));
    }
    return true;
}

// The in-game menu's settings, between frames: the running ones are the wanted ones but what a running game cannot
// take (src/common/live_settings.h). The places of the eyes and the mirrors stay the view's own, which its keys move in
// play. A smoothing of the mode played that does not run here stays the one before; the other mode's is tried when
// that mode is played. Copies the settings: only when the player changes one, not in every frame.
void StereoView::applySettings(const Settings &wanted) {
    const Smoothing smoothing = wanted.modes[playMode_].smoothing;
    wanted_ = wanted;
    wanted_.eyes = settings_.eyes;
    wanted_.mirrors = settings_.mirrors;
    wanted_.modes[playMode_].smoothing = mode().smoothing;
    settings_ = runningSettings(started_, wanted_);
    gamedata::blockChainEntry(mode().blockChainEntry);
    // The Mirror Field of View of the moment: the mirrors' next pictures are drawn with it.
    mirrorTurns_.percent = mode().mirrorView;
    mirrorKeeper_.forget();
    if (smoothing != mode().smoothing) {
        chooseSmoothing(smoothing, static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND, false);
    }
    if (settings_.performanceView != performance_.shown()) {
        showPerformance(settings_.performanceView);
    }
    gamedata::soundFollowsHead(settings_.soundFollowsHead);
    controllers_.setKeys(settings_.keys);
    {
        const std::scoped_lock lock(keysLock_);
        sharedKeys_ = settings_.keys;
    }
    noteForLoss();
}

// The game's aim and walk on foot are hooked as the game starts: in first person on foot they follow the head, always
// (product owner, 2026-12-23), and pass through elsewhere (aimTools, steerWalk). Each search of the game's code a few
// milliseconds, once.
void StereoView::hookOnFoot() {
    aims_ = gamedata::hookAim();
    spots_ = aims_ && gamedata::hookAimSpot();
    walks_ = gamedata::hookWalk();
}

// The menu's key opens and closes the mod's settings menu, but while the player chooses a key in it. While it is open
// the mod's other actions wait, and its frame is made here, between the game's frames: what the player changed applies
// at once, and goes to the file when it closes.
void StereoView::handleMenu(const xr::EyeViews *views, double now) {
    if (menuKey_.pressed(held_.has(KeyAction::menu)) && !menu_.choosing()) {
        if (menu_.isOpen()) {
            closeMenu();
        } else {
            openMenu(views);
        }
    }
    if (!menu_.isOpen()) {
        return;
    }
    held_ = {};
    // In the headset it hangs where the player looked as it first showed there: also when it opened on the desktop and
    // the headset was put on.
    if (views != nullptr && !menuPlace_) {
        menuPlace_ = originAt(views->at(0), views->at(1));
    }
    menu_.showPlace(currentPlace());
    menu_.showJoysticks(controllers_.joystickNames());
    showAdvice(now);
    const menu::Menu::Frame frame = menu_.frame(now, worn(), controllers_.forMenu());
    resetPlace(menu_.takeResets());
    if (frame.changed) {
        const Smoothing chosen = menu_.settings().modes[playMode_].smoothing;
        applySettings(menu_.settings());
        if (mode().smoothing != chosen) {
            menu_.cannotRun(chosen);
        }
        menu_.show(wanted_);
        adviceAt_ = 0.0;  // the advice for what the player has now, in the next frame
        menuChanged_ = true;
    }
    if (frame.closing) {
        closeMenu();
    }
}

void StereoView::openMenu(const xr::EyeViews *views) {
    menuChanged_ = false;
    menuPlace_ = views != nullptr ? std::optional(originAt(views->at(0), views->at(1))) : std::nullopt;
    menu_.open(wanted_, started_, texts_);
    adviceAt_ = 0.0;
}

// While the menu is open, once a second: the recommendations as the session stands.
void StereoView::showAdvice(double now) {
    constexpr double kEverySeconds = 1.0;
    if (adviceAt_ != 0.0 && now - adviceAt_ < kEverySeconds) {
        return;
    }
    adviceAt_ = now;
    const UpscalerSupport support = menu_.upscalers();
    menu_.showAdvice(playWatch_.advice({.setup = setupOf(wanted_, playWatch_.steamVrScale()),
                                        .headsetHz = 0,
                                        .dlss = rtxCard_ && !support.dlss,
                                        .fsr = !support.fsr}));
}

void StereoView::closeMenu() {
    menuPlace_.reset();
    menu_.close();
    if (std::exchange(menuChanged_, false)) {
        save();
    }
}

// The settings the player wants into the file, with the places of the eyes and the mirrors the keys moved in play.
void StereoView::save() {
    wanted_.eyes = settings_.eyes;
    wanted_.mirrors = settings_.mirrors;
    const std::filesystem::path file = modFolder() / kSettingsFile;
    std::error_code missing;
    if (std::filesystem::exists(file, missing)) {
        wanted_ = settingsToSave(wanted_, loadSettings(file));  // the launcher's own options as it left them
    }
    if (!saveSettings(file, wanted_)) {
        log::write("stereo: the settings could not be saved");
    }
}

// The player's own place for the view in this cab or on foot, kept for the next time.
void StereoView::moveEyes(double now) {
    // Seated by the game's memory, the offset is there from the first frame at the seat.
    const bool inCab = seated_ || seatView_.eyes().has_value();
    if (!walkView_.walker() && !inCab) {
        return;
    }
    const std::string_view key = placeKey();
    Vector3 offset = settings_.eyes[playMode_].at(key);
    // Moved only where the player sees from the eyes: behind a machine the keys would move a view not shown.
    const bool fromEyes = walkView_.walker().has_value() || viewIsFixed_;
    const EyeMover::Change change = fromEyes ? eyeMover_.move(offset, held_, now) : EyeMover::Change::none;
    if (change != EyeMover::Change::none) {
        settings_.eyes[playMode_].set(key, offset);
    }
    if (change == EyeMover::Change::reset) {
        message_.show(texts_.of(Text::messageOffsetReset), now);
    }
    if (change == EyeMover::Change::done || change == EyeMover::Change::reset) {
        log::info("stereo: the view is moved {:.2f} m to the right, {:.2f} up and {:.2f} ahead", offset.x, offset.y,
                  -offset.z);
        save();
    }
    if (walkView_.walker()) {
        walkView_.setOffset(offset);
    } else {
        seatView_.setOffset(offset);
    }
}

// Flat, launched so or with the headset off, a key's message goes over all the game drew into its window, its interface
// too, as the commands that draw it are submitted: nothing when no message shows, one small pass for two seconds when
// one does. The menu, while open, and the performance view, while shown, go over it the same way flat; in the headset
// each into its own picture for its panel, and the same picture onto the monitor too, for whoever watches or lifts the
// headset (product owner, 2026-12-23): one more small pass each while it shows, none else.
void StereoView::submitting(SDL_GPUCommandBuffer *commands) {
    if (commands != nullptr && commands == windowCommands_) {
        drawOnWindow(commands);
    }
    headset_.workStarts();
    // Sent before the frame's drawing, as the loose dirt's work is with the world's step: the graphics card may then
    // wait for the drawing, which is no work of the frame's.
    const bool drawing = commands == sceneCommands_ || commands == windowCommands_;
    if (headset_.marks().isOpen() && !drawing && !sceneSubmitted_ && !windowSubmitted_) {
        headset_.marks().workEnds(commandList(commands, device_));
    }
    submitAt_ = measuring_ ? std::optional(nowMs()) : std::nullopt;
}

void StereoView::drawOnWindow(SDL_GPUCommandBuffer *commands) {
    if (std::exchange(blackWindow_, false)) {
        blackenWindow(commands);  // Spectator View Off: first, so that the menu is over it
    }
    if (worn()) {
        if (menu_.isOpen()) {
            menu_.drawPicture(commands);   // in the headset: for its panel, before the frame goes to it
            menu_.drawOnWindow(commands);  // and on the monitor, over the spectator view
        }
        if (performance_.shown()) {
            performance_.drawPicture(commands);
            performance_.drawOnWindow(commands);
        }
        return;
    }
    menu_.drawOnWindow(commands);  // first, so that a key's message is over it
    if (performance_.shown()) {
        performance_.drawOnWindow(commands);
    }
    if (windowMessage_.drawsWindow(commands)) {
        drawMessages(commands);
    }
}

// A key's message, and the notice that VR runs with the headset off, under the performance view while that shows.
void StereoView::drawMessages(SDL_GPUCommandBuffer *commands) {
    constexpr double kAspect = static_cast<double>(ui::kMessageWidth) / ui::kMessageHeight;
    const double now = static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND;
    const double width = windowMessage_.width();
    const double height = windowMessage_.height();
    double below = 0.0;
    if (performance_.shown()) {
        const ui::WindowRect view =
            ui::windowPerformancePlace(width, height, menu::kPerformanceAspect, performance_.growth());
        below = view.y + view.height;
    }
    const std::array<ui::WindowMessage::Shown, 2> messages{
        {{.picture = message_.picture(now), .place = ui::windowMessagePlace(width, height, kAspect)},
         {.picture = vrNotice_.picture(now), .place = ui::windowNoticePlace(width, height, kAspect, below)}}};
    windowMessage_.draw(commands, messages);
}

void StereoView::submitted(SDL_GPUCommandBuffer *commands) {
    if (const std::optional<double> began = std::exchange(submitAt_, std::nullopt)) {
        scan_.submitMs += nowMs() - *began;
    }
    windowSubmitted_ = windowSubmitted_ || (commands != nullptr && commands == windowCommands_);
    sceneSubmitted_ = sceneSubmitted_ || (commands != nullptr && commands == sceneCommands_);
    if (windowSubmitted_ && (sceneCommands_ == nullptr || sceneSubmitted_)) {
        endFrame();
    }
}

void StereoView::endFrame() {
    const gamedata::StepPause notTheGames;  // the debug setting's times of the game's own step, which calls this
    // Each in its own place, as the headset keeps one picture for each: the interface, the cursor, the mod's menu, the
    // performance view, a message, each in front of the ones before. The view with its legend has a place of its own,
    // as a place's images are made for one size, and while a frame may still use them they are not made anew. While the
    // menu is open the game's cursor is not shown: the menu has the mouse, and draws its own pointer.
    constexpr std::size_t kMenuPanel = ui::InterfaceMirror::kPanels;
    std::array<xr::PanelImage, xr::Headset::kMostPanels> panels{};
    const auto interfacePanels = origin_ ? interface_.panels(*origin_) : std::span<const xr::PanelImage>();
    std::ranges::copy(interfacePanels, panels.begin());
    if (const SDL_GPUTexture *const menu = menu_.picture(); menu != nullptr && menuPlace_) {
        panels.at(kMenuPanel - 1) = {};
        panels.at(kMenuPanel) = {.image = textureResource(menu),
                                 .panel = ui::menuPanel(*menuPlace_, menu::Menu::kAspect),
                                 .unchanged = menu_.unchanged(),
                                 .onHead = false};
    }
    if (const SDL_GPUTexture *const view = performance_.picture(); view != nullptr) {
        const std::size_t place = kMenuPanel + (performance_.showsLegend() ? 2 : 1);
        panels.at(place) = {.image = textureResource(view),
                            .panel = ui::performancePanel(menu::kPerformanceAspect, performance_.growth()),
                            .unchanged = false,
                            .onHead = true};
    }
    panels.at(kMenuPanel + 3) = message_.panel(static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    if (sceneSubmitted_ && flatFrame_) {
        smoothFlat();
        headset_.endFrame(nullptr, panels);
    } else if (sceneSubmitted_) {
        const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
        const auto image = [&](std::size_t eye) {
            if (smoothedImages_.at(eye)) {
                return smoothedImages_.at(eye).Get();
            }
            return eye == last && lastEyeImage_ ? lastEyeImage_.Get() : textureResource(eyeTextures_.at(eye));
        };
        xr::EyeImages images{image(0), image(1)};
        // With TAA, DLAA or DLSS, both eyes are smoothed now that the game's commands are on their way, and with DLSS
        // enlarged: when that fails, they are shown as they were drawn.
        const double before = timingNow();
        if (xr::EyeImages smoothed{}; shift_ && frameSmoothing_.smooth(images, smoothed, headset_.marks())) {
            images = smoothed;
        }
        mixStreamer();
        timed(FrameTimes::Part::smoothing, before);
        headset_.endFrame(&images, panels);
        lastEyeImage_.Reset();  // the headset's copy holds it now, as long as the graphics card needs it
    } else {
        headset_.endFrame(nullptr, panels);
    }
    smoothedImages_ = {};  // the headset's copy holds them now
    streamer_.toMix.Reset();
    smoothedWindow_ = nullptr;
    otherWindow_ = nullptr;
    shift_.reset();
    flatFrame_ = false;
    countTime();
    asked_ = false;
    views_ = nullptr;
    windowCommands_ = nullptr;
    sceneCommands_ = nullptr;
    windowSubmitted_ = false;
    sceneSubmitted_ = false;
    windowImage_ = nullptr;
    blackWindow_ = false;
    limitFrameRate();
    waitAtEnd();
}

// While the headset does not pace the game (launched flat, or the headset off), the Frame Rate Limit: the wait for
// this frame's deadline (src/mod/frame_limiter.h), here, after the frame went to the window and before the game reads
// its input and its clock for the next one, so that what the next frame shows is as fresh as can be. Before the wait
// for the headset at the frame's end, which with the headset off only begins the next frame. Its time is the next
// frame's, as this one's times are counted. No limit: one branch.
void StereoView::limitFrameRate() {
    const double before = waitBegins();
    limiter_.frameEnds(frameRateLimit());
    waitEnded(FrameTimes::Part::limit, before);
}

// The Frame Rate Limit now, frames a second: the player's, or the rate of the window's monitor, while the headset does
// not pace the game; else 0, none. A few comparisons and one atomic load.
int StereoView::frameRateLimit() const {
    const int limit = mostFrames(settings_.frameRateLimit, monitor_rate::hz());
    return limit > 0 && !worn() ? limit : 0;
}

// With the Wait for the Headset at Frame End setting, in the headset: the wait for its next frame now, right after
// this one was handed to it, and the game's clock moved on from there; the next frame's beginning then only locates the
// eyes. Its time is the next frame's, as this one's times are counted. The log says when it starts and stops.
void StereoView::waitAtEnd() {
    const bool atEnd = headset_.connected() && settings_.waitAtFrameEnd;
    if (atEnd != std::exchange(waitsAtEnd_, atEnd)) {
        log::write(atEnd ? "headset: waits for its next frame at the end of each frame, right after it is handed this "
                           "one (Wait for the Headset at Frame End on)"
                         : "headset: waits for its next frame as the game begins to draw it (Wait for the Headset at "
                           "Frame End off)");
    }
    if (!atEnd) {
        return;
    }
    const double before = waitBegins();
    headset_.waitAhead();
    waitEnded(FrameTimes::Part::headset, before);
    if (headset_.waitedAhead()) {
        startClockFrame();  // else as the next frame begins, where the headset is waited for then
    }
}

// Whether the headset shows the game. It can miss a picture for a moment, and a change of the scene's size takes time.
bool StereoView::worn() const {
    constexpr double kLastingMs = 1000.0;
    return headset_.running() && wornMs_ && nowMs() - *wornMs_ < kLastingMs;
}

// Whether the player plays, with the mouse for looking around, and is not in a menu.
bool StereoView::inPlay() const {
    SDL_Window *window = sdl_.SDL_GetKeyboardFocus();
    return window != nullptr && (!sdl_.SDL_CursorVisible() || sdl_.SDL_GetWindowRelativeMouseMode(window));
}

double StereoView::nowMs() const {
    constexpr double kMsPerNs = 1e-6;
    return static_cast<double>(sdl_.SDL_GetTicksNS()) * kMsPerNs;
}

// The time now for the frame's timing, milliseconds; nothing is measured but with the debug setting or the
// performance view.
double StereoView::timingNow() const {
    return measuring_ ? nowMs() : 0.0;
}

void StereoView::timed(FrameTimes::Part part, double before) {
    if (measuring_) {
        times_.add(part, nowMs() - before);
    }
}

// Measuring each frame's times from now on, or no longer: the render thread's parts, the hooks' calls, the graphics
// card's marks and the frame's hand-over to the headset. With the debug setting from start to end; else only while
// the performance view is shown, so that it costs nothing hidden. The hooks' clock is set up the first time: a
// fraction of a millisecond, once.
void StereoView::setMeasuring(bool measuring) {
    if (measuring == measuring_) {
        return;
    }
    measuring_ = measuring;
    if (measuring && !std::exchange(hookClockStarted_, true)) {
        hookClock_.start();
    }
    if (measuring) {
        // Nothing of before the pause: the hooks' times, and those of the frames marked before it.
        static_cast<void>(hookClock_.take());
        while (headset_.marks().take()) {
        }
        times_.resume();
    }
    measureHeadset();
    interface_.measure(measuring ? &headset_.marks() : nullptr, measuring ? &hookClock_ : nullptr);
}

// What is measured of the frames now, by whether it is asked for and a headset is connected.
void StereoView::measureHeadset() {
    headset_.measure(queue_, measuring_ ? xr::Headset::Measuring::every : unmeasured());
}

// Its key: the performance view, then its legend under it too, then neither. The settings file keeps whether the view
// is shown, not the legend: that is read once, not at each start.
void StereoView::nextPerformance() {
    if (performance_.shown() && !performance_.showsLegend()) {
        performance_.showLegend();
        return;
    }
    showPerformance(!performance_.shown());
    noteForLoss();
    save();
}

// The performance view shown or hidden, by its key or the menu's switch: shown, the mod measures each frame as with
// the debug setting (setMeasuring), and the view keeps the frames from now on; hidden, the log gets what it saw.
void StereoView::showPerformance(bool shown) {
    settings_.performanceView = shown;
    wanted_.performanceView = shown;
    if (shown == performance_.shown()) {
        return;
    }
    if (shown && !performance_.show(texts_)) {
        return;
    }
    if (shown) {
        performanceStats_.restart();
    } else {
        log::info("performance view: {} frames since it was shown, {} of them late, {} dropped (loading apart)",
                  performanceStats_.framesTotal(), performanceStats_.lateTotal(), performanceStats_.droppedTotal());
        performance_.hide();
    }
    setMeasuring(shown || settings_.debug);
}

// At the end of a frame, while the view is shown: its times, when it was to be shown in the headset, or on the desktop
// the monitor's refresh, or a frame at the Frame Rate Limit when that is longer, and the heading of the machine's seat,
// read in this frame.
void StereoView::notePerformance() {
    const std::optional<FrameTimes::Last> &last = times_.last();
    if (!last) {
        return;  // the first frame measured
    }
    const bool inHeadset = views_ != nullptr;
    performanceStats_.add(FrameEnd{
        .intervalMs = last->frame,
        .processorMs = last->processor,
        .modMs = last->mod,
        .graphicsMs = last->graphics,
        .graphicsModMs = last->graphicsMod,
        .displayNs = inHeadset ? std::optional(static_cast<std::int64_t>(headset_.displayTimeNs())) : std::nullopt,
        .periodMs = inHeadset ? headset_.periodMs()
                              : desktopBudgetMs(monitorPeriodMs(performance_.monitorHz()), frameRateLimit()),
        .heading = std::exchange(seatHeading_, std::nullopt)});
}

// What the render thread waits for is no work of the frame's: timed while measuring, and with the headset always, for
// the recommendations. The time now for it, milliseconds; flat, one branch.
double StereoView::waitBegins() const {
    return measuring_ || headset_.connected() ? nowMs() : 0.0;
}

void StereoView::waitEnded(FrameTimes::Part part, double before) {
    if (measuring_ || headset_.connected()) {
        waited(part, nowMs() - before);
    }
}

void StereoView::waited(FrameTimes::Part part, double time) {
    waitedMs_ += time;
    if (measuring_) {
        times_.add(part, time);
    }
}

// Once, as the game starts: the last session's measurements for the menu. The graphics card by its name, as the
// launcher tells an RTX (src/common/upscalers.h).
void StereoView::startFollowing() {
    playWatch_.start(modFolder() / kPlayRecordFile);
    const char *const card =
        sdl_.SDL_GetStringProperty(sdl_.SDL_GetGPUDeviceProperties(device_), SDL_PROP_GPU_DEVICE_NAME_STRING, "");
    rtxCard_ = card != nullptr && std::string_view(card).find("RTX") != std::string_view::npos;
}

// What of the frames is measured without the debug setting and the performance view: the graphics card's work in one
// frame in ten of the headset's.
xr::Headset::Measuring StereoView::unmeasured() const {
    return headset_.connected() ? xr::Headset::Measuring::sampled : xr::Headset::Measuring::nothing;
}

// At the end of each frame while a headset is connected: its work, for the recommendations. A frame counts when the
// headset showed it and the player was on foot or in a machine, not in the game's main menu, by the game's memory;
// where that cannot be read, every frame the headset showed. graphicsMs: of a frame a few before, when it came in this
// one, as the performance view takes it.
void StereoView::followPlay(std::optional<double> graphicsMs) {
    PlaySetup setup = setupOf(settings_, playWatch_.steamVrScale());
    setup.eyeWidth = static_cast<int>(headset_.eyeSize().width);
    setup.eyeHeight = static_cast<int>(headset_.eyeSize().height);
    const bool plays = onFoot_ || seated_ || !playerMachine_.isKnown();
    playWatch_.frame({.nowMs = nowMs(),
                      .waitedMs = std::exchange(waitedMs_, 0.0),
                      .graphicsMs = graphicsMs,
                      .counts = views_ != nullptr && sceneSubmitted_ && plays,
                      .periodMs = headset_.periodMs()},
                     setup);
}

void StereoView::countTime() {
    if (!measuring_ && !headset_.connected()) {
        return;
    }
    using Part = FrameTimes::Part;
    double graphicsMs = 0.0;
    int arrived = 0;
    while (const std::optional<GraphicsTimes> times = headset_.marks().take()) {
        if (times->whole > 0.0) {
            graphicsMs += workOf(*times);
            arrived++;
            if (measuring_) {
                times_.addGraphics(*times);
            }
        }
    }
    if (headset_.connected()) {
        followPlay(arrived != 0 ? std::optional(graphicsMs / arrived) : std::nullopt);
    }
    if (!measuring_) {
        return;
    }
    // The hooks' times of this frame, in the order of Hook.
    constexpr std::array kHookParts{Part::uniforms, Part::draws, Part::passes, Part::outside, Part::panels};
    const HookClock::Frame hooks = hookClock_.take();
    for (std::size_t i = 0; i < kHookParts.size(); i++) {
        times_.add(kHookParts.at(i), hooks.hooks.at(i));
    }
    times_.add(Part::measuring, hooks.measuring);
    times_.add(Part::copies, headset_.endTimes().copies);
    times_.add(Part::submit, headset_.endTimes().submit);
    times_.setLead(headset_.endTimes().lead);
    scan_.frames++;
    if (stepsTimed_) {
        noteSteps();
    }
    const auto day = std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch());
    const std::optional<FrameTimes::Report> report = times_.endFrame(nowMs(), headset_.periodMs(), day.count());
    if (performance_.shown()) {
        notePerformance();
    }
    if (report && settings_.debug) {
        log::write(report->whole);
        log::write(report->processor);
        log::write(report->graphics);
        reportScan();
        reportShadows();
        reportTurns();
        // With the log's lines, every ten seconds: one write for some 1500 frames.
        frameTable_ << times_.takeRows();
        frameTable_.flush();
    }
}

// With the debug setting, every ten seconds: what the mod looked through and replaced of the game's shader constants.
void StereoView::reportScan() {
    // How much of the game's uniform data was looked through for the view's matrices: the mod's own work in
    // each of the game's pushes, to know whether looking only where they can be is worth it.
    const double frames = std::max<double>(static_cast<double>(scan_.frames), 1.0);
    log::info("stereo: in a frame, {:.0f} uniform blocks looked through, {:.0f} floats, {:.0f} changed",
              static_cast<double>(scan_.blocks) / frames, static_cast<double>(scan_.floats) / frames,
              static_cast<double>(scan_.changed) / frames);
    log::info("stereo: in a frame, {:.1f} of the game's passes into the eyes' image after its renderer, {:.2f} "
              "copies of the eye drawn first out of it",
              static_cast<double>(scan_.laterPasses) / frames, static_cast<double>(scan_.eyeCopies) / frames);
    // The game's own time holds any wait of these calls: for the window, or for a queue the headset's software holds.
    log::info("stereo: in a frame, {:.2f} ms in the calls that hand the game's commands to the graphics card",
              scan_.submitMs / frames);
    std::string places;
    for (const Scan::Found &found : scan_.found) {
        if (found.times != 0) {
            places += std::format("; {} floats at {}{}: {:.0f}", found.size, found.place,
                                  found.pixels ? " (pixels)" : "", static_cast<double>(found.times) / frames);
        }
    }
    log::info("stereo: matrices replaced in a frame, by block size and place{}", places);
    scan_ = {};
}

void StereoView::mark(void *commands, GraphicsMark which) {
    if (!measuring_) {
        return;
    }
    ID3D12GraphicsCommandList *const list = commandList(static_cast<const SDL_GPUCommandBuffer *>(commands), device_);
    if (list == nullptr && !std::exchange(unmarked_, true)) {
        log::write("timing: the game's commands are not laid out as the mod knows them: the graphics card's time is "
                   "told for the whole frame and the mod's own commands only");
    }
    headset_.marks().mark(list, which);
}

// The table of each frame's times beside the log, for the debug setting (tools/profile_session.py reads it).
// Once, at start: the list the player's figure is looked for in first, instead of all the game's memory, and the table
// that says which entry it is.
void StereoView::findDrawList() {
    const gamedata::Program program = gamedata::gameProgram();
    drawList_ = gamedata::findDrawList(program);
    figureTable_ = drawList_ ? gamedata::findFigures(program) : std::nullopt;
    if (figureTable_) {
        log::info("the game's table of figures is at {:#x}, the player's walker at {:#x} in the game's world",
                  figureTable_->table, figureTable_->player);
    } else if (drawList_) {
        log::write("the game's table of figures was not found in its code; the player's figure is looked for");
    }
    rides_ = drawList_ ? gamedata::findRides(program, *drawList_) : std::nullopt;
    if (rides_) {
        log::info("the game's table of dirt bikes and snowmobiles is at {:#x} in the game's world", rides_->table);
    } else {
        log::write("the game's table of dirt bikes was not found in its code; on them the view stays behind the rider");
    }
    if (drawList_) {
        log::info("the game's draw list is at {:#x}, its count at {:#x} in the game's world", drawList_->list,
                  drawList_->count);
    } else {
        log::write(
            "the game's draw list was not found in its code; the player's figure is looked for in all its memory");
    }
}

void StereoView::startFrameTable() {
    const std::filesystem::path file = modFolder() / kFrameTableFile;
    frameTable_.open(file, std::ios::binary);  // replaces the last session's
    if (!frameTable_) {
        log::info("stereo: no table of the frames' times at {}", file.string());
        return;
    }
    frameTable_ << FrameTimes::rowsHeader();
    times_.keepRows();
    log::info("stereo: each frame's times go to {}", file.string());
}

// Whether the game draws the player's own figure now, for an eye or the Streamer View, and the view is from its head.
// Only in images of the scene's size: the figure keeps a shadow, and is in the mirrors.
bool StereoView::drawsPlayer() const {
    if (eye_ == nullptr || !figures_.figure()) {
        return false;
    }
    const auto isNow = [this](const std::optional<Pose> &player) {
        return player && isSame(*figures_.figure(), *player);
    };
    return isNow(walkView_.walker()) || (mode().hideDriver && isNow(seatView_.seat()));
}

void StereoView::passStarted(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets, Uint32 count,
                             const SDL_GPUDepthStencilTargetInfo *depth) {
    const HookTime time(hookClock(), inRenderer() ? Hook::passes : Hook::outside);
    census_.passBegun(std::span(targets, targets != nullptr ? count : 0), depth);
    if (replay_.running()) {
        replay_.passBegun(commands, std::span(targets, targets != nullptr ? count : 0), depth);
    }
    figures_.objectStarts();
    const auto isSceneSized = [this](SDL_GPUTexture *texture) {
        return texture != nullptr && textureInfo(texture).width == sceneImage_.width &&
               textureInfo(texture).height == sceneImage_.height;
    };
    scenePass_ = isSceneSized(targets != nullptr && count != 0 ? targets->texture : nullptr) ||
                 isSceneSized(depth != nullptr ? depth->texture : nullptr);
    otherPicture_ = false;
    mirrors_.passStarted();
    if (targets == nullptr || count == 0 || targets->texture == nullptr) {
        return;
    }
    // A picture in colour with a depth of its own, of another size than the scene's: a camera of the game's own, as
    // the mirrors' (square, before the scene, as DirtTownVR found them). The shadows have no colour, the passes over
    // the whole picture no depth.
    otherPicture_ = !scenePass_ && depth != nullptr && depth->texture != nullptr;
    if (otherPicture_ && eye_ != nullptr && !std::exchange(otherPictureLogged_, true)) {
        const SDL_GPUTextureCreateInfo &other = textureInfo(targets->texture);
        log::info("stereo: the game draws a camera of its own into {} x {}, as for its mirrors", other.width,
                  other.height);
    }
    countLaterPass(std::span(targets, count));
    const SDL_GPUTextureCreateInfo &info = textureInfo(targets->texture);
    if (isPicture(info)) {
        target_ = targets->texture;
    }
    if (eye_ != nullptr && !described_) {
        log::info("stereo: the game draws into {} x {}, format {}", info.width, info.height,
                  static_cast<int>(info.format));
    }
}

// With the debug setting: the game drawing into the image the eyes were copied from, after its renderer has returned.
// The headset cannot take an eye from that image later in the frame, and this tells what the game still
// does to it, such as its FXAA.
void StereoView::countLaterPass(std::span<const SDL_GPUColorTargetInfo> targets) {
    if (!settings_.debug || eye_ != nullptr || asking_ || eyeImage_ == nullptr) {
        return;
    }
    const bool intoEyes = std::ranges::any_of(
        targets, [this](const SDL_GPUColorTargetInfo &target) { return target.texture == eyeImage_; });
    scan_.laterPasses += intoEyes ? 1 : 0;
}

// In the passes that draw an eye's scene with a depth image of the scene's size, the lenses' hidden area goes into
// that image first. The game's passes over the whole picture after the scene have no depth image, and stay as they are.
// The Streamer View is not seen through a lens.
void StereoView::passBegun(SDL_GPURenderPass *pass, const SDL_GPUColorTargetInfo *targets, Uint32 count,
                           const SDL_GPUDepthStencilTargetInfo *depth) {
    const HookTime time(hookClock(), inRenderer() ? Hook::passes : Hook::outside);
    if (eye_ == nullptr || pass == nullptr) {
        return;
    }
    if (depth == nullptr || depth->texture == nullptr) {
        return;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(depth->texture);
    if (!described_) {
        log::info("stereo: with a depth image of {} x {}, format {}, {}", info.width, info.height,
                  static_cast<int>(info.format),
                  depth->load_op == SDL_GPU_LOADOP_CLEAR ? std::format("cleared to {}", depth->clear_depth)
                                                         : std::string("not cleared"));
    }
    if (info.width != sceneImage_.width || info.height != sceneImage_.height) {
        return;
    }
    sceneDepth_ = depth->texture;
    if (settings_.lensMask && !flatPicture_ && !streamer_.drawing) {
        hiddenArea_.draw(pass, eyeIndex_, std::span(targets, targets != nullptr ? count : 0), *depth);
    }
    // The game's pipelines of machines, tagged, scale their normals by the blend constant, which SDL sets to 1 as each
    // pass begins: in the eyes' scene, and only for the mod's outline shader, which makes them whole again, it is
    // kMachineScale. One call a pass. The ground's and nature's need no constant.
    if (count > kNormalsTarget && machinesTagged_.load(std::memory_order_relaxed) &&
        ownOutlineShader_.load(std::memory_order_relaxed)) {
        sdl_.SDL_SetGPUBlendConstants(pass, SDL_FColor{kMachineScale, kMachineScale, kMachineScale, 1.0f});
    }
}

std::span<const std::byte> StereoView::constants(std::span<const std::byte> data, bool forPixels) {
    const HookTime time(hookClock(), inRenderer() ? Hook::uniforms : Hook::outside);
    return shadows_.constants(replaceConstants(data, forPixels), forPixels);
}

std::span<const std::byte> StereoView::computeConstants(std::span<const std::byte> data) {
    return pairOther_.eye != nullptr ? data : constants(data, false);
}

std::span<const std::byte> StereoView::replaceConstants(std::span<const std::byte> data, bool forPixels) {
    const std::span floats(reinterpret_cast<const float *>(data.data()), data.size() / sizeof(float));
    const std::optional<ViewMatrices> view = readViewBlock(floats);
    if (view && (headset_.running() || !headset_.connected())) {
        finder_.viewUploaded();
    }
    // In the eyes, the figures are only needed to hide the player's own and check its place: in first person, at the
    // seat and, with the improved mirrors, in any cab. Behind a machine, in third person and in the menus, the game's
    // thousands of blocks are left alone.
    if (asking_ || (eye_ != nullptr && watchesFigure())) {
        figures_.constants(floats);
    }
    if (eye_ == nullptr) {
        return data;
    }
    watchShadows(floats, forPixels, view);
    if (otherPicture_) {
        return inMirror(data, forPixels,
                        {.replacement = replacement_ ? &*replacement_ : nullptr, .counted = true, .camera = eye_});
    }
    startReplacement(view);
    return eyeBlock(data, forPixels,
                    {.replacement = replacement_ ? &*replacement_ : nullptr,
                     .picture = drawnPicture(),
                     .pictureScale = pictureScale_,
                     .counted = true});
}

// A block of constants for an eye's picture: its view in the place of the game's (EyeBlock), the outlines' widths in
// the view block, and with the mod's smoothing, the game's own FXAA left out: SMAA is made for a picture as it was
// drawn, and finds little in one FXAA has gone over (DirtTownVR's smoothing after it showed hardly at all), and DLAA
// for one whose edges are still hard. The game's pass still runs, and gives the picture as it is. A flat picture the
// smoothing cannot read keeps the game's FXAA, and so does the Streamer View without a smoothing of its own; its block
// also has the sizes of its own pictures in the place of the eye's. Valid until the next call.
std::span<const std::byte> StereoView::eyeBlock(std::span<const std::byte> data, bool forPixels, const EyeBlock &eye) {
    const std::span floats(reinterpret_cast<const float *>(data.data()), data.size() / sizeof(float));
    const bool view = floats.size() == kViewBlockFloats && readViewBlock(floats).has_value();
    const bool unread = flatPicture_ && flatUnreadLogged_;
    const bool byMod = streamer_.drawing ? streamer_.smooths : (smooths() || shift_.has_value()) && !unread;
    const bool smoothed = forPixels && view && byMod;
    if (eye.replacement == nullptr || floats.size_bytes() != data.size() || floats.size() > replaced_.size()) {
        return smoothed && withoutFxaa(floats, replaced_, false) ? std::as_bytes(std::span(replaced_)) : data;
    }
    const std::span copy = std::span(replaced_).first(floats.size());
    const std::size_t replaced = forPixels ? eye.replacement->applyForPixels(floats, copy, eye.picture)
                                           : eye.replacement->apply(floats, copy, eye.picture);
    if (view && replaced != 0) {
        writeOutlines(copy, eye.pictureScale);
        if (streamer_.drawing) {
            resizePictures(copy, {.width = sceneImage_.width, .height = sceneImage_.height}, streamer_.window);
        }
    }
    if (eye.counted) {
        replacements_ += replaced;
        countBlock(floats, copy, replaced, forPixels);
    }
    if (smoothed && withoutFxaa(floats, copy, replaced != 0)) {
        return std::as_bytes(copy);
    }
    return replaced == 0 ? data : std::as_bytes(copy);
}

// At the picture's first view block of its camera: what the mod puts in the place of the game's view, the eye's. The
// flat picture keeps the game's own view, shifted by this frame's shift when the mod smooths over frames (the shift
// TAA, DLAA, DLSS and FSR are told of); the mod also writes its outline choices into its block.
void StereoView::startReplacement(const std::optional<ViewMatrices> &view) {
    if (!view || replacement_ || !isViewOf(*view, eye_->camera)) {
        return;
    }
    eyeDepth_ = depthRange(*view);
    if (!flatPicture_) {
        replacement_.emplace(*view, eyeMatrices(*shadedEye_, *eyeDepth_));
        if (pairOther_.shaded != nullptr) {
            otherReplacement_.emplace(*view, eyeMatrices(*pairOther_.shaded, *eyeDepth_));  // One Run's other eye
        }
        return;
    }
    replacement_.emplace(*view,
                         shift_ ? shiftedMatrices(*view, *shift_, sceneImage_.width, sceneImage_.height) : *view);
    if (shift_ && !std::exchange(flatShiftLogged_, true)) {
        log::info("stereo: the flat picture is shifted by less than a pixel in each frame, for the smoothing over "
                  "frames");
    }
}

// The outlines' widths in the eye's picture, into a copy of the game's view block: the ink's where the game has its one
// width, which its own outline shader and its ground shaders read, in whole pixels; the rest of the player's choices,
// and the strength of each type's line, where only the mod's outline shader reads. A few sums each time the game
// gives its view block.
void StereoView::writeOutlines(std::span<float> copy, double scale) {
    gameOutlineWidth_ = copy[kOutlineWidthAt];
    outlinePicture_ = {copy[kOutlinePictureAt], copy[kOutlinePictureAt + 1]};
    outlineWidths_ = outlineWidths(static_cast<double>(copy[kOutlineWidthAt]), scale, mode());
    copy[kOutlineWidthAt] = static_cast<float>(outlineWidths_.ink.pixels);
    if (ownOutlineShader_.load(std::memory_order_relaxed)) {
        copy[kOutlineChoicesAt] = outlineChoices(outlineWidths_, machinesTagged_.load(std::memory_order_relaxed));
        copy[kOutlineStrengthsAt] = outlineStrengths(outlineWidths_);
    }
}

// A block of a camera of the game's own, such as a mirror's: the eye's view where the block has it, and in a mirror's
// picture the player's turn of the mirror and a convex mirror's curve (src/stereo/mirror_turn.h). The objects stay in
// the mirror camera's view otherwise (drawnPicture). In One Run, whose one camera is between the eyes, each eye's
// picture of the mirror is made for the eye's own place, while its passes are played again for the other; else for the
// camera, which is the eye but in Same Camera. Each block looked through, and copied only when something in it changes.
std::span<const std::byte> StereoView::inMirror(std::span<const std::byte> data, bool forPixels, const EyeBlock &eye) {
    const std::span floats(reinterpret_cast<const float *>(data.data()), data.size() / sizeof(float));
    if (floats.size_bytes() != data.size() || floats.size() > replaced_.size()) {
        return data;
    }
    const std::span copy = std::span(replaced_).first(floats.size());
    if (!settings_.improvedMirrors) {
        // The game's own mirrors: only the eye's view where the block has it, copied only then.
        const std::size_t replaced = eye.replacement == nullptr ? 0
                                     : forPixels ? eye.replacement->applyForPixels(floats, copy, Picture::otherCamera)
                                                 : eye.replacement->apply(floats, copy, Picture::otherCamera);
        replacements_ += eye.counted ? replaced : 0;
        return replaced == 0 ? data : std::as_bytes(copy);
    }
    std::size_t changed = 0;
    if (eye.replacement != nullptr) {
        changed = forPixels ? eye.replacement->applyForPixels(floats, copy, Picture::otherCamera)
                            : eye.replacement->apply(floats, copy, Picture::otherCamera);
    }
    const Vector3 from = replay_.playsMirrors() ? eye.camera->drawnFrom : Vector3{};
    // The second change goes over the first one's, where there was one.
    changed += mirrors_.apply(changed != 0 ? std::span<const float>(copy) : floats, copy, readViewBlock(floats),
                              forPixels, from);
    replacements_ += eye.counted ? changed : 0;
    return changed == 0 ? data : std::as_bytes(copy);
}

namespace {

// Each mirror's turn in the settings file, by the machine's key and the mirror's place.
constexpr std::array<std::string_view, kMirrorPlaces> kMirrorNames{"_left", "_centre", "_right"};

// The mod's own turn of each mirror, before the player's: the side ones further out than the game has them.
constexpr std::array<double, kMirrorPlaces> kMirrorsOutward{-kDefaultMirrorsOut, 0.0, kDefaultMirrorsOut};

}  // namespace

// The mirrors of the machine the player drives, and the machine's right, for this frame's mirror passes: the mod's
// turn of each and the player's own on it, in the mode played now. Read once a frame.
void StereoView::readMirrorTurns() {
    for (std::size_t place = 0; place < kMirrorPlaces; place++) {
        mirrorKey_ = machineKey_;
        mirrorKey_ += kMirrorNames.at(place);
        const Vector3 own = settings_.mirrors[playMode_].at(mirrorKey_);
        mirrorTurns_.byPlace.at(place) = {
            .right = std::clamp(kMirrorsOutward.at(place) + own.x, -kMostMirrorTurn, kMostMirrorTurn),
            .up = std::clamp(own.y, -kMostMirrorTurn, kMostMirrorTurn)};
    }
    mirrorTurns_.placed = mirrorSeat_.known();
    mirrorTurns_.right = mirrorSeat_.right();
}

// Where the player is now, for the menu: on foot in first person, or in a machine's cab, with its camera offset and,
// with the enhanced mirrors, the player's own turn of each of its mirrors; nothing elsewhere.
std::optional<settings_ui::CurrentPlace> StereoView::currentPlace() const {
    const bool onFoot = walkView_.walker().has_value();
    if (!onFoot && !seated_ && !seatView_.eyes()) {
        return std::nullopt;
    }
    settings_ui::CurrentPlace place;
    const std::string_view key = placeKey();
    place.machine = key == gamedata::kWalkerName ? std::string() : std::string(key);
    place.offset = settings_.eyes[playMode_].at(key);
    place.hasMirrors = !onFoot && settings_.improvedMirrors && !machineKey_.empty();
    place.mode = playMode_;
    for (std::size_t i = 0; place.hasMirrors && i < kMirrorPlaces; i++) {
        place.mirrors.at(i) = settings_.mirrors[playMode_].at(machineKey_ + std::string(kMirrorNames.at(i)));
    }
    return place;
}

// The menu's buttons that put back the camera offset or the mirrors' turns where the player is: from the next frame
// on, as the keys' own reset does; written to the file when the menu closes.
void StereoView::resetPlace(const menu::Menu::Resets &resets) {
    const bool onFoot = walkView_.walker().has_value();
    if (resets.offset) {
        settings_.eyes[playMode_].set(placeKey(), {});
        log::write("stereo: the view's offset is put back, from the menu");
        menuChanged_ = true;
    }
    if (resets.mirrors && !onFoot && !machineKey_.empty()) {
        for (const std::string_view name : kMirrorNames) {
            settings_.mirrors[playMode_].set(machineKey_ + std::string(name), {});
        }
        log::info("stereo: the mirrors' turns {} are put back, from the menu", playModeWords(playMode_));
        menuChanged_ = true;
    }
}

// The player's turn of each mirror in this cab, kept for the next time in the mode played now: four keys of its own for
// each mirror. Only in a cab whose seat is known, with either cab camera.
void StereoView::turnMirrorsByKeys(double now) {
    constexpr std::array<Text, kMirrorPlaces> kNames{Text::leftMirror, Text::middleMirror, Text::rightMirror};
    const double seconds = now - std::exchange(mirrorsKeysAt_, now);
    for (std::size_t index = 0; index < kMirrorPlaces; index++) {
        MirrorTurn &turn = mirrorTurns_.byPlace.at(index);
        const bool turning = mirrorSeat_.known() && !machineKey_.empty() &&
                             turnMirror(turn, held_, seconds, static_cast<MirrorPlace>(index));
        if (turning) {
            mirrorKey_ = machineKey_;
            mirrorKey_ += kMirrorNames.at(index);
            settings_.mirrors[playMode_].set(mirrorKey_, {turn.right - kMirrorsOutward.at(index), turn.up, 0.0});
        } else if (mirrorsTurning_.at(index)) {
            log::info("stereo: the {} mirror is turned {:.1f} degrees right and {:.1f} up {}",
                      kMirrorNames.at(index).substr(1), turn.right, turn.up, playModeWords(playMode_));
            message_.show(texts_.of(Text::messageMirrors, {{"mirror", texts_.of(kNames.at(index))},
                                                           {"turn", turnWords(texts_, turn.right, turn.up)}}),
                          now);
            save();
        }
        mirrorsTurning_.at(index) = turning;
    }
}

// In a mirror's picture the objects stay in the mirror camera's view. The eye's correction takes the game's view of the
// eye to the eye's own, wider or narrower and turned with the head: in a mirror's picture it would enlarge and move
// what the glass shows, which the glass then looks up as the game drew it.
Picture StereoView::drawnPicture() const {
    return otherPicture_ ? Picture::otherCamera : Picture::camera;
}

// With the debug setting: one more of the game's blocks looked through for the view's matrices, of which so many were
// replaced in `changed`.
void StereoView::countBlock(std::span<const float> block, std::span<const float> changed, std::size_t replaced,
                            bool forPixels) {
    if (!settings_.debug) {
        return;
    }
    scan_.blocks++;
    scan_.floats += block.size();
    scan_.changed += replaced == 0 ? 0 : 1;
    if (replaced != 0) {
        noteFound(block, changed, forPixels);
    }
}

// With the debug setting, while an eye is drawn: the game's constants that have to do with its shadows. view: the
// block's, when it is a view block.
void StereoView::watchShadows(std::span<const float> block, bool forPixels, const std::optional<ViewMatrices> &view) {
    if (!settings_.debug || streamer_.drawing) {
        return;
    }
    ShadowWatch &watch = shadowWatch_.at(eyeIndex_);
    if (!forPixels) {
        watch.vertexBlock(block);
    } else if (view && isViewOf(*view, eye_->camera)) {
        watch.pixelView(block);
    }
}

// With the debug setting, every ten seconds: where the game's shadow maps lay around each eye, or the flat picture, in
// one run of its renderer, with the camera it was given, and whether the maps were drawn with the light matrices the
// pixels then looked the shadow up with. For the shadows that lighten around the player with the sun to the side, and
// those that seem to reach further in VR than flat.
void StereoView::reportShadows() {
    const auto describe = [](std::string_view name, const ShadowMap &map) {
        return map.used
                   ? std::format("; {} map {:.1f} m wide and {:.1f} m deep, the eye at {:.3f}, {:.3f}, depth {:.4f}, "
                                 "reaching {:.1f} m towards the sun",
                                 name, map.widthM, map.depthM, map.x, map.y, map.depth, map.reachM)
                   : std::format("; {} map not used", name);
    };
    for (std::size_t index = 0; index < shadowWatch_.size(); index++) {
        ShadowWatch &watch = shadowWatch_.at(index);
        if (!watch.complete() || !watch.maps()) {
            continue;
        }
        const ShadowMaps &maps = *watch.maps();
        const ShadowView &view = watch.view();
        log::info(
            "stereo: shadows, {}, drawn {:.0f} degrees upright, {:.2f} as wide as high, to {:.0f} m: the sun {:.0f} "
            "degrees to the left and {:.0f} up{}{}{}; in the cab map's box below 1: {:.2f}; {} light matrices drew the "
            "maps, {} of them are the ones the pixels use",
            view.flat ? std::string("the flat picture") : std::format("eye {}", index), view.fovDegrees, view.aspect,
            view.farM, maps.sunLeftDegrees, maps.sunUpDegrees, describe("sun", maps.sunMap),
            describe("far", maps.farMap), describe("cab", maps.cabMap), maps.cabBox, watch.lights(),
            watch.lightsOfView());
        watch = {};
    }
}

// With the debug setting: where in a block of this size a matrix was replaced, the layout of the game's uniform data,
// so that the scan can become a check at those places only.
void StereoView::noteFound(std::span<const float> block, std::span<const float> changed, bool forPixels) {
    constexpr std::size_t kStep = 4;     // floats: the scan's step, a row of a matrix
    constexpr std::size_t kMatrix = 16;  // floats
    for (std::size_t place = 0; place + kStep <= block.size(); place += kStep) {
        if (std::ranges::equal(block.subspan(place, kStep), changed.subspan(place, kStep))) {
            continue;
        }
        const auto same = [&](const Scan::Found &found) {
            return found.size == block.size() && found.place == place && found.pixels == forPixels;
        };
        const auto known = std::ranges::find_if(scan_.found, same);
        const auto free = std::ranges::find_if(scan_.found, [](const Scan::Found &found) { return found.times == 0; });
        if (known != scan_.found.end()) {
            known->times++;
        } else if (free != scan_.found.end()) {
            *free = {.size = block.size(), .place = place, .pixels = forPixels, .times = 1};
        }
        place += kMatrix - kStep;
    }
}

SceneSize StereoView::sceneSize(const void *renderer, const SceneSize &wanted) {
    if (renderer != sceneRenderer_) {
        return wanted;
    }
    if (!worn()) {
        return flatSceneSize(wanted);
    }
    // With DLSS the game draws fewer pixels, which DLSS enlarges to the size shown once the eyes are drawn. VR's
    // choice: the headset shows the game, also in a frame whose beginning has not yet noted the mode.
    const Smoothing chosen = settings_.modes[PlayMode::vr].smoothing;
    const PictureSize shown = shownSize();
    const PictureSize drawn =
        enlarges(chosen) && smoothsOverFrames(chosen) ? frameSmoothing_.drawnSize(frameModeOf(chosen), shown) : shown;
    return {.width = drawn.width, .height = drawn.height, .scale = 1.0f};
}

void StereoView::render(RenderFunction original, const RenderCall &call, const void *from) {
    target_ = nullptr;
    if (pictureMaker_.calls(from)) {
        original(call.renderer, call.commands, call.world, call.camera, call.time, call.postCommands);
        return;  // and its renderer is never taken for the scene's, however large its picture
    }
    const bool scene = call.renderer == sceneRenderer_ && sceneCommands_ == nullptr;
    if (scene) {
        // Also while the headset is off: the game draws its main menu and its maps from different places, and the
        // function is called just before the renderer in the menu, which comes first.
        resizeFinder_.rendererCalled(from, call.renderer, static_cast<double>(sceneImage_.width) / sceneImage_.height);
    }
    const xr::EyeViews *views = scene ? beginFrame() : nullptr;
    if (views == nullptr) {
        if (scene) {
            renderFlat(original, call);  // launched flat, or the headset off
            return;
        }
        original(call.renderer, call.commands, call.world, call.camera, call.time, call.postCommands);
        followRenderers(call.renderer);
        return;
    }
    walkView_.lookUpAndDown(settings_.lookUpOnFoot);
    timeTurn();
    const GameCamera camera = steadyCamera(original, call);
    if (settings_.debug) {
        noteTurn(camera);
    }
    RenderCall steady = call;
    steady.camera = &camera;
    aimTools(call, camera, *views);
    const double before = timingNow();
    hiddenDraws_ = 0;
    hiddenArea_.update(headset_, *views);
    // With TAA, DLAA or DLSS, each frame's pictures are shifted by less than a pixel, another way in each frame.
    shift_ = smoothsOverFrames() ? std::optional(frameSmoothing_.beginFrame(frameMode(), shownSize())) : std::nullopt;
    // The dominant eye last: the game then shows it in its window.
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const std::size_t first = 1 - last;
    const std::optional<std::array<EyeCamera, 2>> eyes = eyeCameras(camera, *views);
    if (eyes) {
        hearFromHead(*eyes);
        drawStreamer(original, steady, *views);
    }
    std::array<bool, 2> drawn{};
    if (eyes && playsOneRun()) {
        drawn = drawPair(original, steady, *eyes);
    } else if (eyes) {
        drawn.at(first) = drawPicture(original, steady, eyes->at(first), first);
        checkFigure();
        drawn.at(last) = drawPicture(original, steady, eyes->at(last), last);
    }
    const bool firstDrawn = drawn.at(first);
    const bool lastDrawn = drawn.at(last);
    timed(FrameTimes::Part::drawing, before);
    steerWalk(call, camera, *views);
    reportHidden(static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    followRenderers(call.renderer);
    shownEye_ = lastDrawn ? std::optional(views->at(last)) : std::nullopt;
    otherEye_ = firstDrawn ? std::optional(views->at(first)) : std::nullopt;
    if (firstDrawn && lastDrawn) {
        sceneCommands_ = static_cast<SDL_GPUCommandBuffer *>(call.commands);
        described_ = true;
    }
}

// The sound of the game's next frame is heard from where the player's head is in this one, whatever the view: a frame
// late, as the game updates its sound before it draws. Without the headset's views nothing is told, and the game's own
// camera counts again a moment later. A few sums a frame; nothing with the setting off.
void StereoView::hearFromHead(const std::array<EyeCamera, 2> &eyes) const {
    if (!settings_.soundFollowsHead) {
        return;
    }
    const GameCamera head = headCamera(eyes[0], eyes[1]);
    if (plausible(head)) {
        gamedata::hearFrom({.place = {head.position[0], head.position[1], head.position[2]},
                            .yaw = head.yaw,
                            .pitch = head.pitch,
                            .roll = head.roll});
    }
}

// A frame without the headset's views: launched flat, or the headset off. The game's renderer runs once, for the
// game's window, from the mod's camera: first person on foot and in the cab, with the mouse and the stick looking
// around, up and down too as there is no head to do it, at the game's own field of view; and the mod's choices of
// outlines go into the picture as into an eye's. The keys were handled as the frame began. Costs what the game's own
// frame does, and the mod's camera (microseconds).
void StereoView::renderFlat(RenderFunction original, const RenderCall &call) {
    walkView_.lookUpAndDown(true);
    leaveTurnTimes();
    const GameCamera camera = steadyCamera(original, call);
    const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
    aimFlat(call, camera);
    const double before = timingNow();
    hiddenDraws_ = 0;
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    // With TAA, DLAA or DLSS, the picture is shifted by less than a pixel, another way in each frame.
    shift_ = smoothsOverFrames() ? std::optional(frameSmoothing_.beginFrame(frameMode(), flatShown())) : std::nullopt;
    flatPicture_ = true;
    const bool drawn = drawPicture(original, call, flatEye(camera, aspect), last);
    flatPicture_ = false;
    checkFigure();
    described_ = described_ || drawn;
    if (drawn) {
        flatFrame_ = true;
        sceneCommands_ = static_cast<SDL_GPUCommandBuffer *>(call.commands);  // smoothed once they are sent
    }
    timed(FrameTimes::Part::drawing, before);
    if (walks_) {
        gamedata::walkAsGame();  // flat, the walk goes where the camera looks, as in the game
    }
    reportHidden(static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    followRenderers(call.renderer);
    shownEye_.reset();
    otherEye_.reset();
}

// Flat, before the frame is drawn, the game's aim for it and until the next one: in first person on foot the camera's
// line of sight, as the game aims from its own camera behind the walker otherwise; the game's own aim else. steady: the
// camera the picture is drawn from.
void StereoView::aimFlat(const RenderCall &call, const GameCamera &steady) {
    if (!aims_) {
        return;
    }
    if (!onFeet()) {
        gamedata::aimAsGame();
        return;
    }
    const AimRay sight = cameraRay(steady);
    gamedata::aimAlong(seenFrom(placeOf(*call.camera), call.camera->yaw, sight));
    gamedata::aimNow(call.world, sight);
    if (settings_.debug) {
        reportAim(*call.camera, static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    }
}

// Before the frame is drawn, the game's aim for it and until the next one: in first person on foot the player's line of
// sight, from the dominant eye and straight ahead of the head, as the game's camera of this frame sees it; the game's
// own otherwise. steady: the camera the eyes are placed from.
void StereoView::aimTools(const RenderCall &call, const GameCamera &steady, const xr::EyeViews &views) {
    if (!aims_) {
        return;
    }
    if (!onFeet() || !origin_) {
        gamedata::aimAsGame();
        return;
    }
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
    const AimRay sight = sightRay(eyeCamera(steady, *origin_, views.at(last), aspect),
                                  eyeCamera(steady, *origin_, views.at(1 - last), aspect));
    gamedata::aimAlong(seenFrom(placeOf(*call.camera), call.camera->yaw, sight));
    gamedata::aimNow(call.world, sight);
    if (settings_.debug) {
        reportAim(*call.camera, static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    }
}

// With the debug setting, every two seconds while the player's sight is the aim: what the game asked for and what it
// got, to check the reading of the game's code (docs/game-memory.md).
void StereoView::reportAim(const GameCamera &game, double now) {
    constexpr double kEvery = 2.0;  // seconds
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    aimFrames_++;
    if (now < aimLogAt_) {
        return;
    }
    aimLogAt_ = now + kEvery;
    const gamedata::AimNotes notes = gamedata::takeAimNotes();
    log::info("aim: {} calls of the game's aim in {} frames, {} given the player's sight, on {} thread; {} set again "
              "for the frame's own sight",
              notes.calls, aimFrames_, notes.sights, notes.otherThread ? "another" : "the render", notes.again);
    if (notes.chain) {
        const gamedata::WorldPoint point = notes.chain->point.value_or(gamedata::WorldPoint{});
        const Vector3 away = Vector3{point[0], point[1], point[2]} - notes.sight.origin;
        log::info("aim: the chain reaches {:.2f} m; the sight meets {}, {:.2f} m from the eye", notes.chain->reachM,
                  !notes.chain->point     ? "nothing within it"
                  : notes.chain->onObject ? "a machine or a tree"
                                          : "the ground or a rock",
                  notes.chain->point ? std::sqrt(dot(away, away)) : 0.0);
    }
    aimFrames_ = 0;
    if (spots_) {
        const gamedata::AimSpotNotes spot = gamedata::takeAimSpotNotes();
        log::info("aim spot: {} calls of the game's spot, {} the drill's own, {} given the aim's point, on {} thread; "
                  "at the last, tool {} in the hand and the aim on {}",
                  spot.calls, spot.games, spot.spots, spot.otherThread ? "another" : "the render", spot.tool,
                  spot.aimed ? "something within reach" : "nothing within reach");
    }
    if (notes.calls == 0) {
        return;
    }
    const auto pitch = [](const Vector3 &direction) {
        return std::asin(std::clamp(direction.y, -1.0, 1.0)) * kDegrees;
    };
    const Vector3 fromCamera = notes.game.origin - placeOf(game);
    log::info("aim: the game's ray from ({:.2f}, {:.2f}, {:.2f}) heading {:.1f} pitch {:.1f} degrees, {:.3f} m from "
              "the camera its renderer got",
              notes.game.origin.x, notes.game.origin.y, notes.game.origin.z,
              headingOf(notes.game.direction).value_or(0.0) * kDegrees, pitch(notes.game.direction),
              std::sqrt(dot(fromCamera, fromCamera)));
    if (notes.sights == 0) {
        return;
    }
    const Vector3 apart = notes.sight.origin - notes.game.origin;
    const double gameLength = std::sqrt(dot(notes.game.direction, notes.game.direction));
    const double along = gameLength > 0.0 ? dot(notes.sight.direction, notes.game.direction) / gameLength : 1.0;
    log::info("aim: the player's ray from ({:.2f}, {:.2f}, {:.2f}) heading {:.1f} pitch {:.1f} degrees, {:.2f} m "
              "from the game's and {:.1f} degrees off it",
              notes.sight.origin.x, notes.sight.origin.y, notes.sight.origin.z,
              headingOf(notes.sight.direction).value_or(0.0) * kDegrees, pitch(notes.sight.direction),
              std::sqrt(dot(apart, apart)), std::acos(std::clamp(along, -1.0, 1.0)) * kDegrees);
}

// The walker's way until the next frame: in first person on foot, forward is where the player's head looks, seen from
// above, as far from the game's camera of this frame as the head is turned; the game's camera's otherwise, and while
// the head looks straight up or down. steady: the camera the eyes were placed from.
void StereoView::steerWalk(const RenderCall &call, const GameCamera &steady, const xr::EyeViews &views) {
    if (!walks_) {
        return;
    }
    std::optional<double> turn;
    if (onFeet() && origin_) {
        const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
        const AimRay sight = sightRay(eyeCamera(steady, *origin_, views.at(0), aspect),
                                      eyeCamera(steady, *origin_, views.at(1), aspect));
        turn = headTurn(sight.direction, call.camera->yaw);
    }
    if (!turn) {
        gamedata::walkAsGame();
        return;
    }
    gamedata::walkTurned(*turn);
    if (settings_.debug) {
        reportWalk(static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND);
    }
}

// With the debug setting, every two seconds while the walk follows the head: what the game read and what it was
// given, to check the reading of the game's code (docs/game-memory.md, "The walk on foot").
void StereoView::reportWalk(double now) {
    constexpr double kEvery = 2.0;  // seconds
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    walkFrames_++;
    if (now < walkLogAt_) {
        return;
    }
    walkLogAt_ = now + kEvery;
    const gamedata::WalkNotes notes = gamedata::takeWalkNotes();
    log::info("walk: {} readings of the walk's controls in {} frames, {} turned to the head, on {} thread; the last "
              "push {:.2f} ahead and {:.2f} right, given as {:.2f} and {:.2f}, the head {:.1f} degrees to the right",
              notes.reads, walkFrames_, notes.turned, notes.otherThread ? "another" : "the render", notes.pushed.ahead,
              notes.pushed.right, notes.given.ahead, notes.given.right, notes.turn * kDegrees);
    walkFrames_ = 0;
}

// Only a copy of the whole of the picture the eyes were drawn in, as the game makes into its window: its own copies of
// parts of it are left as they are.
StereoView::WindowCopy StereoView::windowBlit(SDL_GPUCommandBuffer *commands, SDL_GPUBlitInfo &info) {
    if (!shownEye_) {
        return flatWindowBlit(info) ? WindowCopy::eye : WindowCopy::other;
    }
    const EyeView dominant = *shownEye_;
    if (info.source.texture == nullptr || info.source.texture != eyeImage_) {
        return WindowCopy::other;
    }
    const SDL_GPUTextureCreateInfo &picture = textureInfo(info.source.texture);
    if (info.source.x != 0 || info.source.y != 0 || info.source.w != picture.width || info.source.h != picture.height) {
        return WindowCopy::other;
    }
    if (settings_.monitorView == MonitorView::none) {
        // Nothing of the eyes is copied; the window is cleared as its commands go, the game's interface with it.
        blackWindow_ = true;
        return WindowCopy::none;
    }
    if (settings_.monitorView == MonitorView::streamer && blitStreamer(info)) {
        return WindowCopy::eye;
    }
    // Both eyes: the other one into its half here, the dominant one into the other half by the game's copy.
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const std::array<PictureRect, 2> halves =
        windowHalves(info.destination.x, info.destination.y, info.destination.w, info.destination.h);
    const bool both = settings_.monitorView == MonitorView::both && blitOtherEye(commands, info, halves.at(1 - last));
    if (both) {
        const PictureRect &half = halves.at(last);
        info.destination.x = half.x;
        info.destination.y = half.y;
        info.destination.w = half.width;
        info.destination.h = half.height;
        info.load_op = SDL_GPU_LOADOP_LOAD;  // the other half is drawn already
    }
    // The same picture with its edges smoothed, as the headset shows it, where there is one: with DLSS it is larger
    // than the game's, so the part to show is worked out in the pixels of the picture that is shown.
    const SDL_GPUTextureCreateInfo &shown = smoothedWindow_ != nullptr ? textureInfo(smoothedWindow_) : picture;
    const bool full = settings_.monitorView == MonitorView::full;
    if (full) {
        const PictureRect place = wholeInside(shown.width, shown.height,
                                              {.x = info.destination.x,
                                               .y = info.destination.y,
                                               .width = info.destination.w,
                                               .height = info.destination.h});
        info.destination.x = place.x;
        info.destination.y = place.y;
        info.destination.w = place.width;
        info.destination.h = place.height;
        info.load_op = SDL_GPU_LOADOP_CLEAR;  // the bars beside it
        info.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    }
    const PictureRect crop =
        full ? PictureRect{.x = 0, .y = 0, .width = shown.width, .height = shown.height}
             : mirrorCrop(shown.width, shown.height, info.destination.w, info.destination.h, dominant);
    info.source.x = crop.x;
    info.source.y = crop.y;
    info.source.w = crop.width;
    info.source.h = crop.height;
    if (smoothedWindow_ != nullptr) {
        info.source.texture = smoothedWindow_;
    }
    if (std::exchange(windowLogged_, settings_.monitorView) != settings_.monitorView) {
        log::info("window: the eye's {} x {} pixels shown from {} x {}, {}", shown.width, shown.height, crop.width,
                  crop.height, full ? "all of it, in its own shape" : "in the window's shape");
    }
    return WindowCopy::eye;
}

// With both eyes on the monitor: the eye drawn first, as the headset gets it, into its half of the window, in the
// half's shape. False when it has no picture this frame: the dominant eye then fills the window as usual.
bool StereoView::blitOtherEye(SDL_GPUCommandBuffer *commands, const SDL_GPUBlitInfo &info, const PictureRect &half) {
    const std::size_t first = settings_.rightEyeDominant ? 0 : 1;
    SDL_GPUTexture *const picture = otherWindow_ != nullptr ? otherWindow_ : eyeTextures_.at(first);
    if (!otherEye_ || picture == nullptr || half.width == 0 || half.height == 0) {
        return false;
    }
    const SDL_GPUTextureCreateInfo &shown = textureInfo(picture);
    const PictureRect crop = mirrorCrop(shown.width, shown.height, half.width, half.height, *otherEye_);
    SDL_GPUBlitInfo other = info;
    other.source = {.texture = picture,
                    .mip_level = 0,
                    .layer_or_depth_plane = 0,
                    .x = crop.x,
                    .y = crop.y,
                    .w = crop.width,
                    .h = crop.height};
    other.destination.x = half.x;
    other.destination.y = half.y;
    other.destination.w = half.width;
    other.destination.h = half.height;
    sdl_.SDL_BlitGPUTexture(commands, &other);
    return true;
}

// Spectator View Off, in the headset: the window cleared to black as the game's commands for it go, over its
// interface too, which the headset has on a panel of its own. One clear of the window, where the game's copy of the
// eye was a pass over it.
void StereoView::blackenWindow(SDL_GPUCommandBuffer *commands) {
    if (windowImage_ == nullptr) {
        return;
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = windowImage_;
    target.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    if (SDL_GPURenderPass *const pass = sdl_.SDL_BeginGPURenderPass(commands, &target, 1, nullptr); pass != nullptr) {
        sdl_.SDL_EndGPURenderPass(pass);
    }
}

// The kind of machine the player controls, as its eye offset is kept: "large_loader" for "large_loader_2". When the
// game's memory cannot be read, one offset for every machine.
void StereoView::learnMachine(std::string_view name) {
    constexpr std::string_view kAnyMachine = "machine";
    const std::string_view kind = name.empty() ? kAnyMachine : gamedata::machineClass(name);
    if (kind != machineKey_) {
        machineKey_ = kind;
        mirrorSeat_.leave();
        mirrors_.machineChanged();
        mirrorKeeper_.forget();
    }
    onFoot_ = kind == gamedata::kWalkerName;
    seated_ = !name.empty() && !onFoot_;
    hasCab_ = seated_ && kind != kDirtBike;  // a dirt bike has no cab view: the mod has its own (findRider)
}

// Where the driver's eyes were found in this kind of machine before, in the seat's axes.
std::optional<Vector3> StereoView::driverEyes() const {
    const auto found = std::ranges::find(driverEyes_, machineKey_, &DriverEyes::kind);
    return seated_ && found != driverEyes_.end() ? std::optional(found->eyes) : std::nullopt;
}

// Once they have settled in a kind of machine, for the next time in this game.
void StereoView::rememberDriverEyes() {
    const std::optional<Vector3> eyes = seatView_.eyes();
    if (seated_ && eyes && !driverEyes()) {
        driverEyes_.push_back({.kind = machineKey_, .eyes = *eyes});
        log::info("stereo: the driver's eyes in a {} are {:.2f} m above the seat", machineKey_, eyes->y);
    }
}

// Once, a moment after the view is on the player's figure: how much of the figure was left out, which shows whether
// hiding it works in this game.
void StereoView::reportHidden(double now) {
    constexpr double kAfter = 1.0;  // seconds; the figure is first asked from the renderer
    if (!settings_.debug) {
        return;
    }
    const bool onFigure = viewIsFixed_ || walkView_.walker().has_value();
    if (!onFigure) {
        reportHiddenAt_.reset();
        return;
    }
    if (!reportHiddenAt_) {
        reportHiddenAt_ = now + kAfter;
    }
    if (now >= *reportHiddenAt_) {
        reportHiddenAt_ = std::numeric_limits<double>::infinity();
        log::info("stereo: {} of the game's draws of the player's figure left out for both eyes", hiddenDraws_);
    }
}

// Every few seconds while first person finds no walker on foot: what the search saw, to know why.
void StereoView::reportNoWalker(double now) {
    constexpr double kEvery = 10.0;  // seconds
    if (!settings_.debug) {
        return;
    }
    if (now < noWalkerLogAt_) {
        return;
    }
    noWalkerLogAt_ = now + kEvery;
    SDL_Window *window = sdl_.SDL_GetKeyboardFocus();
    const std::optional<ChestOffset> &nearest = walkerSearch_.nearest;
    constexpr double kDegrees = 180.0 / std::numbers::pi;
    const Vector3 &axes = walkerSearch_.unknownAxes;
    log::info("stereo: no walker: keyboard {}, cursor {}, mouse {}; {} figures drawn, {} unknown (axes {:.3f} {:.3f} "
              "{:.3f} long); the nearest to the middle {:.2f} m ahead and {:.2f} m aside, leaning {:.4f} degrees",
              window != nullptr ? "here" : "elsewhere", sdl_.SDL_CursorVisible() ? "shown" : "hidden",
              window != nullptr && sdl_.SDL_GetWindowRelativeMouseMode(window) ? "relative" : "free",
              walkerSearch_.figures, walkerSearch_.unknown, axes.x, axes.y, axes.z, nearest ? nearest->along : 0.0,
              nearest ? nearest->aside : 0.0, walkerSearch_.nearestLean * kDegrees);
    walkerSearch_ = {};
}

// What stands for the player's head in this frame.
GameCamera StereoView::steadyCamera(RenderFunction original, const RenderCall &call) {
    const double now = static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND;
    recenterWithGame(now);
    learnMachine(playerMachine_.read(call.world));
    // The game's own view when its memory tells it; else the camera, which tells it a moment later and with doubt.
    const std::optional<bool> gameShowsCab = playerMachine_.cabView();
    if (!gameShowsCab.value_or(false)) {
        cabShownAt_.reset();
    } else if (!cabShownAt_) {
        cabShownAt_ = now;
    }
    findRider(call, now);
    const bool inMachine = (gameShowsCab ? *gameShowsCab : cabView_.update(*call.camera, now)) && !onFoot_ && !rider_;
    gameCamera_ = poseOf(*call.camera);
    role_ = inMachine ? Role::driver : (rider_ ? Role::rider : Role::walker);
    if (!inMachine) {
        seatMemory_.leave();
    }
    mirrors_.frameStarted();
    mirrorKeeper_.frameStarted();
    moveEyes(now);
    // With the game's own cab camera chosen for the mode played, no seat for the view: it is the game's camera, as
    // behind a machine. The driver is then looked for only for the improved mirrors.
    const std::optional<Pose> seat =
        inMachine && mode().seatCamera ? figureNow(original, call, Role::driver, now) : std::nullopt;
    if (performance_.shown()) {
        seatHeading_ = seat ? std::optional(headingOf(seat->turn)) : std::nullopt;  // how evenly the machine turns
    }
    const GameCamera camera = seatView_.camera(*call.camera, seat, driverEyes(), now);
    rememberDriverEyes();
    if (seatView_.isFixed() != viewIsFixed_) {
        viewIsFixed_ = seatView_.isFixed();
        look_.center();
        softCab_.reset();
        input_.restart();
        log::write(viewIsFixed_ ? "stereo: the view is fixed to the driver's seat"
                                : "stereo: the view follows the game's camera");
    }
    const bool *keys = sdl_.SDL_GetKeyboardState(nullptr);
    const bool mirrorKeys = placeMirrors(original, call, inMachine, seat, now);
    const bool looks = !mirrorKeys && !menu_.isOpen();  // the menu's arrows do not turn the view
    input_.sideArrows(looks && keys[SDL_SCANCODE_LEFT], looks && keys[SDL_SCANCODE_RIGHT]);
    input_.upDownButton(looks && (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_DOWN]));
    leaveInputToWheel(call);
    const GameCamera outside = outsideCamera(original, call, inMachine, now);
    return viewIsFixed_ ? cabCamera(*call.camera, camera, now) : outside;
}

// The improved mirrors' place in the machine and their turns by the keys, each frame. seat: the driver's, when the view
// is fixed to it. Returns whether a mirror's keys are held and turn it: the view then stays (the game does not see
// those keys either, sdl_hooks.cpp); elsewhere they are the game's.
bool StereoView::placeMirrors(RenderFunction original, const RenderCall &call, bool inMachine,
                              const std::optional<Pose> &seat, double now) {
    if (!inMachine) {
        mirrorSeat_.leave();
    } else if (settings_.improvedMirrors) {
        mirrorSeat_.frame(mode().seatCamera ? seat : seatForMirrors(original, call, now), gameCamera_.place);
    }
    const bool turnable =
        stereo::mirrorKeysTurn(settings_.improvedMirrors, mirrorSeat_.known(), !machineKey_.empty(), mirrors_.drawn());
    mirrorKeysTurn_.store(turnable, std::memory_order_relaxed);
    if (settings_.improvedMirrors) {
        readMirrorTurns();
        turnMirrorsByKeys(now);
    }
    return turnable && turnsAMirror(held_);
}

// While the game's action wheel is open, the mouse and the right stick move on it and the game's camera stands still:
// so does the view. The game's memory tells it (src/gamedata/play_screen.h); SDL's cursor does not, it stays hidden.
void StereoView::leaveInputToWheel(const RenderCall &call) {
    const bool open = playScreen_.wheelOpen(call.world, call.stack);
    if (open) {
        input_.still();
    }
    if (open != std::exchange(wheelOpen_, open) && settings_.debug) {
        log::write(open ? "stereo: the game's action wheel is open; the mouse and the stick do not move the view"
                        : "stereo: the game's action wheel is closed; the mouse and the stick look around");
    }
}

// A camera in a cab without the machine's jolts: its turn and its height, each trailing by its time. On the spot but
// for some centimetres up and down, as the cab is close. A few exponentials.
GameCamera StereoView::dampedCab(const GameCamera &camera, const RideTimes &times) {
    const RideMotion shown = softCab_.update(
        {.height = camera.position[1], .heading = camera.yaw, .pitch = camera.pitch, .roll = camera.roll},
        figureSeconds_, times);
    GameCamera damped = camera;
    damped.position[1] = shown.height;
    damped.yaw = static_cast<float>(shown.heading);
    damped.pitch = static_cast<float>(shown.pitch);
    damped.roll = static_cast<float>(shown.roll);
    return damped;
}

GameCamera StereoView::cabCamera(const GameCamera &game, const GameCamera &seat, double now) {
    const Damping damping = firstPersonDamping(mode(), true);
    const GameCamera damped =
        dampedCab(seat, {.height = damping.bump, .heading = damping.turn, .pitch = damping.bump, .roll = damping.bump});
    const GameCamera level = mode().levelHorizon ? withLevelHorizon(damped, true) : damped;
    if (!mode().mouseLook) {
        return level;
    }
    const bool stickLooked = input_.stickLooks();
    look_.setDamping(damping.turn, figureSeconds_);
    look_.update(game, seat, input_, now, turnFrame_);
    if (input_.stickLooks() != stickLooked) {
        log::write(stickLooked ? "stereo: the right stick works the machine" : "stereo: the right stick looks around");
    }
    return look_.turned(level);
}

// The time the player's figure moved for in this frame, seconds: what the game's own turn is made for; flat, by the
// clock.
double StereoView::footSeconds(double now) {
    const double seconds = footAt_ ? now - *footAt_ : 0.0;
    footAt_ = now;
    return turnFrame_ ? turnFrame_->game : seconds;
}

// The player's own turning of the view with the mouse, the stick and the arrow keys in this frame, radians: to the
// side, which the view uses on the dirt bike and the snowmobile only, and up. Taken each frame, also when it is not
// used, so that nothing waits for the next walk or ride. The stick turns by the time the game's own turn is made for,
// so that both are evened out alike. On a bike not in the game's menus, where the same keys and stick choose; on foot
// the game's camera stands still there by itself.
ViewTurn StereoView::playerTurn(float gameYaw, double seconds) {
    const LookInput::Foot foot = input_.takeFoot(seconds);
    if (!isRiding()) {
        footLook_.learn(foot.mouseRight, foot.mouseDown, gameYaw);
    } else {
        footLook_.pause();  // the game's camera may turn with the bike
        if (!inPlay()) {
            return {};
        }
    }
    return {.heading = footLook_.turn(foot.mouseRight, foot.stickRight, seconds),
            .elevation = -footLook_.turn(foot.mouseDown, foot.stickDown, seconds)};
}

// The camera on foot, and for a machine seen from outside. Also gets the player into the cab view, when the view is to
// be from the figure's head all the time.
GameCamera StereoView::outsideCamera(RenderFunction original, const RenderCall &call, bool inMachine, double now) {
    const bool walked = walkView_.walker().has_value();
    // Not from a menu: the main menu has figures too. A menu during the walk changes nothing.
    const bool byWalker = mode().firstPerson && !inMachine && !seated_ && !isRiding();
    const double seconds = footSeconds(now);
    figureSeconds_ = seconds;
    const ViewTurn turn = playerTurn(call.camera->yaw, seconds);
    walkView_.crouch(held_.has(KeyAction::crouch));
    const std::optional<Pose> rider = ridingFigure(seconds);
    const Damping damping = firstPersonDamping(mode(), rider.has_value());
    walkView_.setSmoothing(damping.bump, damping.turn);
    const std::optional<Pose> walker =
        !rider && byWalker && (walked || inPlay()) ? figureNow(original, call, Role::walker, now) : std::nullopt;
    recenterOnBoarding(call.world, viewArrived(inMachine, rider || walker), now);
    const GameCamera eyes =
        rider ? walkView_.ride(*call.camera,
                               {.rider = *rider, .mode = playMode_, .level = mode().levelHorizon, .turn = turn.heading},
                               turn.elevation, turnFrame_, seconds)
              : walkView_.camera(*call.camera, walker, turn.elevation, turnFrame_, seconds);
    const bool walks = walkView_.walker().has_value();
    if (byWalker && !walks) {
        reportNoWalker(now);
    }
    if (walks != walked) {
        noteWalk();
    }
    const bool behindMachine = hasCab_ && !inMachine && !isRiding();
    if (mode().firstPerson &&
        cabEntry_.update(walks, inMachine || behindMachine, viewIsFixed_, playerMachine_.cabView(), now) && inPlay()) {
        if (playerMachine_.showCab(call.world)) {
            log::write("stereo: the player got into a machine; the mod sets the game's cab view");
        }
    }
    if (!onFeet()) {
        walkerMemory_.leave();
    }
    if (walks) {
        chase_.reset();
        return eyes;
    }
    if (inMachine) {
        chase_.reset();
        if (mode().seatCamera) {  // the seat's camera is made of it in cabCamera, or no driver was found yet
            return eyes;
        }
        // The game's own cab camera, on the driver's head: how it looks up and down is the player's.
        const Damping cab = firstPersonDamping(mode(), true);
        return dampedCab(eyes, {.height = cab.bump, .heading = cab.turn, .pitch = cab.turn, .roll = cab.bump});
    }
    softCab_.reset();
    const GameCamera behind = steadyBehind(eyes, seconds);
    return mode().levelHorizon ? withLevelHorizon(behind, false) : behind;
}

// For the log, as the view gets to the player's eyes or leaves them.
void StereoView::noteWalk() const {
    const std::optional<Pose> &walker = walkView_.walker();
    if (!walker) {
        log::write("stereo: no walker");
        return;
    }
    if (walkView_.rides()) {
        log::write("stereo: the view is at the rider's eyes");
        return;
    }
    log::write("stereo: the view is at the walker's eyes");
    const ChestOffset chest = chestOffset(*walker, gameCamera_);
    log::info("stereo: the walker is {:.2f} m ahead of the game's camera and {:.2f} m aside", chest.along, chest.aside);
}

// The game's camera behind the player or their machine, damped. On a monitor the player's settings leave it the game's
// by default, as its interface marks places in the world by it. Some sums a frame. The game's own wherever its record
// does not say the very camera it draws with, as in its menus.
GameCamera StereoView::steadyBehind(const GameCamera &game, double seconds) {
    const bool drives = isRiding() || (gameView_ && gameView_->followed != gamedata::Followed::walker);
    const Damping damping = thirdPersonDamping(mode(), drives);
    if (playMode_ != PlayMode::vr && damping.turn <= 0.0 && damping.bump <= 0.0) {
        chase_.reset();  // the game's own, its tilt as the ground lifts it too
        return game;
    }
    chase_.setSmoothing(damping.bump, damping.turn);
    const bool steadied = chase_.steadies();
    const GameCamera camera = chase_.camera(game, gameView_ ? std::optional(gameView_->chase) : std::nullopt, seconds);
    const bool first = chase_.steadies() && !std::exchange(chaseLogged_, true);  // that the game's record is as known
    if (first || (chase_.steadies() != steadied && settings_.debug)) {
        log::write(steadied ? "stereo: the camera behind the player is the game's"
                            : "stereo: the camera behind the player is steadied");
    }
    return camera;
}

// What the game's camera follows in this frame, whether that is the dirt bike or the snowmobile and, in first person,
// its rider. The game's record says it follows a ride only while the player gets on or off or is thrown, and a machine
// while they ride (its code at 0xe8adb6; product owner's test, 2026-12-27: the view went behind the bike after 2
// seconds), so the game's table of rides tells it. The machine's name does not: the game gives the walker's too while
// the player rides. Two copies of the game's memory of less than a kilobyte, three more on a machine: microseconds.
void StereoView::findRider(const RenderCall &call, double now) {
    constexpr double kLong = 5.0;  // seconds
    const auto damps = [this](bool drives) {
        const Damping damping = thirdPersonDamping(mode(), drives);
        return damping.turn > 0.0 || damping.bump > 0.0;
    };
    const bool needed = playMode_ == PlayMode::vr || mode().firstPerson || damps(false) || damps(true);
    gameView_ = needed ? playerMachine_.viewNow(call.world) : std::nullopt;
    const std::optional<gamedata::ViewNow> view = gameView_;
    ride_ = view && view->followed != gamedata::Followed::walker && drawList_ && rides_
                ? rideOn(call.world, *drawList_, *rides_, view->machine)
                : std::nullopt;
    rider_ = mode().firstPerson && ride_ ? ride_->rider : std::nullopt;
    if (!rider_) {
        riderSoughtAt_.reset();
        rideFall_.reset();
        return;
    }
    if (riderProven_) {
        return;
    }
    const bool first = !riderSoughtAt_;
    const double soughtAt = riderSoughtAt_.value_or(now);
    if (first) {
        riderSoughtAt_ = now;
    } else if (now - soughtAt > kLong && std::isfinite(soughtAt)) {
        riderSoughtAt_ = std::numeric_limits<double>::infinity();
        log::write("stereo: the game draws no figure where its table has the rider; the view stays behind the bike");
    }
}

// Whether the player is on the dirt bike or the snowmobile, or gets on or off it.
bool StereoView::isRiding() const {
    return ride_ || (gameView_ && gameView_->followed == gamedata::Followed::ride);
}

// The rider when the view is from their eyes in this frame: once the game was seen to draw the rider where its table
// says, so in the first frame on the first bike it is not; and not while the bike lies on its side, when the eyes would
// be on the ground. seconds: that the bike moved for.
std::optional<Pose> StereoView::ridingFigure(double seconds) {
    if (!rider_ || !riderProven_ || rideFall_.update(rider_->place, leanOf(*rider_), seconds)) {
        return std::nullopt;
    }
    return rider_;
}

// Whether the view is from the walker's eyes: where the aim and the walk are the head's. A rider steers as the game
// has it.
bool StereoView::onFeet() const {
    return walkView_.walker().has_value() && !walkView_.rides();
}

// What the player's offset of the view is kept under in the settings.
std::string_view StereoView::placeKey() const {
    if (walkView_.rides()) {
        return kDirtBike;
    }
    return walkView_.walker() ? gamedata::kWalkerName : std::string_view(machineKey_);
}

// Where the figure looked for in what is drawn was, or is by the game's table.
std::optional<Pose> StereoView::followedFigure() const {
    switch (role_) {
        case Role::walker:
            return walkView_.walker();
        case Role::rider:
            return rider_;
        case Role::driver:
            break;
    }
    return std::nullopt;
}

// Where the player's own figure is in this frame: in the cab it sits in, or on foot. The game tells it only while it
// draws, when the view is settled already. So its renderer runs once before, from the game's own camera, and in a cab
// straight down at the driver, which leaves out most of the world. What it draws into the scene's images is dropped, as
// both eyes draw over them. That is only until the mod has found where the game keeps the figure.
std::optional<Pose> StereoView::figureNow(RenderFunction original, const RenderCall &call, Role role, double now) {
    if (const std::optional<Pose> figure = readFigure(call, role)) {
        return figure;
    }
    // Behind a machine there is no driver at the camera, and on foot no walker for long times. In the cab view a frame
    // without the seat would move the view, and in the first frames in a cab the view is not at the seat yet: when the
    // first ask came before the game's camera was in the cab, the next one came 0.26 s later, with the view on the
    // game's camera until then (headset test of 2026-12-19, hauler). So every frame then, but only for a moment: the
    // seat came within one or two frames in every machine, and where it is not found an ask in every frame would run
    // the game's renderer a third time in every frame for as long as the player sits there.
    constexpr double kEagerly = 0.5;  // seconds after the game shows its cab view
    const bool justInCab = cabShownAt_ && now - *cabShownAt_ < kEagerly;
    if (now < askAgainAt_ && !(role == Role::driver && (viewIsFixed_ || justInCab))) {
        return std::nullopt;
    }
    return askFigure(original, call, role, now);
}

// The figure from the game's memory, once the mod has found it there: microseconds.
std::optional<Pose> StereoView::readFigure(const RenderCall &call, Role role) {
    FigureMemory &memory = role == Role::driver ? seatMemory_ : walkerMemory_;
    if (drawList_ && figureTable_ && memory.wantsListed()) {
        memory.listed(listedFigure(call.world, *drawList_, *figureTable_));
    }
    return memory.read(gameCamera_, role == Role::walker ? walkView_.walker() : std::nullopt);
}

// The figure from the game's renderer, run once more in this frame.
std::optional<Pose> StereoView::askFigure(RenderFunction original, const RenderCall &call, Role role, double now) {
    FigureMemory &memory = role == Role::driver ? seatMemory_ : walkerMemory_;
    // As the walk begins there is no walker of the frame before, and the game's camera can stand more than the 7 m the
    // walker is looked for within (log of 2026-12-28: 7.05 m): it is then the upright figure drawn where the game's
    // table has the player. A place read wrongly changes nothing: the figure ahead of the camera counts as before.
    std::optional<Pose> last;
    if (role == Role::walker) {
        last = !walkView_.rides() && walkView_.walker() ? walkView_.walker() : memory.listedNow();
    }
    GameCamera from = *call.camera;
    if (role == Role::driver) {
        if (!isCabCamera(from) && !viewIsFixed_) {
            return std::nullopt;  // the cab was left a moment ago
        }
        constexpr float kDown = -1.5f;        // radians
        constexpr float kFovDegrees = 60.0f;  // the driver's legs and the seat are in it
        from.pitch = kDown;
        from.roll = 0.0f;
        from.fovDegrees = kFovDegrees;
    }
    figures_.started(gameCamera_.place, role, gameCamera_, last);
    const double before = timingNow();
    mark(call.commands, GraphicsMark::beforeSeat);
    asking_ = true;
    original(call.renderer, call.commands, call.world, &from, call.time, call.commands);
    asking_ = false;
    mark(call.commands, GraphicsMark::seat);
    timed(FrameTimes::Part::seat, before);
    if (figures_.found()) {
        memory.learn(*figures_.found(), drawList_ ? drawListIn(call.world, *drawList_) : std::nullopt);
    } else {
        constexpr double kAgain = 0.25;  // seconds
        askAgainAt_ = now + kAgain;
        walkerSearch_ = figures_.search();
    }
    return figures_.found();
}

// The seat with the game's own cab camera, for the improved mirrors only: the view does not need it. Read from the
// game's memory in each frame. Until the mod has found it there the renderer is asked, only while a mirror is in sight
// and four times a second at most: the mirrors are placed from the last seat meanwhile, and the eyes' own drawing shows
// the mod which place in the memory is right (checkFigure).
std::optional<Pose> StereoView::seatForMirrors(RenderFunction original, const RenderCall &call, double now) {
    const std::optional<Pose> read = readFigure(call, Role::driver);
    if (read || !mirrors_.drawn() || now < askAgainAt_) {
        return read;
    }
    constexpr double kAgain = 0.25;  // seconds
    askAgainAt_ = now + kAgain;
    return askFigure(original, call, Role::driver, now);
}

// Whether the player's own figure is followed in what the eyes draw.
bool StereoView::watchesFigure() const {
    return viewIsFixed_ || walkView_.walker().has_value() || (rider_ && !riderProven_) ||
           (settings_.improvedMirrors && role_ == Role::driver && mirrorSeat_.known());
}

// Once a picture is drawn: the figure in it shows whether the one read from the memory was right.
void StereoView::checkFigure() {
    if (!figures_.found() || !watchesFigure()) {
        return;
    }
    if (role_ == Role::rider) {
        if (!std::exchange(riderProven_, true)) {
            log::write("stereo: the game draws the rider where its table has it");
        }
    } else {
        (role_ == Role::driver ? seatMemory_ : walkerMemory_).check(*figures_.found());
    }
}

// The cameras the game's renderer draws the eyes with in this frame, as the Eye Drawing setting has them: each from the
// eye's own place (Two Runs), or both from one camera just behind their middle (Same Camera and
// One Run), so that the game works out its shadows, culling and details once for both eyes. None before the first
// recenter. The log says which, as it changes. A few hundred sums a frame.
std::optional<std::array<EyeCamera, 2>> StereoView::eyeCameras(const GameCamera &camera, const xr::EyeViews &views) {
    if (!origin_) {
        return std::nullopt;
    }
    const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
    const std::array<EyeCamera, 2> own{eyeCamera(camera, *origin_, views[0], aspect),
                                       eyeCamera(camera, *origin_, views[1], aspect)};
    const bool paired = settings_.eyeDrawing != EyeDrawing::twoRuns && pairFits(views, aspect);
    if (!paired) {
        if (std::exchange(drawsPaired_, false)) {
            log::write("stereo: each eye is drawn from its own place (Eye Drawing: Two Runs)");
        }
        return own;
    }
    if (settings_.eyeDrawing == EyeDrawing::oneRun && !std::exchange(oneRunLogged_, true)) {
        installRecordHooks();  // once, the first time One Run is drawn: the calls it records
    }
    const EyePair pair = pairCamera(own[0], own[1], aspect);
    constexpr double kMmPerM = 1000.0;
    if (!std::exchange(drawsPaired_, true)) {
        log::info("stereo: both eyes are drawn from one camera {:.0f} mm behind their middle, {:.0f} degrees upright "
                  "(Eye Drawing: Same Camera or One Run)",
                  pair.pulledBackM * kMmPerM, pair.camera.fovDegrees);
    }
    return pair.eyes;
}

// Whether both eyes of this headset can be drawn from one camera: asked once for each connection, as its displays do
// not change. Past the widest view the game can draw, things would be missing at the edges of an eye: such a headset
// gets Two Runs, whatever the setting.
bool StereoView::pairFits(const xr::EyeViews &views, double aspect) {
    if (!oneCameraCovers_) {
        oneCameraCovers_ = oneCameraCovers(views[0], views[1], aspect);
        if (!*oneCameraCovers_) {
            log::write("stereo: this headset's eyes are too wide or too far turned apart for one camera: each is drawn "
                       "from its own place, as with Eye Drawing: Two Runs");
        }
    }
    return *oneCameraCovers_;
}

// The game's renderer, run once for a picture of the mod's: with the shadows as the mod wants them. In VR the sharp
// ones are all around the player: as the game has them they are ahead of where its camera looks, and followed the head
// over the world (src/common/shadow_fit.h). At no cost; with Sharper Shadows the sharp map holds four times the ground,
// and what stands on it is drawn into four times the texels.
void StereoView::runRenderer(RenderFunction original, const RenderCall &call, const GameCamera &camera,
                             std::span<const Vector3> mirrorEyes) {
    const bool twice = shadows_.runStarts(mode().sharperShadows);
    gamedata::wantShadows({.aroundPlayer = !flatPicture_, .twice = twice});
    if (twice) {
        redirectShadows(shadows_);
    }
    if (settings_.improvedMirrors) {
        mirrorTurns_.cameraFromSeat = placeOf(camera) - mirrorSeat_.eyes();
        mirrors_.runStarts(mirrorTurns_, mirrorEyes);
        gamedata::placeMirrorsBy(&mirrors_);
        const bool forBoth = replay_.playsMirrors();
        mirrorKeeper_.runStarts({.first = eyeIndex_, .other = forBoth ? std::optional(pairOther_.index) : std::nullopt},
                                {.width = sceneImage_.width, .height = sceneImage_.height}, replay_.mirrorTwins());
        gamedata::drawMirrorsBy(&mirrorKeeper_);
    }
    original(call.renderer, call.commands, call.world, &camera, call.time, call.commands);
    gamedata::placeMirrorsBy(nullptr);
    gamedata::drawMirrorsBy(nullptr);
    mirrors_.runEnds();
    if (twice) {
        endShadowRedirect();
    }
    gamedata::wantShadows({});
    shadows_.runEnds();
}

// One call of the game's renderer for a picture: an eye's, or the flat game's (flatPicture_). The post-processing goes
// into the same commands as the scene: in others, it would run after both eyes, on the last one's picture.
bool StereoView::drawPicture(RenderFunction original, const RenderCall &call, const EyeCamera &eye, std::size_t index) {
    EyeCamera shaded = eye;
    if (shift_) {
        shaded.view = shifted(eye.view, *shift_, sceneImage_.width, sceneImage_.height);
    }
    figures_.started(placeOf(eye.camera), role_, gameCamera_, followedFigure());
    target_ = nullptr;
    sceneDepth_ = nullptr;
    eyeDepth_.reset();
    replacement_.reset();
    pictureScale_ = flatPicture_ ? 1.0 : pictureScale(*call.camera, eye.view);
    replacements_ = 0;
    // The eye drawn first goes straight into the mod's texture, which is given to SDL wherever the game names its
    // final image while it draws this eye: no copy out of that image, which the other eye is drawn into next. Which
    // image that is shows only after the eye, so it is taken to be the one of the eye before, and checked afterwards.
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const SDL_GPUTexture *const expected = index != last ? finalImage_.load() : nullptr;
    if (expected != nullptr) {
        redirectImage(expected, eyeTextures_.at(index));
    }
    eye_ = &eye;
    shadedEye_ = &shaded;
    eyeIndex_ = index;
    if (settings_.debug && !shadowWatch_.at(index).complete()) {
        shadowWatch_.at(index).start(
            {.flat = flatPicture_,
             .fovDegrees = eye.camera.fovDegrees,
             .aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U),
             .farM = eye.camera.farM});
    }
    mark(call.commands, index == last ? GraphicsMark::beforeLastEye : GraphicsMark::beforeFirstEye);
    if (settings_.debug) {
        census_.runStarts({.width = sceneImage_.width, .height = sceneImage_.height});
    }
    runRenderer(original, call, eye.camera);
    census_.runEnds(flatPicture_ ? std::string_view("the flat picture")
                    : index == 0 ? "the left eye"
                                 : "the right eye");
    mark(call.commands, index == last ? GraphicsMark::lastEye : GraphicsMark::firstEye);
    eye_ = nullptr;
    shadedEye_ = nullptr;
    shadowWatch_.at(index).stop();
    endImageRedirect();
    if (!described_) {
        const std::string name = flatPicture_ ? std::string("the flat picture") : std::format("eye {}", index);
        log::info(
            "stereo: {}: {} matrices replaced, outlines in pixels (whole, times the line's strength): the ink {:.0f} "
            "x {:.2f}, the white edge {:.0f} x {:.2f}, the coloured highlights {:.0f} x {:.2f} (the game's {:.2f}), "
            "the outline pass's picture {:.0f} x {:.0f}, the eye's {} x {}",
            name, replacements_, outlineWidths_.ink.pixels, outlineWidths_.ink.strength, outlineWidths_.white.pixels,
            outlineWidths_.white.strength, outlineWidths_.colour.pixels, outlineWidths_.colour.strength,
            gameOutlineWidth_, outlinePicture_[0], outlinePicture_[1], eyeTextureInfo_.width, eyeTextureInfo_.height);
        log::info("stereo: {}: the game's camera sees {:.0f} degrees upright, the one it draws the eye with {:.0f}, "
                  "from {} m to {} m",
                  name, call.camera->fovDegrees, eye.camera.fovDegrees, eye.camera.nearM, eye.camera.farM);
    }
    if (flatPicture_) {
        return keepFlat(static_cast<SDL_GPUCommandBuffer *>(call.commands), index, eye);
    }
    return keepEye(static_cast<SDL_GPUCommandBuffer *>(call.commands), index, expected, eye);
}

// The flat picture, once drawn: smoothed with SMAA in the game's commands, which the window then shows; its depth kept
// for TAA, DLAA and DLSS, which smooth it once the game's commands are on their way, for the window of the next frame
// (smoothFlat). Only from the game's image, which the smoothing reads where it can be sampled, as the game's own is.
bool StereoView::keepFlat(SDL_GPUCommandBuffer *commands, std::size_t index, const EyeCamera &eye) {
    if (target_ == nullptr) {
        return false;
    }
    eyeImage_ = target_;
    if ((textureInfo(target_).usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) == 0) {
        if ((smooths() || shift_) && !std::exchange(flatUnreadLogged_, true)) {
            log::write("flat: the game's picture cannot be read by the smoothing; it is shown as drawn");
        }
        if (shift_) {
            frameSmoothing_.missed();
        }
        return true;
    }
    flatImage_ = textureResource(target_);
    const double before = timingNow();
    smoothEye(commands, index);
    keepForFrames(commands, index, eye);
    timed(FrameTimes::Part::eyePasses, before);
    return true;
}

// Once the game's commands with the flat picture are on their way: with TAA, DLAA or DLSS, the picture smoothed into a
// texture of the mod, which the window shows in the next frame.
void StereoView::smoothFlat() {
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const double before = timingNow();
    if (ID3D12Resource *smoothed = nullptr; shift_ && flatImage_) {
        frameSmoothing_.smoothOne(last, flatImage_.Get(), smoothed, headset_.marks());
    }
    timed(FrameTimes::Part::smoothing, before);
    flatImage_.Reset();
}

// The size of the flat picture in the window, as the game asks for it; the scene's image until it asks.
PictureSize StereoView::flatShown() const {
    return flatShown_.value_or(PictureSize{.width = sceneImage_.width, .height = sceneImage_.height});
}

// Flat, the scene at the size the game asks for; with DLSS fewer pixels, which DLSS enlarges to it.
SceneSize StereoView::flatSceneSize(const SceneSize &wanted) {
    const PictureSize shown{.width = wanted.width, .height = wanted.height};
    flatShown_ = shown;
    const Smoothing chosen = settings_.modes[PlayMode::desktop].smoothing;  // the desktop's, as for sceneSize
    if (!enlarges(chosen) || !smoothsOverFrames(chosen)) {
        return wanted;
    }
    const PictureSize drawn = frameSmoothing_.drawnSize(frameModeOf(chosen), shown);
    return {.width = drawn.width, .height = drawn.height, .scale = 1.0f};
}

// Flat, the copy of the whole picture into the window: of the smoothed picture where there is one, whole.
bool StereoView::flatWindowBlit(SDL_GPUBlitInfo &info) const {
    if (!flatFrame_ || smoothedWindow_ == nullptr || info.source.texture == nullptr ||
        info.source.texture != eyeImage_) {
        return false;
    }
    const SDL_GPUTextureCreateInfo &picture = textureInfo(info.source.texture);
    if (info.source.x != 0 || info.source.y != 0 || info.source.w != picture.width || info.source.h != picture.height) {
        return false;
    }
    const SDL_GPUTextureCreateInfo &shown = textureInfo(smoothedWindow_);
    info.source.texture = smoothedWindow_;
    info.source.w = shown.width;
    info.source.h = shown.height;
    return true;
}

// Once an eye is drawn, in the game's commands: its picture kept, then smoothed with SMAA, then its depth kept for
// DLSS, as the settings have it. With the debug setting each has a mark of time after it, also when it did nothing.
bool StereoView::keepEye(SDL_GPUCommandBuffer *commands, std::size_t index, const SDL_GPUTexture *drawnInto,
                         const EyeCamera &eye) {
    const bool isLast = index == (settings_.rightEyeDominant ? std::size_t{1} : std::size_t{0});
    const auto ofEye = [isLast](GraphicsMark ofFirst) {
        return isLast ? ofLastEye(ofFirst) : ofFirst;
    };
    const double before = timingNow();
    const bool kept = keepImage(commands, index, drawnInto);
    mark(commands, ofEye(GraphicsMark::firstEyeCopied));
    if (kept) {
        smoothEye(commands, index);
        mark(commands, ofEye(GraphicsMark::firstEyeSmoothed));
        keepForFrames(commands, index, eye);
        mark(commands, ofEye(GraphicsMark::firstEyeDepth));
    }
    timed(FrameTimes::Part::eyePasses, before);
    return kept;
}

// With TAA, DLAA or DLSS, once an eye's picture is kept: its depth image is kept too, in the game's commands, with
// how the eye was drawn (src/stereo/frame_smoothing.cpp); both eyes are smoothed once the game has sent its commands.
// The game's window shows the dominant eye's smoothed picture of the frame before: it is drawn before this frame's is
// made.
void StereoView::keepForFrames(SDL_GPUCommandBuffer *commands, std::size_t index, const EyeCamera &eye) {
    if (!shift_) {
        return;
    }
    if (sceneDepth_ == nullptr || !eyeDepth_) {
        frameSmoothing_.missed();  // the game drew this eye without a depth image of the picture's size, or a view
        return;
    }
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    if (frameSmoothing_.keep(commands, index, sceneDepth_, textureInfo(target_), drawnNow(eye))) {
        (index == last ? smoothedWindow_ : otherWindow_) = frameSmoothing_.shown(index);
    }
}

// What a smoothing over frames is told of a picture just drawn from this camera, whose depth range is known.
DrawnEye StereoView::drawnNow(const EyeCamera &eye) const {
    constexpr int kFixed = 1;
    constexpr int kWalks = 2;
    constexpr int kRides = 4;
    constexpr double kBikeReachM = 1.1;  // its handlebars, and not the ground 1.3 m below the eyes
    const bool rides = walkView_.rides();
    return {.frame = {.place = eyePlace(eye),
                      .worldFromEye = eye.worldFromEye,
                      .view = eye.view,
                      .depth = eyeDepth_.value_or(DepthRange{})},
            .carried = viewIsFixed_ ? seatView_.seat() : (rides ? walkView_.walker() : std::nullopt),
            .reachM = rides ? kBikeReachM : kCabReachM,
            .view = (viewIsFixed_ ? kFixed : 0) + (walkView_.walker() ? kWalks : 0) + (rides ? kRides : 0),
            .time = static_cast<double>(sdl_.SDL_GetTicksNS()) / SDL_NS_PER_SECOND};
}

// With the smoothing setting, once an eye's picture is kept: the picture again with its edges smoothed, in a texture of
// the mod (src/stereo/edge_smoothing.cpp), which the headset then
// takes in the place of where keepImage() left the eye, and which the game's window shows for the dominant eye. When
// that fails, the eye is shown as it was kept.
void StereoView::smoothEye(SDL_GPUCommandBuffer *commands, std::size_t index) {
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const bool inGameImage = index == last && (textureInfo(target_).usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) != 0;
    SDL_GPUTexture *const source = inGameImage ? target_ : eyeTextures_.at(index);
    if (!smooths() || source == nullptr) {
        return;
    }
    SDL_GPUTexture *const smoothed = smoothing_.smooth(commands, source, index);
    smoothedImages_.at(index) = smoothed != nullptr ? textureResource(smoothed) : nullptr;
    (index == last ? smoothedWindow_ : otherWindow_) = smoothed;
}

// drawnInto: the game's image the mod's texture of this eye was given to SDL for while the eye was drawn; nullptr:
// none.
bool StereoView::keepImage(SDL_GPUCommandBuffer *commands, std::size_t index, const SDL_GPUTexture *drawnInto) {
    if (target_ == nullptr) {
        return false;
    }
    // The eye is in the mod's texture when the game's final image was the expected one, and the game has not released
    // it meanwhile. Else the game drew the eye into another image, which was left alone and has all of it: it is
    // copied from there, as without the redirect. What the game drew into the expected image went into the mod's
    // texture, which the copy then replaces whole, and the game's image has what it had: the other eye's renderer
    // call, the same one, draws it anew before anything reads it.
    const bool drawn = drawnInto != nullptr && target_ == drawnInto && finalImage_.load() == drawnInto;
    if (!prepareEyeTextures(textureInfo(target_))) {
        return false;
    }
    eyeImage_ = target_;
    finalImage_ = canStandIn(textureInfo(target_)) ? target_ : nullptr;
    // The eye drawn last stays in the game's image, which the game draws nothing more into before the headset takes it
    // (0 passes in a frame, counted with the debug setting): no copy of its own, one full-size copy less in each frame.
    // Only when SDL leaves that image in the state the headset's copy expects, as for a texture that can be sampled.
    // The image's Direct3D resource is held from here: the game may release its texture before the frame goes to the
    // headset, as when it leaves a site for the main menu (a crash, 2026-12-20).
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const bool sampled = (textureInfo(target_).usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) != 0;
    if (index == last) {
        hiddenArea_.blacken(commands, target_, index);  // for the monitor: the headset never shows it
        mark(commands, GraphicsMark::lastEyeBlack);
        lastEyeImage_ = textureResource(sampled ? target_ : eyeTextures_.at(index));
        if (sampled) {
            return true;
        }
    } else {
        noteFirstEye(drawn);
    }
    if (index == last || !drawn) {
        SDL_GPUCopyPass *pass = sdl_.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTextureLocation from{.texture = target_, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
        const SDL_GPUTextureLocation into{
            .texture = eyeTextures_.at(index), .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
        sdl_.SDL_CopyGPUTextureToTexture(pass, &from, &into, eyeTextureInfo_.width, eyeTextureInfo_.height, 1, false);
        sdl_.SDL_EndGPUCopyPass(pass);
    }
    if (index != last && settings_.monitorView == MonitorView::both) {
        hiddenArea_.blacken(commands, eyeTextures_.at(index), index);  // for the monitor, as the dominant eye's
    }
    return true;
}

// In the log: where the eye drawn first comes from, when that changes. Only the first times: a game that changed its
// final image all the time would fill the log.
void StereoView::noteFirstEye(bool drawn) {
    constexpr std::size_t kMostNotes = 20;
    scan_.eyeCopies += drawn ? 0 : 1;
    if (firstEyeDrawn_ == drawn || firstEyeNotes_ >= kMostNotes) {
        return;
    }
    firstEyeDrawn_ = drawn;
    firstEyeNotes_++;
    log::write(drawn ? "stereo: the eye drawn first is drawn into the mod's own image"
                     : "stereo: the eye drawn first is copied from the game's image");
}

bool StereoView::prepareEyeTextures(const SDL_GPUTextureCreateInfo &like) {
    const SDL_GPUTextureCreateInfo wanted = eyeTextureLike(like);
    if (eyeTextures_[0] != nullptr && isSameTexture(wanted, eyeTextureInfo_)) {
        return true;
    }
    releaseEyeTextures();
    eyeTextureInfo_ = wanted;
    for (SDL_GPUTexture *&texture : eyeTextures_) {
        texture = sdl_.SDL_CreateGPUTexture(device_, &eyeTextureInfo_);
    }
    if (eyeTextures_[0] == nullptr || eyeTextures_[1] == nullptr) {
        log::info("stereo: no textures of {} x {} for the eyes", like.width, like.height);
        releaseEyeTextures();
        return false;
    }
    log::info("stereo: {} x {} pixels per eye", like.width, like.height);
    return true;
}

void StereoView::releaseEyeTextures() {
    finalImage_ = nullptr;  // nothing can stand in for it now
    lastEyeImage_.Reset();
    for (SDL_GPUTexture *&texture : eyeTextures_) {
        if (texture != nullptr) {
            replay_.forget(texture);  // it may stand for the other eye's final image in One Run
            sdl_.SDL_ReleaseGPUTexture(device_, texture);
            texture = nullptr;
        }
    }
}

void StereoView::followRenderers(void *renderer) {
    if (target_ != nullptr && area(textureInfo(target_)) > area(largestImage_)) {
        largestRenderer_ = renderer;
        largestImage_ = textureInfo(target_);
    }
}

}  // namespace dtvr::stereo
