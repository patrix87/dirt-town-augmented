// stereo_view.h - the game in the headset: has the game's renderer draw the scene once for each eye, and shows both,
// with the interface in front.
// Everything runs on the game's render thread, from the game's own SDL calls (src/mod/sdl_hooks.cpp).
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <fstream>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include <d3d12.h>
#include <wrl/client.h>
#include "advice/play_watch.h"
#include "common/even_turn.h"
#include "common/frame_pace.h"
#include "common/frame_times.h"
#include "common/graphics_parts.h"
#include "common/live_settings.h"
#include "common/mod_input.h"
#include "common/performance_stats.h"
#include "common/ride_fall.h"
#include "common/settings.h"
#include "common/soft_ride.h"
#include "common/turn_evenness.h"
#include "gamedata/play_screen.h"
#include "gamedata/player_machine.h"
#include "gamedata/view_record.h"
#include "menu/menu.h"
#include "menu/performance_view.h"
#include "mod/controllers.h"
#include "mod/frame_limiter.h"
#include "mod/graphics_loss.h"
#include "mod/hook_clock.h"
#include "mod/hotkey.h"
#include "mod/sdl_table.h"
#include "stereo/boarding.h"
#include "stereo/figure_finder.h"
#include "stereo/cab_entry.h"
#include "stereo/chase_view.h"
#include "stereo/edge_smoothing.h"
#include "stereo/eye_camera.h"
#include "stereo/eye_mover.h"
#include "stereo/foot_look.h"
#include "stereo/frame_smoothing.h"
#include "stereo/game_camera.h"
#include "stereo/hidden_area.h"
#include "stereo/look_around.h"
#include "stereo/look_input.h"
#include "stereo/mirror_crop.h"
#include "stereo/mirror_keeper.h"
#include "stereo/mirror_pictures.h"
#include "stereo/mirror_seat.h"
#include "stereo/mirror_turn.h"
#include "stereo/outline_choices.h"
#include "stereo/outline_tags.h"
#include "stereo/pass_replay.h"
#include "stereo/picture_maker.h"
#include "stereo/renderer_finder.h"
#include "stereo/run_census.h"
#include "stereo/resize_finder.h"
#include "stereo/figure_memory.h"
#include "stereo/seat_view.h"
#include "stereo/shadow_atlas.h"
#include "stereo/shadow_probe.h"
#include "stereo/sized_images.h"
#include "stereo/steady_camera.h"
#include "stereo/walk_view.h"
#include "common/texts.h"
#include "ui/key_message.h"
#include "ui/window_message.h"
#include "ui/interface_mirror.h"
#include "xr/headset.h"
#include "xr/headset_link.h"

namespace dtvr::stereo {

// The game's scene renderer. The last argument is a second command buffer for the post-processing.
using RenderFunction = void (*)(void *renderer, void *commands, void *world, const GameCamera *camera, float time,
                                void *postCommands);

// The game's function that sets the size its scene is drawn at: each side times the scale.
using ResizeFunction = void (*)(void *renderer, std::uint32_t width, std::uint32_t height, float scale);

struct SceneSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    float scale = 1.0f;
};

// The arguments of one call of the renderer.
struct RenderCall {
    void *renderer = nullptr;
    void *commands = nullptr;
    void *world = nullptr;
    const GameCamera *camera = nullptr;
    float time = 0.0f;
    void *postCommands = nullptr;
    const void *stack = nullptr;  // where the call's return address is on the game's stack
};

class StereoView {
  public:
    // The interface is shown in the headset with the scene. loss: told how the game is played, for its line in the log.
    StereoView(ui::InterfaceMirror &mirror, GraphicsLoss &loss) : interface_(mirror), graphicsLoss_(loss) {}

    // The mod's work on the game's frames, with the headset or flat: with flat (the launcher's "Play on Desktop"), or
    // while no headset is connected, the game is played flat with the mod's choices. Whether it works: always.
    bool start(SDL_GPUDevice *device, ID3D12CommandQueue *queue, const SdlTable &sdl, const Settings &settings,
               bool flat);

    // Whether a headset is connected, though it may be off.
    bool hasHeadset() const {
        return headset_.connected();
    }

    void stop();

    // How the game is played in this frame: in VR while the headset shows it. On the render thread.
    PlayMode playMode() const {
        return playMode_;
    }

    // The settings the player wants now: those the mod runs with, and those it takes at the next start
    // (src/common/live_settings.h). What the file gets.
    const Settings &wanted() const {
        return wanted_;
    }

    // The player changed settings in play: what a running game can take applies from the next frame on, the rest at
    // the next start. Between frames, on the render thread.
    void applySettings(const Settings &wanted);

    // The mod's keys as the player has them now, for the keyboard's readers. From any thread.
    ModKeys modKeys() const {
        const std::scoped_lock lock(keysLock_);
        return sharedKeys_;
    }

    // The player looks around: the mouse has moved, or the game has read the right stick, -1 to 1.
    // Whether the mirrors' keys turn mirrors now, so that the game must not see them. From any thread.
    bool mirrorKeysTurn() const {
        return mirrorKeysTurn_.load(std::memory_order_relaxed);
    }

    LookInput &lookInput() {
        return input_;
    }

    // The player's controllers, for the hooks on the game's readings of them: on the render thread, but that a joystick
    // came or went.
    Controllers &controllers() {
        return controllers_;
    }

    // The game asks for its next window image, with the command buffer that will show it.
    void windowRequested(SDL_GPUCommandBuffer *commands);

    // How long the game waited for that image, milliseconds.
    void windowWaited(double time) {
        waited(FrameTimes::Part::window, time);
    }

    // The game got the image of its window, of so many pixels, to be drawn by these commands; image nullptr: none.
    void windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image, Uint32 width,
                        Uint32 height) {
        windowImage_ = image;
        windowMessage_.windowAcquired(commands, window, image, width, height);
        if (menu_.isOpen()) {
            menu_.windowAcquired(commands, window, image, width, height);
        }
        if (performance_.shown()) {
            performance_.windowAcquired(commands, window, image, width, height);
        }
    }

    // Whether the mod's settings menu is open: the game's input hooks hide the player's input from the game then. From
    // any thread: one atomic load.
    bool menuOpen() const {
        return menu_.isOpen();
    }

    // An event the game polls while the menu is open: given to the menu. Whether the game must not see it.
    bool menuTakes(const SDL_Event &event) {
        return menu_.takes(event);
    }

    // With the debug setting: how long the game waited for the graphics card to end commands of its own
    // (SDL_WaitForGPUFences), milliseconds. For the table of frames, where it stays in the times it fell in.
    void fencesWaited(double time) {
        if (measuring_) {
            times_.addFenceWait(time);
        }
    }

    // The game is about to submit commands.
    void submitting(SDL_GPUCommandBuffer *commands);

    // The game has submitted a command buffer.
    void submitted(SDL_GPUCommandBuffer *commands);

    // The game begins drawing into a texture, with these commands.
    void passStarted(SDL_GPUCommandBuffer *commands, const SDL_GPUColorTargetInfo *targets, Uint32 count,
                     const SDL_GPUDepthStencilTargetInfo *depth);

    // The game has ended a pass: in One Run, a pass of the eye is played again for the other eye now.
    void passEnded() {
        if (replay_.running()) {
            const double before = timingNow();
            replay_.passEnded(replayEye_);
            timed(FrameTimes::Part::replay, before);
        }
    }

    // While One Run draws both eyes from one run of the renderer: what follows the game's calls in it, to play the
    // eye's passes again (src/stereo/pass_replay.h); else nullptr.
    PassReplay *replay() {
        return replay_.running() ? &replay_ : nullptr;
    }

    // The game has begun that pass.
    void passBegun(SDL_GPURenderPass *pass, const SDL_GPUColorTargetInfo *targets, Uint32 count,
                   const SDL_GPUDepthStencilTargetInfo *depth);

    // What the game's copy of a picture into its window is.
    enum class WindowCopy : std::uint8_t {
        other,  // not the eyes' picture: copied as the game asks
        eye,    // the eyes' picture, copied in these terms
        none,   // the eyes' picture, which the monitor does not show: not copied at all
    };

    // The game copies its picture into its window, in these terms: with the headset worn, the dominant eye's picture
    // is cut to the window's shape, instead of stretched to it; or, as the player chose, all of it, both eyes side by
    // side (the other eye copied here first, in commands) or nothing: then the window is cleared to black as its
    // commands go, over the game's interface too (submitting).
    WindowCopy windowBlit(SDL_GPUCommandBuffer *commands, SDL_GPUBlitInfo &info);

    // While measuring: a mark of time in commands the game records, for the graphics card's time of each part of a
    // frame (src/common/graphics_parts.h). Else nothing.
    void mark(void *commands, GraphicsMark which);

    // The game releases a texture. On any thread.
    void textureReleased(const SDL_GPUTexture *texture) {
        replay_.textureReleased(texture);
        streamer_.images.textureReleased(texture);
        shadows_.textureReleased(texture);
        finalImage_.compare_exchange_strong(texture, nullptr);
    }

    // The game creates a pipeline. Any thread, also without a headset.
    void pipelineCreated(const SDL_GPUGraphicsPipelineCreateInfo &info) {
        hiddenArea_.pipelineCreated(info);
    }

    // The game made its outline shader. own: it got the mod's copy, which reads the player's choices for each type
    // of outline where the mod writes them. Any thread.
    void outlineShaderMade(bool own) {
        ownOutlineShader_.store(own, std::memory_order_relaxed);
    }

    // The game made a pipeline that writes a machine's normals scaled by the blend constant, for the black ink on
    // machines at a width of its own (src/stereo/outline_tags.h). Any thread.
    void machinesTagged() {
        machinesTagged_.store(true, std::memory_order_relaxed);
    }

    // The game begins to give the shaders another object's constants.
    void objectStarts() {
        figures_.objectStarts();
    }

    // The game gives shader constants: what to give the shaders instead, valid until the next call.
    // forPixels: they are for a pixel shader.
    std::span<const std::byte> constants(std::span<const std::byte> data, bool forPixels);

    // The same for a compute shader. In One Run the game's own: its compute shaders leave out the clods of dirt that
    // are not in view, once for both eyes, and only the camera between the eyes sees all that both see.
    std::span<const std::byte> computeConstants(std::span<const std::byte> data);

    // With the debug setting, the census of the renderer's run now (src/stereo/run_census.h), while it counts; else
    // nullptr.
    RunCensus *census() {
        return census_.counting() ? &census_ : nullptr;
    }

    // The game draws now. Whether to leave it out.
    bool drawCall() {
        const HookTime time(hookClock(), inRenderer() ? Hook::draws : Hook::outside);
        return leavesOutDrawing();
    }

  private:
    // Whether the game's drawing is to be left out now.
    bool leavesOutDrawing() {
        if (!scenePass_) {
            return false;
        }
        const bool player = !asking_ && drawsPlayer();
        hiddenDraws_ += player ? 1 : 0;
        return asking_ || player;
    }

  public:
    // The game calls its renderer, from this address.
    void render(RenderFunction original, const RenderCall &call, const void *from);

    // The size to draw at instead of the game's: the headset's, for the scene, while it is worn; smaller with DLSS,
    // which then enlarges each eye's picture to that size.
    SceneSize sceneSize(const void *renderer, const SceneSize &wanted);

    // What is added to the mip bias of the samplers the game makes for its textures: below 0 when the game started
    // with DLSS and draws fewer pixels than are shown, so that the textures keep the detail of the picture shown; 0
    // otherwise. Set at start(), before the game makes a sampler. Any thread.
    float textureBias() const {
        return textureBias_.load();
    }

  private:
    // Whether the game's renderer runs now, for an eye or to tell where the seat is.
    bool inRenderer() const {
        return eye_ != nullptr || asking_;
    }

    // What counts the time of the mod's hooks on the game's calls, while measuring; else nullptr.
    HookClock *hookClock() {
        return measuring_ ? &hookClock_ : nullptr;
    }

    Picture drawnPicture() const;  // whose picture the game draws now
    std::span<const std::byte> replaceConstants(std::span<const std::byte> data, bool forPixels);
    const xr::EyeViews *beginFrame();
    void startClockFrame();
    void waitAtEnd();
    bool drawsPlayer() const;
    void endFrame();
    void handleKeys(const xr::EyeViews *views);
    void followChangeView(double now);
    void recenterWithGame(double now);
    void recenter(const xr::EyeViews *views);
    std::optional<std::int32_t> playerPlace() const;
    bool viewArrived(bool inMachine, bool atEyes) const;
    void recenterOnBoarding(const void *world, bool arrived, double now);
    void writeOutlines(std::span<float> copy, double scale);

    // How a block of constants is made an eye's.
    struct EyeBlock {
        const ViewReplacement *replacement = nullptr;  // none: the game's view is left
        Picture picture = Picture::camera;
        double pictureScale = 1.0;
        bool counted = true;                // in the count of matrices replaced and the scan, with the debug setting
        const EyeCamera *camera = nullptr;  // the eye, for the mirrors' pictures
    };

    std::span<const std::byte> eyeBlock(std::span<const std::byte> data, bool forPixels, const EyeBlock &eye);
    bool playsOneRun();
    std::array<bool, 2> drawPair(RenderFunction original, const RenderCall &call, const std::array<EyeCamera, 2> &eyes);
    bool keepPair(const RenderCall &call, const std::array<EyeCamera, 2> &eyes, std::array<bool, 2> &drawn);
    void describePair();
    bool keepReplayed(SDL_GPUCommandBuffer *commands, std::size_t index, SDL_GPUTexture *picture, SDL_GPUTexture *depth,
                      const EyeCamera &eye);
    std::span<const std::byte> otherConstants(std::span<const std::byte> given, bool forPixels);
    void otherPassBegun(SDL_GPURenderPass *pass, std::span<const SDL_GPUColorTargetInfo> targets,
                        const SDL_GPUDepthStencilTargetInfo *depth);

    // The other eye, for the replay of the eye's passes in One Run.
    class ReplayEye final : public OtherEye {
      public:
        explicit ReplayEye(StereoView &view) : view_(view) {}

        ~ReplayEye() = default;
        ReplayEye(const ReplayEye &) = delete;
        ReplayEye &operator=(const ReplayEye &) = delete;
        ReplayEye(ReplayEye &&) = delete;
        ReplayEye &operator=(ReplayEye &&) = delete;

        bool mirrorDiffers() const override {
            return view_.mirrors_.changes();
        }

        std::span<const std::byte> constants(std::span<const std::byte> given, bool forPixels) override {
            return view_.otherConstants(given, forPixels);
        }

        SDL_GPUTexture *shared(SDL_GPUTexture *texture) override {
            return view_.shadows_.read(texture);
        }

        void passBegun(SDL_GPURenderPass *pass, std::span<const SDL_GPUColorTargetInfo> targets,
                       const SDL_GPUDepthStencilTargetInfo *depth) override {
            view_.otherPassBegun(pass, targets, depth);
        }

      private:
        StereoView &view_;
    };

    void startReplacement(const std::optional<ViewMatrices> &view);
    bool keepFlat(SDL_GPUCommandBuffer *commands, std::size_t index, const EyeCamera &eye);
    void smoothFlat();
    bool flatWindowBlit(SDL_GPUBlitInfo &info) const;
    SceneSize flatSceneSize(const SceneSize &wanted);
    PictureSize flatShown() const;
    void renderFlat(RenderFunction original, const RenderCall &call);
    void drawStreamer(RenderFunction original, const RenderCall &call, const xr::EyeViews &views);
    void hearFromHead(const std::array<EyeCamera, 2> &eyes) const;
    Smoothing streamerSmoothing();
    void keepStreamer(SDL_GPUCommandBuffer *commands, const EyeCamera &eye);
    void smoothStreamer(SDL_GPUCommandBuffer *commands, const EyeCamera &eye);
    void mixStreamer();
    void releaseStreamer();
    bool blitStreamer(SDL_GPUBlitInfo &info);
    void aimFlat(const RenderCall &call, const GameCamera &steady);
    bool drawPicture(RenderFunction original, const RenderCall &call, const EyeCamera &eye, std::size_t index);
    GameCamera steadyCamera(RenderFunction original, const RenderCall &call);
    bool placeMirrors(RenderFunction original, const RenderCall &call, bool inMachine, const std::optional<Pose> &seat,
                      double now);
    void leaveInputToWheel(const RenderCall &call);
    void learnMachine(std::string_view name);
    std::optional<Vector3> driverEyes() const;
    void rememberDriverEyes();
    GameCamera dampedCab(const GameCamera &camera, const RideTimes &times);
    GameCamera cabCamera(const GameCamera &game, const GameCamera &seat, double now);
    GameCamera outsideCamera(RenderFunction original, const RenderCall &call, bool inMachine, double now);
    std::optional<Pose> figureNow(RenderFunction original, const RenderCall &call, Role role, double now);
    std::optional<Pose> readFigure(const RenderCall &call, Role role);
    std::optional<Pose> askFigure(RenderFunction original, const RenderCall &call, Role role, double now);
    std::optional<Pose> seatForMirrors(RenderFunction original, const RenderCall &call, double now);
    void findRider(const RenderCall &call, double now);
    std::optional<Pose> ridingFigure(double seconds);
    void noteWalk() const;
    bool isRiding() const;
    bool onFeet() const;
    GameCamera steadyBehind(const GameCamera &game, double seconds);
    std::string_view placeKey() const;
    std::optional<Pose> followedFigure() const;
    bool watchesFigure() const;
    void checkFigure();
    std::optional<std::array<EyeCamera, 2>> eyeCameras(const GameCamera &camera, const xr::EyeViews &views);
    bool pairFits(const xr::EyeViews &views, double aspect);
    bool keepImage(SDL_GPUCommandBuffer *commands, std::size_t index, const SDL_GPUTexture *drawnInto);
    bool keepEye(SDL_GPUCommandBuffer *commands, std::size_t index, const SDL_GPUTexture *drawnInto,
                 const EyeCamera &eye);
    void smoothEye(SDL_GPUCommandBuffer *commands, std::size_t index);
    void keepForFrames(SDL_GPUCommandBuffer *commands, std::size_t index, const EyeCamera &eye);
    DrawnEye drawnNow(const EyeCamera &eye) const;
    void switchSmoothing(double now);
    void handleMenu(const xr::EyeViews *views, double now);
    void openMenu(const xr::EyeViews *views);
    void closeMenu();
    std::optional<settings_ui::CurrentPlace> currentPlace() const;
    void resetPlace(const menu::Menu::Resets &resets);
    bool chooseSmoothing(Smoothing choice, double now, bool told);
    void hookOnFoot();
    void noteFirstEye(bool drawn);
    bool prepareEyeTextures(const SDL_GPUTextureCreateInfo &like);
    void releaseEyeTextures();
    bool blitOtherEye(SDL_GPUCommandBuffer *commands, const SDL_GPUBlitInfo &info, const PictureRect &half);
    void blackenWindow(SDL_GPUCommandBuffer *commands);
    void followRenderers(void *renderer);
    bool worn() const;
    void notePlayMode();
    void noteForLoss();
    bool inPlay() const;
    double nowMs() const;
    double timingNow() const;
    void timed(FrameTimes::Part part, double before);
    double waitBegins() const;
    void waited(FrameTimes::Part part, double time);
    void waitEnded(FrameTimes::Part part, double before);
    void startFollowing();
    xr::Headset::Measuring unmeasured() const;
    void followPlay(std::optional<double> graphicsMs);
    void showAdvice(double now);
    void countTime();
    void limitFrameRate();
    int frameRateLimit() const;
    void setMeasuring(bool measuring);
    void measureHeadset();
    void startConnection();
    void followConnection();
    void headsetConnected();
    void sayWhatStays() const;
    void switchVr(double now);
    void tellConnection(xr::Notice notice);
    void showPerformance(bool shown);
    void nextPerformance();
    void notePerformance();
    void drawOnWindow(SDL_GPUCommandBuffer *commands);
    void drawMessages(SDL_GPUCommandBuffer *commands);
    void followVrNotice(double now);
    void reportScan();
    void startFrameTable();

    // Whether each eye's edges are smoothed with SMAA now: the setting, which a key switches in play, and SMAA working.
    bool smooths() const {
        return mode().smoothing == Smoothing::smaa && smoothing_.works();
    }

    // Whether each eye is smoothed over frames now, with the mod's TAA, DLAA or DLSS: the setting, and the mod's
    // pass made, or DLSS running on the game's graphics card, which is found out when this is first asked with the
    // setting.
    bool smoothsOverFrames() {
        return smoothsOverFrames(mode().smoothing);
    }

    // The same with this choice.
    bool smoothsOverFrames(Smoothing chosen) {
        return overFrames(chosen) && frameSmoothing_.works(frameModeOf(chosen).resolver);
    }

    // The settings of the mode played now (playMode_), which the running mod uses: VR's or the desktop's.
    ModeSettings &mode() {
        return settings_.modes[playMode_];
    }

    const ModeSettings &mode() const {
        return settings_.modes[playMode_];
    }

    static FrameMode frameModeOf(Smoothing smoothing);

    // For the player's choice of smoothing in the mode played now.
    FrameMode frameMode() const {
        return frameModeOf(mode().smoothing);
    }

    PictureSize shownSize() const;
    void loadSmoothing(PlayMode mode);
    void prepareEnlarging();

    double footSeconds(double now);
    ViewTurn playerTurn(float gameYaw, double seconds);
    void timeTurn();
    void leaveTurnTimes();
    void noteTurn(const GameCamera &camera);
    void noteSteps();
    void reportTurns();
    void findDrawList();
    void countLaterPass(std::span<const SDL_GPUColorTargetInfo> targets);
    void countBlock(std::span<const float> block, std::span<const float> changed, std::size_t replaced, bool forPixels);
    void noteFound(std::span<const float> block, std::span<const float> changed, bool forPixels);
    void watchShadows(std::span<const float> block, bool forPixels, const std::optional<ViewMatrices> &view);
    void reportShadows();
    // mirrorEyes: the eyes the run's mirrors are for, from its camera; as a rule the camera is the eye.
    static constexpr std::array<Vector3, 1> kFromTheCamera{};
    void runRenderer(RenderFunction original, const RenderCall &call, const GameCamera &camera,
                     std::span<const Vector3> mirrorEyes = kFromTheCamera);
    void moveEyes(double now);
    void readMirrorTurns();
    void turnMirrorsByKeys(double now);
    std::span<const std::byte> inMirror(std::span<const std::byte> data, bool forPixels, const EyeBlock &eye);
    void save();
    void reportHidden(double now);
    void reportNoWalker(double now);
    void aimTools(const RenderCall &call, const GameCamera &steady, const xr::EyeViews &views);
    void reportAim(const GameCamera &game, double now);
    void steerWalk(const RenderCall &call, const GameCamera &steady, const xr::EyeViews &views);
    void reportWalk(double now);

    SDL_GPUDevice *device_ = nullptr;
    ID3D12CommandQueue *queue_ = nullptr;  // the game's
    SdlTable sdl_;
    ui::InterfaceMirror &interface_;
    GraphicsLoss &graphicsLoss_;
    xr::Headset headset_;
    xr::HeadsetLink link_{headset_};              // connects it, at the start and while the game runs
    std::optional<xr::Notice> connectionNotice_;  // to be told once the game shows a scene
    ui::KeyMessage message_;
    ui::KeyMessage vrNotice_;                  // lasting, at the top of the window: VR runs with the headset off
    std::optional<double> unwornSince_;        // seconds; nothing while the headset shows the game, or without one
    ui::WindowMessage windowMessage_;          // the same message on the flat game's window
    menu::Menu menu_;                          // the mod's settings in the running game
    menu::PerformanceView performance_;        // its rates and times, while shown
    PerformanceStats performanceStats_;        // the frames since it was shown
    PlayWatch playWatch_;                      // the VR session's frames, for the recommendations
    double waitedMs_ = 0.0;                    // in this frame, while the headset may show the game
    double adviceAt_ = 0.0;                    // when the menu last got the advice, seconds
    FrameLimiter limiter_;                     // the Frame Rate Limit, while the headset does not pace the game
    std::optional<double> seatHeading_;        // this frame's, while it is shown (headingOf), radians
    std::optional<TrackingOrigin> menuPlace_;  // where the head was as the menu first showed in the headset
    HiddenArea hiddenArea_;
    EdgeSmoothing smoothing_;
    FrameSmoothing frameSmoothing_;
    RendererFinder finder_;
    ResizeFinder resizeFinder_;
    PictureMaker pictureMaker_;
    std::optional<TrackingOrigin> origin_;

    // The settings as the game started with them, as the player wants them now, and as the mod runs with them: the
    // wanted ones but those a running game cannot take (src/common/live_settings.h).
    Settings started_;
    Settings wanted_;
    Settings settings_;
    mutable std::mutex keysLock_;  // for sharedKeys_
    ModKeys sharedKeys_;           // settings_.keys, for the keyboard's readers on other threads
    Controllers controllers_;
    CabView cabView_;
    SeatView seatView_;
    EyeMover eyeMover_;
    MirrorPictures mirrors_;
    MirrorKeeper mirrorKeeper_;   // whose turn it is to be drawn, and the others' last pictures
    double mirrorsKeysAt_ = 0.0;  // the last frame's time, for the mirrors' keys; seconds
    MirrorTurns mirrorTurns_;     // this frame's, for the mirrors' passes
    MirrorSeat mirrorSeat_;       // where they are placed from, with the improved mirrors
    std::string mirrorKey_;       // a mirror's name in the settings, made without a new allocation each frame
    FigureMemory seatMemory_{Role::driver};
    FigureMemory walkerMemory_{Role::walker};
    WalkView walkView_;
    CabEntry cabEntry_;
    Boarding boarding_;
    std::optional<gamedata::ViewNow> gameView_;  // what the game's camera follows in this frame, outside a cab
    std::optional<Ride> ride_;                   // what the player rides in this frame
    std::optional<Pose> rider_;                  // in this frame, in first person on the dirt bike or the snowmobile
    std::optional<double> riderSoughtAt_;        // since when what is drawn is watched for the rider, seconds
    RideFall rideFall_;
    ChaseSteadier chase_;
    SoftRide softCab_;              // the machine's motion, in its cab
    double figureSeconds_ = 0.0;    // that this frame's motion was made for (footSeconds)
    double askAgainAt_ = 0.0;       // the renderer for the walker, seconds
    std::optional<double> footAt_;  // the last frame's time, for the stick's tilt; seconds
    FootLook footLook_;
    TurnTimer turnTimer_;                 // the display times, for the player's turning of the view
    std::optional<TurnFrame> turnFrame_;  // this frame's, in the headset
    TurnEvenness footTurns_;              // how evenly the view turns, with the debug setting: on foot,
    TurnEvenness lookTurns_;              // looking around in the cab,
    TurnEvenness seatTurns_;              // and the machine itself
    std::optional<double> cabShownAt_;    // when the game began to show its cab view, by its memory; seconds
    FigureSearch walkerSearch_;           // the last time the renderer was asked for the walker, in vain
    double noWalkerLogAt_ = 0.0;          // seconds
    LookInput input_;
    LookAround look_;
    FigureFinder figures_;
    gamedata::PlayerMachine playerMachine_;
    gamedata::PlayScreen playScreen_;
    std::optional<gamedata::DrawListPlaces> drawList_;   // where the game's world keeps the list it draws from
    std::optional<gamedata::FigurePlaces> figureTable_;  // and its table of the figures in that list
    std::optional<gamedata::RidePlaces> rides_;          // and its table of dirt bikes and snowmobiles
    std::string machineKey_;  // the kind of machine the player controls, from its name; the eye offset's key
    // Here, beside the flags, where it adds no padding: this frame's, VR while the headset shows the game
    // (notePlayMode).
    PlayMode playMode_ = PlayMode::desktop;
    bool wheelOpen_ = false;    // the game's action wheel, in the last frame
    bool onFoot_ = false;       // by the game's memory
    bool seated_ = false;       // in a machine, by the game's memory
    bool hasCab_ = false;       // and that machine has a cab view
    bool chaseLogged_ = false;  // the log says that the camera behind the player was steadied
    bool riderProven_ = false;  // once a figure was drawn exactly where the game's table has the rider
    // The game draws its outlines with the mod's shader. Here, beside other flags, where it adds no padding.
    std::atomic<bool> ownOutlineShader_ = false;
    std::atomic<bool> mirrorKeysTurn_ =
        false;  // the mirrors' keys turn mirrors now (mirrorKeysTurn), for the keyboard's readers
    std::atomic<bool> machinesTagged_ = false;  // some pipelines write their normals scaled by the blend constant
    bool otherPicture_ = false;                 // what the game draws now is a camera's of its own, such as a mirror's
    bool otherPictureLogged_ = false;           // the log says where the game draws such a picture
    bool vrAsked_ = false;                      // the player asked for VR, by the launcher or the key
    bool loadedFlat_ = false;                   // launched flat or without a headset, until one connects
    bool interfaceStarted_ = false;             // a headset connected once: the interface's panel can be made
    bool flatPicture_ = false;                  // the flat game's picture is drawn now, without the headset's views
    bool flatFrame_ = false;                    // this frame is flat: its picture is smoothed for the window
    bool flatUnreadLogged_ = false;             // the log says the flat picture cannot be smoothed
    bool flatShiftLogged_ = false;              // and that it is shifted for the smoothing over frames
    bool blackWindow_ = false;                  // this frame's window shows nothing: Spectator View Off
    bool menuChanged_ = false;                  // the player changed a setting since the menu opened
    Hotkey menuKey_;                            // here, with the flags, where it adds no padding
    Hotkey performanceKey_;
    // The times of each frame are measured: with the debug setting, and while the performance view is shown.
    bool measuring_ = false;
    bool hookClockStarted_ = false;
    bool stepsTimed_ = false;              // the debug setting's hooks on the game's steps of its world are in
    bool stepsElsewhere_ = false;          // and the log was told that another thread makes steps too
    bool rtxCard_ = false;                 // the graphics card is an NVIDIA RTX, by its name
    bool waitsAtEnd_ = false;              // the headset is waited for at the end of each frame, as the log said
    bool drawsPaired_ = false;             // both eyes are drawn from one camera, as the log said
    std::optional<bool> oneCameraCovers_;  // one camera sees all of both eyes of the headset connected (pairFits)
    bool oneRunLogged_ = false;            // One Run was chosen: its hooks are in
    bool pairDescribed_ = false;           // the log says what One Run plays again
    bool pairMirrorsDescribed_ = false;    // and of the mirrors
    bool pairUnplayedLogged_ = false;      // and that a frame's picture was in no image of the eye
    bool pairTwinsHeld_ = false;           // One Run has drawn, and its twins are kept

    struct DriverEyes {
        std::string kind;
        Vector3 eyes;  // in the seat's axes, metres
    };

    std::vector<DriverEyes> driverEyes_;  // for each kind of machine the player was in

    FrameTimes times_;
    HookClock hookClock_;       // of the hooks on the game's many calls, while measuring
    std::ofstream frameTable_;  // each frame's times, with the debug setting
    static constexpr const char *kFrameTableFile = "DirtTownAugmented-frames.csv";

    // This frame.
    const xr::EyeViews *views_ = nullptr;
    std::optional<double> wornMs_;  // when it last wanted a picture
    SDL_GPUCommandBuffer *windowCommands_ = nullptr;
    SDL_GPUCommandBuffer *sceneCommands_ = nullptr;  // both eyes are drawn with it

    // The game draws the scene and small previews with several renderers; the scene's has the largest image.
    void *sceneRenderer_ = nullptr;
    void *largestRenderer_ = nullptr;        // so far in this frame
    SDL_GPUTextureCreateInfo sceneImage_{};  // what the scene's drew into
    SDL_GPUTextureCreateInfo largestImage_{};

    // While an eye is drawn.
    Pose gameCamera_;  // the game's own, in the world
    const EyeCamera *eye_ = nullptr;
    // The same eye as the game's shaders get it: with this frame's shift of the picture, when it is smoothed over
    // frames.
    const EyeCamera *shadedEye_ = nullptr;
    std::optional<PixelShift> shift_;       // of this frame's pictures, when they are smoothed over frames
    SDL_GPUTexture *sceneDepth_ = nullptr;  // the depth image of the scene's size the eye was last drawn with
    std::optional<DepthRange> eyeDepth_;    // how that image tells distance, from the game's view of the eye
    std::size_t eyeIndex_ = 0;              // 0 left, 1 right, 2 the Streamer View (kStreamerPicture)
    SDL_GPUTexture *target_ = nullptr;      // the last image a render call drew into
    std::optional<PictureSize> flatShown_;  // the flat picture's size in the window, as the game wants it
    Microsoft::WRL::ComPtr<ID3D12Resource> flatImage_;  // the flat picture, held until it is smoothed
    std::optional<ViewReplacement> replacement_;        // the game's view of the eye's camera, and the eye's

    // One Run: the other eye, whose passes are played again after the eye's, and its view.
    struct PairOther {
        const EyeCamera *eye = nullptr;
        const EyeCamera *shaded = nullptr;  // with this frame's shift, as eye_ and shadedEye_
        std::size_t index = 0;
        double pictureScale = 1.0;
    };

    PairOther pairOther_;
    std::optional<ViewReplacement> otherReplacement_;
    PassReplay replay_;
    ReplayEye replayEye_{*this};
    std::size_t pairPause_ = 0;  // frames drawn as Same Camera before One Run is tried again, after it could not
    std::array<float, kViewBlockFloats> replaced_{};  // constants with the eye's view

    std::array<SDL_GPUTexture *, 2> eyeTextures_{};
    SDL_GPUTextureCreateInfo eyeTextureInfo_{};

    // The Streamer View's picture (src/stereo/stereo_streamer.cpp).
    struct Streamer {
        SizedImages images;                    // the game's images of an eye, of the window's size
        SDL_GPUTexture *picture = nullptr;     // for the window in this frame: the final one of them, or that smoothed
        EdgeSmoothing edges;                   // with SMAA,
        FrameSmoothing overFrames;             // or with TAA,
        Smoothing smoothing = Smoothing::off;  // as the player chose for the last frame,
        bool smooths = false;                  // and whether it does so in this one
        Microsoft::WRL::ComPtr<ID3D12Resource> toMix;  // with TAA: this frame's, until it is mixed with the last ones
        ImageSize window;                              // by the last copy into the window; none yet: 0
        ImageSize logged;                              // the last one the log said
        std::size_t notes = 0;                         // how often it did
        bool held = false;                             // the images are made, or some of them
        bool drawing = false;                          // now
        bool givenUp = false;                          // a run could not be drawn so, until the choice is made again
    };

    Streamer streamer_;
    ShadowAtlas shadows_;
    static constexpr std::size_t kStreamerPicture = 2;  // eyeIndex_ while it is drawn, for the mirrors

    double pictureScale_ = 1.0;      // of the eye being drawn
    OutlineWidths outlineWidths_{};  // the last ones, in pixels
    std::size_t replacements_ = 0;   // matrices, in the eye being drawn

    struct Scan {
        std::size_t frames = 0;
        std::size_t blocks = 0;       // uniform blocks looked through for the view's matrices
        std::size_t floats = 0;       // in them
        std::size_t changed = 0;      // of the blocks
        std::size_t laterPasses = 0;  // the game's, into the eyes' image after its renderer
        double submitMs = 0.0;        // in the calls that hand the game's commands over
        std::size_t eyeCopies = 0;    // of the eye drawn first, out of the game's image

        struct Found {
            std::size_t size = 0;   // floats in the block
            std::size_t place = 0;  // where in it a matrix was replaced, floats
            bool pixels = false;    // in a pixel shader's block
            std::size_t times = 0;
        };

        static constexpr std::size_t kMostFound = 24;
        std::array<Found, kMostFound> found{};
    };

    Scan scan_;         // since the last timing line, with the debug setting
    RunCensus census_;  // of each run of the renderer, with the debug setting
    // What the game's shaders got for the shadows in one run of the renderer for each eye, since the last timing
    // line, with the debug setting.
    std::array<ShadowWatch, 2> shadowWatch_;
    Texts texts_;                               // the messages' words, in the player's language
    const SDL_GPUTexture *eyeImage_ = nullptr;  // the game's image the eyes were last copied from
    std::optional<EyeView> shownEye_;           // the dominant eye, as last drawn, which the game's window shows
    std::optional<EyeView> otherEye_;           // and the other one, for both eyes side by side
    SDL_GPUTexture *otherWindow_ = nullptr;     // the other eye's picture as the headset gets it, for the same
    SDL_GPUTexture *windowImage_ = nullptr;     // this frame's image of the game's window
    // The game's image an eye was last in, when the mod's eye textures are made like it and so can stand in for it:
    // where the next frame's eyes are expected. The game is alive with it: it is forgotten when the game releases it,
    // which may be on another thread.
    std::atomic<const SDL_GPUTexture *> finalImage_ = nullptr;
    std::size_t firstEyeNotes_ = 0;  // in the log so far
    // Where the headset takes the eye drawn last from, held until it has: the game may release its texture first.
    Microsoft::WRL::ComPtr<ID3D12Resource> lastEyeImage_;
    // With the smoothing setting, in this frame: where the headset takes each eye from instead, held as the one above,
    // and the dominant eye's smoothed picture, which the game's window shows.
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, 2> smoothedImages_;
    SDL_GPUTexture *smoothedWindow_ = nullptr;
    std::optional<double> submitAt_;        // while measuring: when the game's commands were handed over, ms
    std::size_t hiddenDraws_ = 0;           // of the player's figure, in this frame's eyes
    std::optional<double> reportHiddenAt_;  // seconds; after the view is on the figure, to know whether it was hidden
    ActionsDown held_;                      // the mod's actions held in this frame
    // The DLSS the game started with, where it runs: the key for the smoothing gets to it, as the game's textures
    // have their detail set for it. Off: the game started with another choice.
    std::atomic<float> textureBias_ = 0.0f;  // of the game's texture samplers, for that DLSS
    float gameOutlineWidth_ = 0.0f;          // the game's own, before the mod's, for the log
    std::array<float, 2> outlinePicture_{};  // what outline_fs divides by, pixels across and up, for the log
    Hotkey recenterKey_;
    Hotkey switchVrKey_;
    Hotkey horizonKey_;
    Hotkey smoothingKey_;
    bool windowSubmitted_ = false;
    bool sceneSubmitted_ = false;
    Role role_ = Role::driver;  // of the player's figure, while an eye is drawn
    bool asking_ = false;       // the game's renderer runs only to tell where the seat is
    bool scenePass_ = false;    // what the game draws now goes into an image of the scene's size
    bool viewIsFixed_ = false;  // to the seat, in the last frame
    bool described_ = false;    // the first stereo frame is in the log
    bool unmarked_ = false;     // the log says that the game's commands cannot be marked, with the debug setting
    std::optional<MonitorView> windowLogged_;  // the choice the log last said the window shows the eye by
    bool asked_ = false;                       // the headset, for its views
    bool waitedAhead_ = false;    // for this frame's, at the end of the last one, before the game moved its world
    bool aims_ = false;           // the game's aim on foot is hooked, for the player's sight
    bool spots_ = false;          // and the game's spot of the drill, for the other tools
    bool walks_ = false;          // the game's reading of the walk's controls is hooked, for the head's turn
    double aimLogAt_ = 0.0;       // seconds; the next lines on the aim, with the debug setting
    std::size_t aimFrames_ = 0;   // with the player's sight as the aim, since those lines
    double walkLogAt_ = 0.0;      // seconds; the next line on the walk, with the debug setting
    std::size_t walkFrames_ = 0;  // with the walk following the head, since that line
    std::array<bool, kMirrorPlaces> mirrorsTurning_{};  // the mirrors the player turns with the keys
    std::optional<bool> firstEyeDrawn_;                 // into the mod's texture, the last time; for the log
    bool vrNoticeShown_ = false;                        // that VR runs with the headset off
};

}  // namespace dtvr::stereo
