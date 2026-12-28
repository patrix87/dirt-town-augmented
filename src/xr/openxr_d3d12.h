// openxr_d3d12.h - OpenXR's headers, set up for Direct3D 12, and owning handles for its objects.
#pragma once
#include <memory>
#include <type_traits>
#include <windows.h>
#include <d3d12.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

namespace dtvr::xr {

template <auto Destroy>
struct Destroyer {
    template <class Object>
    void operator()(Object *handle) const {
        static_cast<void>(Destroy(handle));  // nothing can be done when it fails
    }
};

using InstanceHandle = std::unique_ptr<std::remove_pointer_t<XrInstance>, Destroyer<&xrDestroyInstance>>;
using SessionHandle = std::unique_ptr<std::remove_pointer_t<XrSession>, Destroyer<&xrDestroySession>>;
using SpaceHandle = std::unique_ptr<std::remove_pointer_t<XrSpace>, Destroyer<&xrDestroySpace>>;

// The object is left to the VR software for good, which does not answer and may still use it.
template <class Handle>
void neverDestroy(Handle &handle) {
    // NOLINTNEXTLINE(bugprone-unused-return-value): it leaks on purpose, destroying it would wait for that software
    static_cast<void>(handle.release());
}

}  // namespace dtvr::xr
