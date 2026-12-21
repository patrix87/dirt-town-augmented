// dlss.h - NVIDIA's DLSS for each eye's picture, at the picture's own size (DLAA): it smooths edges over frames, from
// the picture, its depth, each pixel's motion and the frame's shift. Through NVIDIA's NGX library, which runs the
// nvngx_dlss.dll beside the mod, on an NVIDIA RTX graphics card only.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <d3d12.h>
#include <wrl/client.h>
#include "stereo/eye_motion.h"

struct NVSDK_NGX_Parameter;
struct NVSDK_NGX_Handle;

namespace dtvr::stereo {

// What DLSS makes one eye's smoothed picture of. The images are of the picture's size.
struct DlssPicture {
    ID3D12Resource *picture = nullptr;   // 8 bits a colour, sRGB values; NON_PIXEL_SHADER_RESOURCE state
    ID3D12Resource *depth = nullptr;     // the game's, reversed: 1 is nearest; the same state
    ID3D12Resource *motion = nullptr;    // MotionPass's image; the same state
    ID3D12Resource *smoothed = nullptr;  // written; in the UNORDERED_ACCESS state, and made for it
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    PixelShift shift;    // of this frame's picture
    bool fresh = false;  // the pictures before are of no use: after a jump of the camera, or a frame left out
};

class Dlss {
  public:
    // Starts NGX on the game's graphics device, with the nvngx_dlss.dll in this folder. False, with the reason in the
    // log, when DLSS cannot run here: no NVIDIA graphics card, a driver too old, the DLL missing. Two to three
    // seconds, once: NGX loads and checks the DLL's 59 MB.
    bool start(ID3D12Device *device, const std::filesystem::path &folder);

    // The eye's picture (0 left, 1 right) smoothed, in this list, whose state DLSS changes. Each eye has its own
    // history, made at its first picture and again for another size; the graphics card must then be done with the
    // lists before. False, with the reason in the log, when it failed: nothing is then to be shown of `smoothed`.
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
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
};

}  // namespace dtvr::stereo
