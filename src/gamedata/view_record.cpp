// view_record.cpp - the numbers of the game's record of its view.
#include "gamedata/view_record.h"
#include <array>
#include <cstring>

namespace dtvr::gamedata {
namespace {

using Record = std::span<const std::byte, ViewRecord::kBytes>;

template <class Value>
Value load(Record record, std::size_t place) {
    Value value{};
    std::memcpy(&value, record.subspan(place, sizeof value).data(), sizeof value);
    return value;
}

Vector3 loadPlace(Record record, std::size_t place) {
    const auto numbers = load<std::array<double, 3>>(record, place);
    return {numbers[0], numbers[1], numbers[2]};
}

}  // namespace

std::optional<ViewNow> viewIn(Record record) {
    const auto target = load<std::uint8_t>(record, ViewRecord::kTargetAt);
    if (target < static_cast<std::uint8_t>(Followed::machine) || target > static_cast<std::uint8_t>(Followed::walker)) {
        return std::nullopt;
    }
    ViewNow view;
    view.followed = static_cast<Followed>(target);
    view.machine = load<std::int32_t>(record, ViewRecord::kIndexAt);
    view.chase = {.pivot = loadPlace(record, ViewRecord::kPivotAt),
                  .lookAt = loadPlace(record, ViewRecord::kLookAtAt),
                  .yaw = load<float>(record, ViewRecord::kYawAt),
                  .elevation = load<float>(record, ViewRecord::kElevationAt),
                  .distance = load<float>(record, ViewRecord::kDistanceAt),
                  .raise = load<float>(record, ViewRecord::kRaiseAt),
                  .lookUp = load<float>(record, ViewRecord::kLookUpAt),
                  .behindMachine = view.followed == Followed::machine};
    return view;
}

}  // namespace dtvr::gamedata
