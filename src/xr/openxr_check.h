// openxr_check.h - whether an OpenXR call succeeded, said in the log with the error's name when it did not.
#pragma once
#include "xr/openxr_d3d12.h"

namespace dtvr::xr {

// call: its name, and what the player may do about it. instance: XR_NULL_HANDLE before there is one. From any thread
// that may use the instance.
bool check(XrInstance instance, XrResult result, const char *call);

}  // namespace dtvr::xr
