// taa.h - the mod's own smoothing of an eye's picture over frames (TAA), on every graphics card: one compute shader
// that mixes this frame's picture with the last result, read where each pixel's point was then, on a Direct3D 12
// command list of the mod's own. What it reads comes from FrameSmoothing: the picture, the depth images of this frame
// and the last, and the last result.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>
#include "stereo/motion_pass.h"

namespace dtvr::stereo {

// The shader's constants, as its cbuffer has them (taa.hlsl): 47 numbers of 4 bytes.
struct TaaConstants {
    MotionConstants motion;         // where each pixel's point was in the last picture, as the motion pass has it
    float history = 0.0f;           // 1, or 0 in a frame with no picture before it
    float depthScale = 0.0f;        // of the eye's depth range (DepthRange in src/stereo/game_camera.h)
    float turn = 0.0f;              // the frame's place among 64, for the noise the colours are rounded with
    std::array<float, 3> across{};  // the weights of this frame's pixels around a pixel, by column: sampleWeights()
    float unusedToo = 0.0f;
    std::array<float, 3> down{};  // and by row
};

// What one eye's smoothed picture is made of. Every image has the picture's size and is in the
// ALL_SHADER_RESOURCE state before and after.
struct TaaPicture {
    ID3D12Resource *picture = nullptr;    // this frame's, 8 bits a colour, sRGB values
    ID3D12Resource *depth = nullptr;      // this frame's, one 32-bit float for each pixel, reversed: 1 is nearest
    ID3D12Resource *lastDepth = nullptr;  // the last frame's
    ID3D12Resource *last = nullptr;       // the last result
    ID3D12Resource *smoothed = nullptr;   // written: made like the picture, for a compute shader to write
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

class Taa {
  public:
    // The shader's pipeline and the heap its images are named in. Once.
    HRESULT start(ID3D12Device *device);

    // Whether the shader can read and write a picture of this format: 8 bits for each of four colours.
    static bool takes(DXGI_FORMAT format);

    // One eye's smoothed picture (0 left, 1 right), in this list, for the frame's constants. frame: counts the lists:
    // the images are named in another part of the heap for each, as up to three lists are on their way to the
    // graphics card at once. The list's heaps, root signature and pipeline are changed.
    void record(ID3D12GraphicsCommandList *list, std::uint64_t frame, std::size_t eye, const TaaPicture &picture,
                const TaaConstants &constants) const;

    void stop();

  private:
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> signature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap_;
    UINT descriptorSize_ = 0;
};

}  // namespace dtvr::stereo
