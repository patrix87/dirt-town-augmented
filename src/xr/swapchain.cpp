// swapchain.cpp - creating and cycling the images of one picture.
#include "xr/swapchain.h"
#include <algorithm>
#include <array>
#include <string_view>
#include "mod/log.h"

namespace dtvr::xr {
namespace {

// The formats an image can be copied into as it is. The game's bytes are sRGB values, whether its format says so or
// not, so the runtime must take them as sRGB: its linear formats would show them too bright.
std::array<DXGI_FORMAT, 2> formatsFor(DXGI_FORMAT source) {
    const bool blueFirst = source == DXGI_FORMAT_B8G8R8A8_UNORM || source == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
                           source == DXGI_FORMAT_B8G8R8A8_TYPELESS;
    if (blueFirst) {
        return {DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM};
    }
    return {DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM};
}

constexpr std::string_view nameOf(std::int64_t format) {
    switch (format) {
        case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            return "R8G8B8A8_UNORM_SRGB";
        case DXGI_FORMAT_R8G8B8A8_UNORM:
            return "R8G8B8A8_UNORM";
        case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
            return "B8G8R8A8_UNORM_SRGB";
        default:
            return "B8G8R8A8_UNORM";
    }
}

}  // namespace

bool isOffered(DXGI_FORMAT source, std::span<const std::int64_t> offered) {
    const auto formats = formatsFor(source);
    return std::ranges::find_first_of(formats, offered) != formats.end();
}

bool Swapchain::fits(const D3D12_RESOURCE_DESC &image) const {
    return swapchain_ && static_cast<std::int32_t>(image.Width) == width_ &&
           static_cast<std::int32_t>(image.Height) == height_ && image.Format == source_;
}

XrResult Swapchain::create(XrSession session, const D3D12_RESOURCE_DESC &image, std::span<const std::int64_t> offered) {
    const auto width = static_cast<std::int32_t>(image.Width);
    const auto height = static_cast<std::int32_t>(image.Height);
    swapchain_.reset();
    holdsPicture_ = false;
    const auto formats = formatsFor(image.Format);
    const auto format = std::ranges::find_first_of(formats, offered);
    if (format == formats.end()) {
        log::info("headset: it takes no pictures in the format {} of the game's", static_cast<int>(image.Format));
        return XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED;
    }
    XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
    info.format = *format;
    info.sampleCount = 1;
    info.width = static_cast<std::uint32_t>(width);
    info.height = static_cast<std::uint32_t>(height);
    info.faceCount = 1;
    info.arraySize = 1;
    info.mipCount = 1;
    XrSwapchain created = XR_NULL_HANDLE;
    XrResult result = xrCreateSwapchain(session, &info, &created);
    if (XR_FAILED(result)) {
        return result;
    }
    swapchain_.reset(created);
    std::uint32_t count = 0;
    result = xrEnumerateSwapchainImages(created, 0, &count, nullptr);
    images_.assign(count, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
    if (XR_SUCCEEDED(result)) {
        result = xrEnumerateSwapchainImages(created, count, &count,
                                            reinterpret_cast<XrSwapchainImageBaseHeader *>(images_.data()));
    }
    width_ = width;
    height_ = height;
    source_ = image.Format;
    log::info("headset: {} images of {} x {} pixels, {}", count, width, height, nameOf(*format));
    return result;
}

XrResult Swapchain::acquire(ID3D12Resource *&image) {
    std::uint32_t index = 0;
    XrResult result = xrAcquireSwapchainImage(swapchain_.get(), nullptr, &index);
    if (XR_SUCCEEDED(result)) {
        XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
        wait.timeout = XR_INFINITE_DURATION;
        result = xrWaitSwapchainImage(swapchain_.get(), &wait);
    }
    if (XR_SUCCEEDED(result) && index < images_.size()) {
        image = images_[index].texture;
    }
    return result;
}

XrResult Swapchain::release() {
    const XrResult result = xrReleaseSwapchainImage(swapchain_.get(), nullptr);
    holdsPicture_ = holdsPicture_ || XR_SUCCEEDED(result);
    return result;
}

XrSwapchainSubImage Swapchain::shown() const {
    return {.swapchain = swapchain_.get(),
            .imageRect = {.offset = {0, 0}, .extent = {width_, height_}},
            .imageArrayIndex = 0};
}

}  // namespace dtvr::xr
