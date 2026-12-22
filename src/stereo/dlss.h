// dlss.h - NVIDIA's DLSS for each eye's picture, at the picture's own size (DLAA) or enlarging a smaller one: it
// smooths edges over frames, from the picture, its depth, each pixel's motion and the frame's shift. Through NVIDIA's
// NGX library, which runs the nvngx_dlss.dll beside the mod, on an NVIDIA RTX graphics card only.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <d3d12.h>
#include <wrl/client.h>
#include "stereo/enlarging.h"
#include "stereo/eye_motion.h"

struct NVSDK_NGX_Parameter;
struct NVSDK_NGX_Handle;

namespace dtvr::stereo {

// How much smaller than it is shown the game draws a picture that DLSS enlarges, as NVIDIA names it.
enum class DlssMode : std::uint8_t {
    dlaa,         // not at all: DLSS only smooths
    quality,      // two thirds of each side
    balanced,     // 58 % of each side
    performance,  // half of each side
    ultra,        // 0.77 of each side, NVIDIA's Ultra Quality, of the mod's own size
};

// What DLSS makes one eye's smoothed picture of. The picture, the depth and the motion are of the size drawn.
struct DlssPicture {
    ID3D12Resource *picture = nullptr;   // 8 bits a colour, sRGB values; NON_PIXEL_SHADER_RESOURCE state
    ID3D12Resource *depth = nullptr;     // the game's, reversed: 1 is nearest; the same state
    ID3D12Resource *motion = nullptr;    // MotionPass's image, in pixels of the size drawn; the same state
    ID3D12Resource *smoothed = nullptr;  // written, of the size shown; in the UNORDERED_ACCESS state, and made for it
    DlssMode mode = DlssMode::dlaa;
    PictureSize drawn;
    PictureSize shown;   // the same as drawn with DLAA
    PixelShift shift;    // of this frame's picture, in pixels of the size drawn
    bool fresh = false;  // the pictures before are of no use: after a jump of the camera, or a frame left out
};

class Dlss {
  public:
    // Starts NGX on the game's graphics device, with the nvngx_dlss.dll in this folder. False, with the reason in the
    // log, when DLSS cannot run here: no NVIDIA graphics card, a driver too old, the DLL missing. Two to three
    // seconds, once: NGX loads and checks the DLL's 59 MB.
    bool start(ID3D12Device *device, const std::filesystem::path &folder);

    // The size DLSS names as its best to draw a picture at that it enlarges to `shown` in this mode. Nothing when it
    // does not tell.
    std::optional<PictureSize> bestSize(DlssMode mode, const PictureSize &shown) const;

    // The eye's picture (0 left, 1 right) smoothed, in this list, whose state DLSS changes. Each eye has its own
    // history, made at its first picture and again for another size or mode; the graphics card must then be done
    // with the lists before. False, with the reason in the log, when it failed: nothing is then to be shown of
    // `smoothed`.
    bool smooth(ID3D12GraphicsCommandList *list, std::size_t eye, const DlssPicture &picture);

    // The graphics card's memory DLSS holds, bytes; 0 when it does not tell.
    std::uint64_t memory() const;

    // The graphics card must be done with every list.
    void stop();

  private:
    bool isAvailable();
    bool create(ID3D12GraphicsCommandList *list, std::size_t eye, const DlssPicture &picture);
    void releaseFeatures();

    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    bool started_ = false;
    NVSDK_NGX_Parameter *parameters_ = nullptr;     // what each call is given
    NVSDK_NGX_Parameter *capabilities_ = nullptr;   // what NGX tells of itself; nullptr with an old driver
    std::array<NVSDK_NGX_Handle *, 2> features_{};  // one for each eye: each keeps its own history
    DlssMode mode_ = DlssMode::dlaa;                // what the features were made for
    PictureSize drawn_;
    PictureSize shown_;
};

}  // namespace dtvr::stereo
