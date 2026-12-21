// swapchain.h - the images of one picture, an eye's or a panel's, that the OpenXR runtime shows.
#pragma once
#include <cstdint>
#include <vector>
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

using SwapchainHandle = std::unique_ptr<std::remove_pointer_t<XrSwapchain>, Destroyer<&xrDestroySwapchain>>;

class Swapchain {
  public:
    // Images like this one, in size and in the order of their channels. Keeps the ones it has when they fit.
    XrResult fit(XrSession session, const D3D12_RESOURCE_DESC &image);

    // The next image to draw into, in the RENDER_TARGET state; waits until the runtime is done with it.
    XrResult acquire(ID3D12Resource *&image);
    XrResult release();

    // The whole of the last released image.
    XrSwapchainSubImage shown() const;

    // Whether an image was released since the images were made: the runtime shows the last one again as it is.
    bool holdsPicture() const {
        return holdsPicture_;
    }

  private:
    SwapchainHandle swapchain_;
    std::vector<XrSwapchainImageD3D12KHR> images_;
    std::int32_t width_ = 0;
    std::int32_t height_ = 0;
    DXGI_FORMAT source_ = DXGI_FORMAT_UNKNOWN;
    bool holdsPicture_ = false;
};

}  // namespace dtvr::xr
