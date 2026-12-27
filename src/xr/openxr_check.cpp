// openxr_check.cpp - the names of OpenXR's errors, as the runtime tells them.
#include "xr/openxr_check.h"
#include <array>
#include "mod/log.h"

namespace dtvr::xr {

bool check(XrInstance instance, XrResult result, const char *call) {
    if (XR_SUCCEEDED(result)) {
        return true;
    }
    std::array<char, XR_MAX_RESULT_STRING_SIZE> name{};
    if (instance == XR_NULL_HANDLE || XR_FAILED(xrResultToString(instance, result, name.data())) ||
        name.front() == '\0') {
        log::info("headset: {} failed (result {})", call, static_cast<int>(result));
    } else {
        log::info("headset: {} failed ({})", call, name.data());
    }
    return false;
}

}  // namespace dtvr::xr
