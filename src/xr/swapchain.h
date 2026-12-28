// swapchain.h - the images of one picture, an eye's or a panel's, that the OpenXR runtime shows.
#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

using SwapchainHandle = std::unique_ptr<std::remove_pointer_t<XrSwapchain>, Destroyer<&xrDestroySwapchain>>;

// Whether an image in this format can be shown as it is by a runtime that offers these: in the same order of channels,
// 8 bits each.
bool isOffered(DXGI_FORMAT source, std::span<const std::int64_t> offered);

class Swapchain {
  public:
    // Whether it has images like this one, in size and in the order of their channels.
    bool fits(const D3D12_RESOURCE_DESC &image) const;

    // Makes images like this one, in a format the runtime offers. The ones it had are destroyed: the graphics card must
    // be done with them. The log says the format.
    XrResult create(XrSession session, const D3D12_RESOURCE_DESC &image, std::span<const std::int64_t> offered);

    // The next image to draw into, in the RENDER_TARGET state; waits until the runtime is done with it.
    XrResult acquire(ID3D12Resource *&image);
    XrResult release();

    // Its images are the VR software's from here on, and are never destroyed: it does not answer.
    void letGo() {
        neverDestroy(swapchain_);
    }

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
