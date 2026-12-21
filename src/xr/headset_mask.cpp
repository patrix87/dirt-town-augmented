// headset_mask.cpp - the part of each eye's picture that the headset's lenses never show, from OpenXR's visibility mask
// (XR_KHR_visibility_mask). Without it, or when a call fails, there is none, and all of each picture is drawn.
#include <algorithm>
#include <string_view>
#include <vector>
#include "mod/log.h"
#include "xr/headset.h"

namespace dtvr::xr {

// Whether the OpenXR runtime has an extension; asked before there is an instance.
bool Headset::runtimeOffers(const char *extension) {
    std::uint32_t count = 0;
    if (XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr, 0, &count, nullptr)) || count == 0) {
        return false;
    }
    std::vector<XrExtensionProperties> offered(count, {XR_TYPE_EXTENSION_PROPERTIES});
    if (XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr, count, &count, offered.data()))) {
        return false;
    }
    offered.resize(std::min<std::size_t>(count, offered.size()));
    return std::ranges::any_of(offered, [extension](const XrExtensionProperties &properties) {
        return std::string_view(properties.extensionName) == extension;
    });
}

void Headset::findHiddenAreaFunction() {
    if (!check(xrGetInstanceProcAddr(instance_.get(), "xrGetVisibilityMaskKHR",
                                     reinterpret_cast<PFN_xrVoidFunction *>(&getHiddenArea_)),
               "xrGetInstanceProcAddr (the lenses' hidden area)")) {
        getHiddenArea_ = nullptr;
    }
}

// When the session begins, and whenever the runtime says an area has changed. A call that fails ends it for the
// session: all of each picture is drawn again.
void Headset::fetchHiddenAreas() {
    if (getHiddenArea_ == nullptr) {
        return;
    }
    for (std::size_t eye = 0; eye < hidden_.size(); eye++) {
        if (!fetchHiddenArea(eye)) {
            log::write("headset: the lenses' hidden area is not known; all of each picture is drawn");
            getHiddenArea_ = nullptr;
            for (std::vector<ViewPoint> &area : hidden_) {
                area.clear();
            }
            break;
        }
    }
    hiddenVersion_++;
    if (getHiddenArea_ != nullptr) {
        log::info("headset: the lenses hide {} and {} triangles of the eyes' pictures", hidden_[0].size() / 3,
                  hidden_[1].size() / 3);
    }
}

// OpenXR gives corners and, for each triangle, the numbers of its three. Asked twice: for the sizes, then the mesh.
bool Headset::fetchHiddenArea(std::size_t eye) {
    constexpr XrViewConfigurationType kStereo = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    constexpr XrVisibilityMaskTypeKHR kHidden = XR_VISIBILITY_MASK_TYPE_HIDDEN_TRIANGLE_MESH_KHR;
    const auto index = static_cast<std::uint32_t>(eye);
    XrVisibilityMaskKHR mask{XR_TYPE_VISIBILITY_MASK_KHR};
    if (!check(getHiddenArea_(session_.get(), kStereo, index, kHidden, &mask), "xrGetVisibilityMaskKHR")) {
        return false;
    }
    std::vector<XrVector2f> corners(mask.vertexCountOutput);
    std::vector<std::uint32_t> indices(mask.indexCountOutput);
    mask.vertexCapacityInput = mask.vertexCountOutput;
    mask.vertices = corners.data();
    mask.indexCapacityInput = mask.indexCountOutput;
    mask.indices = indices.data();
    std::vector<ViewPoint> &area = hidden_.at(eye);
    area.clear();
    if (corners.empty() || indices.empty()) {
        return true;  // this headset hides nothing
    }
    if (!check(getHiddenArea_(session_.get(), kStereo, index, kHidden, &mask), "xrGetVisibilityMaskKHR")) {
        return false;
    }
    indices.resize(std::min<std::size_t>(mask.indexCountOutput, indices.size()) / 3 * 3);
    corners.resize(std::min<std::size_t>(mask.vertexCountOutput, corners.size()));
    area.reserve(indices.size());
    for (const std::uint32_t corner : indices) {
        if (corner >= corners.size()) {
            log::write("headset: the runtime's hidden area names a corner it does not have");
            area.clear();
            return false;
        }
        area.push_back({.x = corners[corner].x, .y = corners[corner].y});
    }
    return true;
}

}  // namespace dtvr::xr
