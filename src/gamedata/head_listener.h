// head_listener.h - where the player's head is for the game's sound, how long that holds, and the game's camera with
// the head in its place. Pure code, for the hook on the sound (src/gamedata/sound_hook.cpp) and the tests.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace dtvr::gamedata {

// In the game's world, as its cameras have it.
struct HeadPose {
    std::array<double, 3> place{};  // metres
    float yaw = 0.0F;               // radians, positive to the right; 0 looks along -z
    float pitch = 0.0F;             // radians, positive upwards
    float roll = 0.0F;              // radians, positive to the left
};

// A camera of the game, as its sound update reads it through a pointer: 56 bytes (GameCamera in
// src/stereo/game_camera.h), aligned as the game's own are.
struct alignas(32) ListenerCamera {
    static constexpr std::size_t kGameBytes = 56;
    static constexpr std::size_t kYawAt = 0x20;
    static constexpr std::size_t kPitchAt = 0x24;
    static constexpr std::size_t kRollAt = 0x2C;
    std::array<std::byte, 64> bytes{};
};

// A copy of the game's camera, kGameBytes at that address, with the head's place and turn.
inline ListenerCamera withHead(const void *camera, const HeadPose &head) {
    ListenerCamera copy;
    std::memcpy(copy.bytes.data(), camera, ListenerCamera::kGameBytes);
    std::memcpy(copy.bytes.data(), head.place.data(), sizeof head.place);
    std::memcpy(&copy.bytes.at(ListenerCamera::kYawAt), &head.yaw, sizeof head.yaw);
    std::memcpy(&copy.bytes.at(ListenerCamera::kPitchAt), &head.pitch, sizeof head.pitch);
    std::memcpy(&copy.bytes.at(ListenerCamera::kRollAt), &head.roll, sizeof head.roll);
    return copy;
}

// The head as it was in the last frame in the headset. It holds for a moment only: through a slow frame or a picture
// the headset misses, so that the sound does not jump to the game's camera and back, but not through the loading of a
// site nor with the headset off.
class HeadListener {
  public:
    static constexpr std::uint64_t kHoldsMs = 500;

    void moved(const HeadPose &head, std::uint64_t nowMs) {
        head_ = head;
        movedAt_ = nowMs;
        known_ = true;
    }

    // Nullptr when there is none from the last moment. The clock is the one of moved().
    [[nodiscard]] const HeadPose *recent(std::uint64_t nowMs) const {
        return known_ && nowMs - movedAt_ <= kHoldsMs ? &head_ : nullptr;
    }

  private:
    HeadPose head_;
    std::uint64_t movedAt_ = 0;
    bool known_ = false;
};

}  // namespace dtvr::gamedata
