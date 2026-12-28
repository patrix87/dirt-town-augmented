// headset.h - the headset: an OpenXR session on a Direct3D 12 queue of the mod's own, on the game's device, so that
// what the VR software puts on "the session's queue" (waits, signals, commands of its own) never holds the game's
// work; or on the game's queue (the Separate Headset Queue setting).
// Everything here runs on the game's render thread, but for the handing over of each frame, which a thread of the
// session's own makes where the session has a queue of its own (src/xr/frame_thread.h): settle() waits for it before
// anything else is asked of the headset. Any failure is logged once and ends the session; the game goes on, flat, until
// another is opened (src/xr/headset_link.h).
#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>
#include <wrl/client.h>
#include "common/display_period.h"
#include "common/eye_view.h"
#include "common/panel.h"
#include "xr/connection_state.h"
#include "xr/frame_thread.h"
#include "xr/graphics_marks.h"
#include "xr/headset_finder.h"
#include "xr/image_copier.h"
#include "xr/openxr_d3d12.h"
#include "xr/swapchain.h"

namespace dtvr::xr {

struct ImageSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

using EyeViews = std::array<EyeView, 2>;  // left, right

// Pictures for the headset are in the ALL_SHADER_RESOURCE state, and drawn by work already on the queue.
using EyeImages = std::array<ID3D12Resource *, 2>;

// A picture on a panel in the room, or fixed to the head, with premultiplied alpha. Each panel keeps its place in the
// list it is given in from frame to frame; one without an image is not shown in that frame.
struct PanelImage {
    ID3D12Resource *image = nullptr;  // nullptr: not shown
    Panel panel;                      // in the room, or in the head's space (x right, y up, -z ahead) when onHead
    bool unchanged = false;           // the same picture as the last time it was shown: not copied again
    bool onHead = false;
};

class Headset {
  public:
    // Opens a session with the headset that was found. The runtime's instance is the headset's from here on, also when
    // that fails, until takeRuntime(). A moment's wait: between two frames.
    SessionResult open(VrRuntime runtime, ID3D12CommandQueue *queue);

    // Asks the VR software to end the session: the frames go on until it says that it is over (hasEnded()), as OpenXR
    // orders it, for two seconds at most. Ended as the next frame begins when the headset does not show the game.
    void leave();

    // Whether a session is open. The headset may still be off (running()).
    bool connected() const {
        return session_ != nullptr;
    }

    // A session that ended, once: why, and whether the headset had taken a frame in it.
    struct Ended {
        Ending why = Ending::lost;
        bool ran = false;
    };

    bool hasEnded() const {
        return ended_.has_value();
    }

    std::optional<Ended> takeEnded() {
        return std::exchange(ended_, std::nullopt);
    }

    // The instance back, once no session is open; without one when it was taken already.
    VrRuntime takeRuntime() {
        return std::exchange(runtime_, {});
    }

    // Whether each session from the next one on gets a queue of the mod's own, not the game's, and with it a thread of
    // its own that hands its frames over.
    void useOwnQueue(bool own) {
        ownQueue_ = own;
    }

    // What is measured of the frames.
    enum class Measuring : std::uint8_t {
        nothing,
        sampled,  // the graphics card's work, in one frame in ten the headset shows: for the recommendations
        every,    // each frame, also flat, and the hand-over: the debug setting and the performance view
    };

    // Measuring so from now on: each part of a frame's work on the graphics card (src/xr/graphics_marks.h; two more
    // submissions in a frame it is measured in; the marks made the first time), and with every frame the processor's
    // time to hand it over (four readings of the clock), also when the game is played flat, in frames that
    // flatFrameBegins() begins.
    void measure(ID3D12CommandQueue *queue, Measuring how);

    // Whether SteamVR runs the headset, not another OpenXR runtime. While a session is open.
    bool isSteamVr() const {
        return std::string_view(runtime_.name).starts_with("SteamVR");  // "SteamVR/OpenXR"
    }

    // Whether the runtime takes pictures in this format as they are.
    bool takes(DXGI_FORMAT format) const {
        return isOffered(format, formats_);
    }

    // A frame the headset does not show begins: launched flat, or the headset off. While measuring, its marks of time
    // get a place, as the headset's own frames' do; endFrame() ends them. Nothing else.
    void flatFrameBegins() {
        if (!inFrame_ && !marks_.sampled()) {
            marks_.beginFrame();
        }
    }

    // The size each eye should be drawn at: the runtime's, with its own resolution setting in it.
    ImageSize eyeSize() const {
        return eyeSize_;
    }

    // Whether the headset shows the game now.
    bool running() const {
        return running_;
    }

    // Begins a frame, in the headset's rhythm: waits until it is time to draw. Where the eyes will be when it is shown;
    // nullptr when no picture is wanted now. Valid until the next frame.
    const EyeViews *beginFrame();

    // Waits for the headset's next frame now, at the end of the game's frame, and begins it (the Wait for the Headset
    // at Frame End setting): the next beginFrame() then only says where the eyes will be, as late as it is called, for
    // the display time this wait predicted. The wait runs beside the handing over of the frame before, which goes on
    // when this returns. Nothing when the headset does not run, or a frame was waited for already.
    void waitAhead();

    // Whether the frame the next beginFrame() begins has been waited for already.
    bool waitedAhead() const {
        return waitedAhead_;
    }

    // Ends it, with the eyes' pictures, or with none (nullptr), and panels in front of them, the last one in front of
    // the others; at most kMostPanels.
    void endFrame(const EyeImages *images, std::span<const PanelImage> panels);

    static constexpr std::size_t kMostPanels = xr::kMostPanels;

    // Commands of the game are about to go to the graphics card: the frame's first ones start its time, and later ones
    // end an idle gap in it. They go beside the handing over of the frame before, which has a thread only where the
    // headset has a queue of its own.
    void workStarts() {
        marks_.workBegins();  // nothing outside a frame's marks
    }

    // Where the marks of time in a frame's commands go while measuring; else nowhere.
    GraphicsMarks &marks() {
        return marks_;
    }

    // What the render thread spent in the last endFrame(), while measuring; milliseconds.
    struct EndTimes {
        double copies = 0.0;  // the headset's images acquired, the copies recorded and sent, the images released
        double submit = 0.0;  // the frame handed to the headset: xrEndFrame, or its thread told of it
        // Of the frame before: how long before its predicted display time xrEndFrame returned, where the VR software
        // can tell (XR_KHR_win32_convert_performance_counter_time). Below about one period it comes too late.
        std::optional<double> lead;
    };

    EndTimes endTimes() const {
        return endTimes_;
    }

    // How often the headset wants a frame, milliseconds; 0 before the first one. As OpenXR reports it (xrWaitFrame's
    // predictedDisplayPeriod) once that is steady, or as the display times say where it is not true
    // (src/common/display_period.h).
    double periodMs() const {
        return periodMs_;
    }

    // When the frame begun last will be shown, as OpenXR predicted it (xrWaitFrame): nanoseconds of OpenXR's clock.
    // Frames are shown a whole number of periods apart: a step of more than one period is a refresh without a new
    // frame.
    std::int64_t displayTimeNs() const {
        return displayTime_;
    }

    // When the frame begun last will be shown, while the headset shows it (xrWaitFrame's shouldRender): nanoseconds of
    // OpenXR's clock; none when it shows none, or no frame is begun.
    std::optional<std::int64_t> shownAt() const {
        return inFrame_ ? std::optional(static_cast<std::int64_t>(displayTime_)) : std::nullopt;
    }

    // The part of an eye's picture (0 left, 1 right) that its lens never shows, as triangles of three points each.
    // Empty when the runtime tells none.
    std::span<const ViewPoint> hiddenArea(std::size_t eye) const {
        return hidden_.at(eye);
    }

    // Another number whenever a hidden area has changed.
    std::uint32_t hiddenAreaVersion() const {
        return hiddenVersion_;
    }

    // The game ends: also what is measured, and the instance.
    void stop();

  private:
    void findHiddenAreaFunction();
    void findClockFunction();
    void fetchHiddenAreas();
    bool fetchHiddenArea(std::size_t eye);
    SessionResult checkGraphicsCard(ID3D12Device *device);
    bool findEyeSize();
    bool findFormats();
    bool createSession(ID3D12Device *device, ID3D12CommandQueue *queue);
    void createQueue(ID3D12Device *device);
    void startHandingOver();
    bool startCopier(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool startMarks(ID3D12CommandQueue *queue);
    bool createSpace(XrReferenceSpaceType type, SpaceHandle &space);
    void handleEvents();
    void handleState(XrSessionState sessionState);
    bool waitFrame(bool ahead);
    bool locateEyes();
    bool copyPictures(const EyeImages *images, std::span<const PanelImage> panels);
    FinishedFrame finishedFrame(bool eyes, std::span<const PanelImage> panels) const;
    bool settle();
    bool take(const FrameCalls &calls);
    void letGo();
    bool openWith(ID3D12Device *device, ID3D12CommandQueue *queue);
    void describeEyes() const;
    void end(Ending why);
    void endAfterError();
    void closeSession();
    // Whether the call succeeded; logs it when it did not, and keeps the error for why the session ends.
    bool check(XrResult result, const char *call);

    // In the order they are created; destroyed in reverse.
    VrRuntime runtime_;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> sessionQueue_;  // the session's own; none: the game's
    SessionHandle session_;
    SpaceHandle room_;  // OpenXR's LOCAL space: origin at the head's starting place, metres, y up
    SpaceHandle head_;  // OpenXR's VIEW space: the head, metres, x right, y up, -z ahead
    ImageSize eyeSize_;
    ImageCopier copier_;
    GraphicsMarks marks_;
    bool timed_ = false;
    EndTimes endTimes_;
    std::optional<double> lead_;  // of the last frame handed over
    PFN_xrConvertWin32PerformanceCounterToTimeKHR toTime_ = nullptr;
    std::array<Swapchain, 2> eyes_;
    std::array<Swapchain, kMostPanels> panels_;
    std::vector<std::int64_t> formats_;  // the runtime's, for its images: DXGI_FORMAT
    bool ownQueue_ = true;
    FrameThread thread_{&xrEndFrame, &xrBeginFrame};
    bool running_ = false;
    bool ran_ = false;            // a frame ended well in this session
    std::optional<Ended> ended_;  // the last session, until takeEnded()
    // The player leaves VR: when the session is closed at the latest.
    std::optional<std::chrono::steady_clock::time_point> leaveBy_;
    XrResult lastError_ = XR_SUCCESS;  // of the last call that failed

    // OpenXR's visibility mask. The function is nullptr when the runtime has none, or after it failed.
    PFN_xrGetVisibilityMaskKHR getHiddenArea_ = nullptr;
    std::array<std::vector<ViewPoint>, 2> hidden_;
    std::uint32_t hiddenVersion_ = 0;

    bool inFrame_ = false;
    bool waitedAhead_ = false;  // waitAhead() waited for the frame the next beginFrame() begins
    XrTime displayTime_ = 0;
    DisplayPeriod period_;
    double periodMs_ = 0.0;
    std::array<XrView, 2> located_{};  // as OpenXR gave them
    EyeViews views_{};
    bool everLocated_ = false;
};

}  // namespace dtvr::xr
