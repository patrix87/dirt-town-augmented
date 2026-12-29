// head_listener.h - where the player's head is for the game's sound, how long that holds, and the game's camera with
// the head in its place. Pure code, for the hook on the sound (src/gamedata/sound_hook.cpp) and the tests.
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace dtvr::gamedata {

// In the game's world, as its cameras have it.
struct HeadPose {
    std::array<double, 3> place{};  // metres
    float yaw = 0.0F;               // radians, positive to the right; 0 looks along -z
    float pitch = 0.0F;             // radians, positive upwards
    float roll = 0.0F;              // radians, positive to the left
    // Set where the place goes along with the game's own camera: that camera's as the place was worked out, metres.
    std::optional<std::array<double, 3>> besideCamera = std::nullopt;
};

// On the dirt bike and the snowmobile: heard with the head's turn from as far behind the head, and as high, as the
// game's own camera is from it, metres (product owner, 2026-12-29: a knock that repeats, "much louder with that feature
// on"). The game makes a sound as much louder as it is nearer, and from the rider's eyes the bike's own were a few
// times nearer than in the game. So they are as loud as there, and in the middle however the head turns, while all
// around still turns with it. A few sums.
inline HeadPose heardFromBehind(const HeadPose &head, const std::array<double, 3> &camera) {
    const double back = std::hypot(camera[0] - head.place[0], camera[2] - head.place[2]);
    const double yaw = head.yaw;
    HeadPose behind = head;
    behind.place = {head.place[0] - std::sin(yaw) * back, camera[1], head.place[2] + std::cos(yaw) * back};
    behind.besideCamera = camera;
    return behind;
}

// A camera of the game, as its sound update reads it through a pointer: 56 bytes (GameCamera in
// src/stereo/game_camera.h), aligned as the game's own are.
struct alignas(32) ListenerCamera {
    static constexpr std::size_t kGameBytes = 56;
    static constexpr std::size_t kYawAt = 0x20;
    static constexpr std::size_t kPitchAt = 0x24;
    static constexpr std::size_t kRollAt = 0x2C;
    std::array<std::byte, 64> bytes{};
};

// Where the pose is, now that the game's own camera is there. The pose is a frame old: beside that camera it moves with
// it, so that a fast bike does not get away from it by another way in each frame. Not with a jump of the camera's, as
// it looks behind: the pose is right again a frame later.
inline std::array<double, 3> placeNow(const HeadPose &head, const std::array<double, 3> &camera) {
    constexpr double kJump = 3.0;  // metres in a frame: 40 m/s at 14 frames a second
    if (!head.besideCamera) {
        return head.place;
    }
    const std::array<double, 3> &then = *head.besideCamera;
    const std::array<double, 3> moved{camera[0] - then[0], camera[1] - then[1], camera[2] - then[2]};
    if (std::hypot(moved[0], moved[1], moved[2]) > kJump) {
        return head.place;
    }
    return {head.place[0] + moved[0], head.place[1] + moved[1], head.place[2] + moved[2]};
}

// A copy of the game's camera, kGameBytes at that address, with the head's place and turn.
inline ListenerCamera withHead(const void *camera, const HeadPose &head) {
    ListenerCamera copy;
    std::memcpy(copy.bytes.data(), camera, ListenerCamera::kGameBytes);
    std::array<double, 3> place{};
    std::memcpy(place.data(), camera, sizeof place);
    place = placeNow(head, place);
    std::memcpy(copy.bytes.data(), place.data(), sizeof place);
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
