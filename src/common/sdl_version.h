// sdl_version.h - SDL's packed version number (what SDL_GetVersion returns) as text.
#pragma once
#include <format>
#include <string>

namespace dtvr {

// SDL_VERSIONNUM in SDL_version.h: major * 1000000 + minor * 1000 + micro.
constexpr int kSdlMajorFactor = 1000000;
constexpr int kSdlMinorFactor = 1000;

inline std::string sdlVersionText(int packed) {
    return std::format("{}.{}.{}", packed / kSdlMajorFactor, (packed / kSdlMinorFactor) % kSdlMinorFactor,
                       packed % kSdlMinorFactor);
}

}  // namespace dtvr
