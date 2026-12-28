// spatial_audio.cpp - give the game's sound update a private camera facing between the eyes.
#include "stereo/spatial_audio.h"
#include <cstring>
#include <windows.h>
#include <MinHook.h>
#include "mod/log.h"
#include "stereo/game_code.h"

namespace dtvr::stereo {
namespace {

using Update = std::uint64_t (*)(void *, void *, const GameCamera *, float);

struct Listener {
    Update original = nullptr;
    void *target = nullptr;
    bool enabled = false;
    bool failed = false;
    SRWLOCK lock = SRWLOCK_INIT;
    Rotation direction{};
    ULONGLONG updated = 0;
};

Listener &listener() {
    static Listener state;
    return state;
}

// Game sound update, before voices are mixed. Never wait for the renderer or reuse a pose through a loading screen.
std::uint64_t update(void *audio, void *world, const GameCamera *camera, float seconds) {
    Listener &state = listener();
    GameCamera copy{};
    if (camera != nullptr && TryAcquireSRWLockShared(&state.lock) != 0) {
        const Rotation direction = state.direction;
        const ULONGLONG updated = state.updated;
        ReleaseSRWLockShared(&state.lock);
        constexpr ULONGLONG kMaxAgeMs = 150;  // allow a slow frame, then fall back
        if (updated != 0 && GetTickCount64() - updated <= kMaxAgeMs) {
            std::memcpy(&copy, camera, kGameCameraBytes);
            turnTo(copy, direction);
            if (plausible(copy)) {
                camera = &copy;
            }
        }
    }
    return state.original != nullptr ? state.original(audio, world, camera, seconds) : 0;
}

// Steam build 27535554. Check the function boundary, stack allocation and all three loads from the camera in r13.
void *soundUpdate() {
    auto *image = reinterpret_cast<std::byte *>(GetModuleHandleW(nullptr));
    if (!image) {
        return nullptr;
    }
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(image);
    const auto *headers = reinterpret_cast<const IMAGE_NT_HEADERS *>(image + dos->e_lfanew);
    constexpr DWORD kTimestamp = 0x6b26da3e;
    constexpr DWORD kImageBytes = 0x2305000;
    constexpr DWORD kUpdate = 0xbb2720;
    constexpr DWORD kYaw = 0xbb2811;
    constexpr DWORD kRoll = 0xbb2828;
    constexpr DWORD kPitch = 0xbb2849;
    if (headers->FileHeader.TimeDateStamp != kTimestamp || headers->OptionalHeader.SizeOfImage != kImageBytes) {
        return nullptr;
    }
    const auto matches = [image]<std::size_t N>(DWORD offset, const char (&bytes)[N]) {
        return std::memcmp(image + offset, bytes, N - 1) == 0;
    };
    auto *entry = image + kUpdate;
    constexpr std::array<unsigned char, 7> kPrologue{0x41, 0x57, 0xb8, 0x28, 0x38, 0, 0};
    if (gameFunctionAt(entry) != entry || std::memcmp(entry, kPrologue.data(), kPrologue.size()) != 0 ||
        !matches(kYaw, "\xc4\xc1\x7a\x10\x45\x20") || !matches(kRoll, "\xc4\xc1\x7a\x10\x45\x2c") ||
        !matches(kPitch, "\xc4\xc1\x7a\x10\x45\x24")) {
        return nullptr;
    }
    return entry;
}

// Render thread, only on changes. Retain the trampoline across toggles for calls already in flight.
bool switchListener(Listener &state, bool enable) {
    MH_STATUS status = MH_OK;
    if (!state.target) {
        state.target = soundUpdate();
        if (!state.target) {
            log::write("Spatial Audio unavailable: unrecognised game sound update");
            return false;
        }
        void *original = nullptr;
        status = MH_CreateHook(state.target, reinterpret_cast<void *>(&update), &original);
        state.original = reinterpret_cast<Update>(original);
    }
    if (status == MH_OK) {
        status = enable ? MH_EnableHook(state.target) : MH_DisableHook(state.target);
    }
    if (status != MH_OK) {
        log::info("Spatial Audio unavailable: {}", MH_StatusToString(status));
        return false;
    }
    state.enabled = enable;
    return true;
}
}  // namespace

void spatialAudio(const std::array<EyeCamera, 2> *eyes) {
    Listener &state = listener();
    const bool enable = eyes != nullptr;
    if (state.failed || (!enable && !state.enabled)) {
        return;
    }
    if (TryAcquireSRWLockExclusive(&state.lock) != 0) {
        if (eyes) {
            state.direction = listenerTurn(*eyes);
        }
        state.updated = enable ? GetTickCount64() : 0;
        ReleaseSRWLockExclusive(&state.lock);
    }
    if (state.enabled != enable) {
        state.failed = !switchListener(state, enable);
    }
}

}  // namespace dtvr::stereo
