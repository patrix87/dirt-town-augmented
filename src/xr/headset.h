// headset.h - the headset: an OpenXR session on the game's Direct3D 12 queue.
// Everything here runs on the game's render thread. Any failure is logged once and ends the session; the game goes on,
// flat.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "common/eye_view.h"
#include "common/panel.h"
#include "xr/graphics_marks.h"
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
    // Connects to the headset. False when there is none: no OpenXR runtime, no headset, or one on another graphics
    // card. Starting SteamVR can take several seconds.
    bool start(ID3D12CommandQueue *queue);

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

    // Whether SteamVR runs the headset, not another OpenXR runtime. Known once started.
    bool isSteamVr() const {
        return steamVr_;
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
    // the display time this wait predicted. Nothing when the headset does not run, or a frame was waited for already.
    void waitAhead();

    // Whether the frame the next beginFrame() begins has been waited for already.
    bool waitedAhead() const {
        return waitedAhead_;
    }

    // Ends it, with the eyes' pictures, or with none (nullptr), and panels in front of them, the last one in front of
    // the others; at most kMostPanels.
    void endFrame(const EyeImages *images, std::span<const PanelImage> panels);

    // The interface, the cursor, the mod's menu, the performance view, the same with its legend, a message.
    static constexpr std::size_t kMostPanels = 6;

    // Commands of the game are about to go to the graphics card: the frame's first ones start its time.
    void workStarts() {
        marks_.markNow(GraphicsMark::frameBegin);  // nothing outside a frame's marks
    }

    // Where the marks of time in a frame's commands go while measuring; else nowhere.
    GraphicsMarks &marks() {
        return marks_;
    }

    // What the render thread spent in the last endFrame(), while measuring; milliseconds.
    struct EndTimes {
        double copies = 0.0;  // the headset's images acquired, the copies recorded and sent, the images released
        double submit = 0.0;  // the frame handed to the headset, xrEndFrame
    };

    EndTimes endTimes() const {
        return endTimes_;
    }

    // How often the headset wants a frame, milliseconds; 0 before the first one.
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

    void stop();

  private:
    static bool runtimeOffers(const char *extension);
    void findHiddenAreaFunction();
    void fetchHiddenAreas();
    bool fetchHiddenArea(std::size_t eye);
    bool createInstance();
    bool findSystem();
    bool checkGraphicsCard(ID3D12Device *device);
    bool findEyeSize();
    bool createSession(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool startCopier(ID3D12Device *device, ID3D12CommandQueue *queue);
    bool startMarks(ID3D12CommandQueue *queue);
    bool createSpace(XrReferenceSpaceType type, SpaceHandle &space);
    void handleEvents();
    void handleState(XrSessionState sessionState);
    bool waitFrame();
    bool locateEyes();
    bool copyPictures(const EyeImages *images, std::span<const PanelImage> panels);
    bool endWithLayers(bool eyes, std::span<const PanelImage> panels);
    void stopAfterError();
    // Whether the call succeeded; logs it when it did not.
    bool check(XrResult result, const char *call) const;

    // In the order they are created; destroyed in reverse.
    InstanceHandle instance_;
    XrSystemId system_ = XR_NULL_SYSTEM_ID;
    SessionHandle session_;
    SpaceHandle room_;  // OpenXR's LOCAL space: origin at the head's starting place, metres, y up
    SpaceHandle head_;  // OpenXR's VIEW space: the head, metres, x right, y up, -z ahead
    ImageSize eyeSize_;
    ImageCopier copier_;
    GraphicsMarks marks_;
    bool timed_ = false;
    bool steamVr_ = false;
    EndTimes endTimes_;
    std::array<Swapchain, 2> eyes_;
    std::array<Swapchain, kMostPanels> panels_;
    bool running_ = false;

    // OpenXR's visibility mask. The function is nullptr when the runtime has none, or after it failed.
    PFN_xrGetVisibilityMaskKHR getHiddenArea_ = nullptr;
    std::array<std::vector<ViewPoint>, 2> hidden_;
    std::uint32_t hiddenVersion_ = 0;

    bool inFrame_ = false;
    bool waitedAhead_ = false;  // waitAhead() waited for the frame the next beginFrame() begins
    XrTime displayTime_ = 0;
    double periodMs_ = 0.0;
    std::array<XrView, 2> located_{};  // as OpenXR gave them
    EyeViews views_{};
    bool everLocated_ = false;
};

}  // namespace dtvr::xr
