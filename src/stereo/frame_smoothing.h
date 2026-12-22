// frame_smoothing.h - each eye's picture smoothed over frames with NVIDIA's DLSS, which steadies the edges that crawl
// while the head moves: at the picture's own size (DLAA), or from a picture the game draws with fewer pixels, which
// DLSS enlarges. The eye's depth image is kept while the game draws, and once the game's commands are on their way to
// the graphics card, each pixel's motion is worked out and DLSS makes the smoothed picture, in commands of the mod's
// own. Nothing is made, and NGX is not started, before works() is first asked.
// Everything runs on the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <d3d12.h>
#include <wrl/client.h>
#include "mod/sdl_table.h"
#include "stereo/dlss.h"
#include "stereo/eye_motion.h"
#include "stereo/motion_pass.h"
#include "xr/graphics_marks.h"
#include "xr/queue_commands.h"

namespace dtvr::stereo {

// An eye as it was drawn in a frame.
struct DrawnEye {
    EyeFrame frame;
    std::optional<Pose> carried;  // what the view rides on, in the world: the seat of the cab it is fixed to
    int view = 0;                 // which kind of view the frame has: the frames before are of no use to another
    double time = 0.0;            // when it was drawn, seconds
};

class FrameSmoothing {
  public:
    void start(SDL_GPUDevice *device, const SdlTable &sdl, ID3D12CommandQueue *queue);
    void stop();

    // Whether it can smooth: DLSS runs on the game's graphics card. The first call starts NGX, which takes two to
    // three seconds (it loads and checks the 59 MB of nvngx_dlss.dll), and the log then says what runs or why not;
    // after a failure it stays false until the game ends.
    bool works();

    // The size the game is to draw each eye at, for a picture shown at `shown`: smaller with a mode that enlarges,
    // as DLSS names its best for it, which the log then says; `shown` with DLAA, and where DLSS names none, after
    // which nothing is smoothed any more. Asked of DLSS only when the mode or the size changes. Only while it works().
    PictureSize drawnSize(DlssMode mode, const PictureSize &shown);

    // A frame's eyes are about to be drawn, at drawnSize() of these: how each eye's picture is to be shifted in this
    // frame, in pixels of the size drawn.
    PixelShift beginFrame(DlssMode mode, const PictureSize &shown);

    // An eye (0 left, 1 right) has been drawn with that shift, into a picture like `picture`: keeps a copy of its
    // depth image, in the game's commands, and what the eye was drawn with. `depth`: the game's depth image of the
    // scene, of the picture's size, as the eye's renderer left it. False: this frame cannot be smoothed, as when the
    // picture is not of the size the frame's mode draws at; with DLAA it may have any size.
    bool keep(SDL_GPUCommandBuffer *commands, std::size_t eye, SDL_GPUTexture *depth,
              const SDL_GPUTextureCreateInfo &picture, const DrawnEye &drawn);

    // An eye was drawn with the frame's shift and could not be kept, as the game drew it without a depth image of
    // the picture's size, or at another size than the frame's mode draws at. After a second of such frames, the
    // smoothing is off until the game ends: the log says so.
    void missed();

    // Once the game's commands that drew both eyes are on the queue, and both were kept: the eyes' pictures, in the
    // ALL_SHADER_RESOURCE state before and after, smoothed into images of the mod, of the size shown, which
    // `smoothed` gets, in the same state. They stay as they are until the next frame's call, and are held until the
    // graphics card is done with them. False: nothing was smoothed, and the pictures are to be shown as they are.
    // marks: where the marks of time between the motion passes and DLSS go, with the debug setting.
    bool smooth(const std::array<ID3D12Resource *, 2> &pictures, std::array<ID3D12Resource *, 2> &smoothed,
                xr::GraphicsMarks &marks);

    // The eye's smoothed picture of the last frame, for the game's window, which the game draws before this frame's
    // is made. nullptr: none yet.
    SDL_GPUTexture *shown(std::size_t eye) const {
        return smoothedOnce_ ? eyes_.at(eye).smoothed : nullptr;
    }

  private:
    enum class State : std::uint8_t {
        untried,
        working,
        off
    };

    struct Eye {
        SDL_GPUTexture *depth = nullptr;     // the copy of the game's depth image
        SDL_GPUTexture *smoothed = nullptr;  // what DLSS writes
        std::optional<DrawnEye> last;        // as it was last drawn
        std::uint64_t lastFrame = 0;         // and in which frame
        MotionConstants motion;              // of this frame
        bool fresh = true;                   // this frame's picture has no frame before it
    };

    bool begin();
    bool beginInputs(ID3D12Device *device);
    bool beginDlss(ID3D12Device *device);
    bool prepare(const SDL_GPUTextureCreateInfo &picture, const SDL_GPUTextureCreateInfo &depth,
                 const PictureSize &shown);
    void describe(Uint64 before);
    void releaseTextures();
    void setMotion(Eye &eye, const DrawnEye &drawn, const PixelShift &shift) const;
    bool recordDlss(ID3D12GraphicsCommandList *list, std::size_t eye, ID3D12Resource *picture,
                    xr::GraphicsMarks &marks);
    void turnOff(const char *why);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    State state_ = State::untried;
    xr::QueueCommands commands_;
    MotionPass motionPass_;
    Dlss dlss_;
    std::array<Eye, 2> eyes_;
    SDL_GPUTextureCreateInfo pictureInfo_{};  // what the textures were made for: the picture drawn,
    PictureSize shownSize_;                   // and the size it is shown at
    DlssMode mode_ = DlssMode::dlaa;          // of this frame
    PictureSize shown_;                       // of this frame, with a mode that enlarges
    PictureSize drawn_;                       // what the game is to draw at for them
    bool sized_ = false;                      // drawn_ is for mode_ and shown_
    std::uint64_t frame_ = 0;                 // counts the frames whose eyes were shifted
    std::array<std::uint64_t, 2> keptIn_{};   // the frame each eye was last kept in
    PixelShift shift_;                        // of this frame
    bool smoothedOnce_ = false;               // the smoothed pictures have a picture in them
    bool described_ = false;                  // the log says what runs
    std::size_t missed_ = 0;                  // eyes that could not be kept, since the last that could
};

}  // namespace dtvr::stereo
