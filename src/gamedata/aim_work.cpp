// aim_work.cpp - the game's function that works out what its aim meets, called for the chain.
#include "gamedata/aim_work.h"
#include <cmath>
#include <cstring>
#include "common/aim_spot.h"

namespace dtvr::gamedata {
namespace {

// The game moves its records 32 bytes at a time.
constexpr std::size_t kRecordAlignment = 32;
constexpr std::size_t kRecordRoom = 0x200;  // bytes: more than it fills, should the game's next version fill more
static_assert(kRecordRoom >= kAimRecordBytes);
// In the record: the machine the ray meets, an int32, -1 for none, and a byte for a tree.
constexpr std::size_t kMachineAt = 0x70;
constexpr std::size_t kTreeAt = 0x74;
constexpr float kLongestReachM = 100.0F;  // no arm's: more is not the setting

template <class Value>
Value readAt(const void *from, std::size_t place) {
    Value value{};
    std::memcpy(&value, static_cast<const std::byte *>(from) + place, sizeof value);
    return value;
}

template <class Value>
void writeAt(void *into, std::size_t place, const Value &value) {
    std::memcpy(static_cast<std::byte *>(into) + place, &value, sizeof value);
}

}  // namespace

bool AimWork::find(const Program &program, std::size_t setter) {
    places_ = findAimWork(program, setter);
    if (places_) {
        auto *function = const_cast<std::byte *>(&program.bytes[places_->function]);
        work_ = reinterpret_cast<Work>(function);
    }
    return places_.has_value();
}

std::int32_t AimWork::toolIn(const void *world) const {
    return places_ ? readAt<std::int32_t>(world, places_->tool) : static_cast<std::int32_t>(HandTool::none);
}

std::optional<ChainAim> AimWork::chainAim(void *world) const {
    if (!places_) {
        return std::nullopt;
    }
    const AimWorkPlaces &places = *places_;
    const auto reach = readAt<float>(world, places.chainReach);
    if (!std::isfinite(reach) || reach <= 0.0F || reach > kLongestReachM) {
        return std::nullopt;
    }
    const auto tool = readAt<std::int32_t>(world, places.tool);
    const auto sprayReach = readAt<float>(world, places.sprayReach);
    alignas(kRecordAlignment) std::array<std::byte, kRecordRoom> record{};
    writeAt(world, places.tool, static_cast<std::int32_t>(HandTool::spray));
    writeAt(world, places.sprayReach, reach);
    work_(record.data(), world);
    writeAt(world, places.sprayReach, sprayReach);
    writeAt(world, places.tool, tool);

    ChainAim aim{.reachM = reach, .point = std::nullopt, .onObject = false};
    const auto point = readAt<WorldPoint>(record.data(), kAimRecordPointAt);
    if (record.front() == std::byte{1} && std::isfinite(point[0]) && std::isfinite(point[1]) &&
        std::isfinite(point[2])) {
        aim.point = point;
        aim.onObject =
            readAt<std::int32_t>(record.data(), kMachineAt) >= 0 || readAt<std::uint8_t>(record.data(), kTreeAt) != 0;
    }
    return aim;
}

}  // namespace dtvr::gamedata
