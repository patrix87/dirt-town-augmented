// motion_pass.h - an image of each pixel's motion since the frame before, for an eye's picture, which smoothing over
// frames needs and the game does not make: worked out from the eye's depth image and its two cameras by one compute
// shader, on a Direct3D 12 command list of the mod's own.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <d3d12.h>
#include <wrl/client.h>
#include "common/geometry.h"

namespace dtvr::stereo {

// The shader's constants, as its cbuffer has them (motion_pass.hlsl): 37 numbers of 4 bytes.
struct MotionConstants {
    // From a pixel and its depth to the same point in the last picture (motionMatrix in src/stereo/eye_motion.h).
    Matrix4 still{};                // for what stands still in the world
    Matrix4 carried{};              // for what moves with the cab the player sits in
    std::array<float, 2> size{};    // of the picture, pixels
    std::array<float, 2> shift{};   // of this frame's picture, pixels: x to the right, y down
    float carriedDepth = kNothing;  // pixels of a greater depth, which is nearer, are the cab's

    static constexpr float kNothing = 2.0f;  // above every depth: no pixel is the cab's
};

class MotionPass {
  public:
    // The shader's pipeline. Once.
    HRESULT start(ID3D12Device *device);

    // The image of motion for pictures of this size, and the two eyes' depth images the shader reads: of one 32-bit
    // float for each pixel, of that size. When a size or an image changes; the graphics card must be done with the
    // last ones.
    HRESULT fit(std::uint32_t width, std::uint32_t height, const std::array<ID3D12Resource *, 2> &depthImages);

    // The motion of every pixel of an eye's picture (0 left, 1 right) into image(), for the frame's constants. The
    // eye's depth image is in a state a compute shader can read it in. image() is in the
    // NON_PIXEL_SHADER_RESOURCE state before and after. The list's heaps, root signature and pipeline are changed.
    void record(ID3D12GraphicsCommandList *list, std::size_t eye, const MotionConstants &constants) const;

    // Two 16-bit floats for each pixel: how far to go from the pixel to where it was, in pixels, x to the right and y
    // down. Used by one eye after the other. nullptr before fit().
    ID3D12Resource *image() const {
        return image_.Get();
    }

    void stop();

  private:
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> signature_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap_;  // the two depth images to read, then the image to write
    Microsoft::WRL::ComPtr<ID3D12Resource> image_;
    UINT descriptorSize_ = 0;
    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;
};

}  // namespace dtvr::stereo
