// fsr.h - AMD's FSR for each eye's picture, at the picture's own size (Native AA) or enlarging a smaller one: it
// smooths edges over frames, from the picture, its depth, each pixel's motion and the frame's shift, as DLSS does.
// Through AMD's FSR API: its loader, amd_fidelityfx_loader_dx12.dll, finds its upscaler beside it,
// amd_fidelityfx_upscaler_dx12.dll, which runs FSR 4 on an AMD graphics card that has it and FSR 3.1 on any other.
// Both are loaded only when FSR is chosen. On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <d3d12.h>
#include <wrl/client.h>
#include "stereo/enlarging.h"
#include "stereo/upscale_picture.h"

namespace dtvr::stereo {

class Fsr {
  public:
    // Loads AMD's loader and upscaler from this folder and asks which FSR runs on the game's graphics device. False,
    // with the reason in the log, when none: the DLLs missing, or no FSR for this card.
    bool start(ID3D12Device *device, const std::filesystem::path &folder);

    // The eye's picture (0 left, 1 right) smoothed, in this list. Each eye has its own history, made at its first
    // picture and again for another size or mode; the graphics card must then be done with the lists before. False,
    // with the reason in the log, when it failed: nothing is then to be shown of `smoothed`.
    bool smooth(ID3D12GraphicsCommandList *list, std::size_t eye, const UpscalePicture &picture);

    // Which FSR runs, as AMD names it, such as "FSR 3.1.6"; empty before the first picture.
    const std::string &version() const {
        return version_;
    }

    // The graphics card's memory FSR holds for both eyes, bytes; 0 when it does not tell.
    std::uint64_t memory() const;

    // The graphics card must be done with every list.
    void stop();

  private:
    // AMD's five functions, by their addresses in the loader: void, as their types are those of AMD's headers, which
    // only fsr.cpp includes.
    struct Functions {
        void *create = nullptr;
        void *destroy = nullptr;
        void *query = nullptr;
        void *dispatch = nullptr;
    };

    bool create(std::size_t eye, const UpscalePicture &picture);
    void releaseContexts();

    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    void *loader_ = nullptr;    // the loader's module
    void *upscaler_ = nullptr;  // the upscaler's, loaded first, so the loader takes this one
    Functions functions_;
    std::array<void *, 2> contexts_{};  // one for each eye: each keeps its own history
    UpscaleMode mode_ = UpscaleMode::native;
    PictureSize drawn_;
    PictureSize shown_;
    bool infinite_ = false;  // what the contexts were made for: the depth goes on to infinity
    std::string version_;
};

}  // namespace dtvr::stereo
