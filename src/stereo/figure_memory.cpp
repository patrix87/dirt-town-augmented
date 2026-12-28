// figure_memory.cpp - finding and reading the figure in the game's memory. It is only read with a Windows function that
// fails, instead of crashing, where the game has given memory back.
#include "stereo/figure_memory.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string_view>
#include <utility>
#include <windows.h>
#include "mod/log.h"
#include "stereo/figure_finder.h"

namespace dtvr::stereo {
namespace {

constexpr std::size_t kPartBytes = std::size_t{4} << 20U;  // memory searched in a frame

constexpr int kConfirmed = 20;       // frames
constexpr double kSamePlace = 1e-4;  // metres

// As the game keeps it (seen 2026-12-17): the figure's three axes, each with a fourth number, then something else of 16
// bytes, then the place in the world.
struct Layout {
    std::array<std::array<float, 4>, 3> axes;
    std::array<float, 4> other;
    std::array<double, 3> place;
};

constexpr std::size_t kPlaceAt = offsetof(Layout, place);
static_assert(kPlaceAt == gamedata::kDrawPlaceAt, "a figure in the draw list has the same layout");

std::string_view nameOf(Role role) {
    return role == Role::driver ? "seat" : "walker";
}

std::size_t readMemory(std::uint64_t from, void *into, std::size_t size) {
    SIZE_T got = 0;
    // NOLINTNEXTLINE(performance-no-int-to-ptr): an address worked out from a search
    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(from), into, size, &got);
    return got;
}

std::optional<Pose> figureAt(std::uint64_t placeAddress) {
    Layout layout{};
    if (readMemory(placeAddress - kPlaceAt, &layout, sizeof layout) != sizeof layout) {
        return std::nullopt;
    }
    const auto axis = [&layout](std::size_t index) {
        const std::array<float, 4> &values = layout.axes.at(index);
        return Vector3{values[0], values[1], values[2]};
    };
    return figurePose({layout.place[0], layout.place[1], layout.place[2]}, axis(0), axis(1), axis(2));
}

// Memory a program keeps its data in: not its files, and not the graphics card's, which is very slow to read.
bool holdsData(const MEMORY_BASIC_INFORMATION &region) {
    constexpr DWORD kNot = PAGE_GUARD | PAGE_WRITECOMBINE | PAGE_NOCACHE;
    return region.State == MEM_COMMIT && region.Type == MEM_PRIVATE && (region.Protect & PAGE_READWRITE) != 0 &&
           (region.Protect & kNot) == 0;
}

}  // namespace

std::optional<MemoryRange> drawListIn(const void *world, const gamedata::DrawListPlaces &places) {
    // Far more than the game draws: its scenes have hundreds of things in the list.
    constexpr std::int64_t kMostEntries = 1'048'576;  // 2 to the 20th
    const auto from = reinterpret_cast<std::uint64_t>(world);
    std::uint64_t list = 0;
    std::int64_t count = 0;
    if (readMemory(from + places.list, &list, sizeof list) != sizeof list ||
        readMemory(from + places.count, &count, sizeof count) != sizeof count || list == 0 || count <= 0 ||
        count > kMostEntries) {
        return std::nullopt;
    }
    return MemoryRange{.from = list, .bytes = static_cast<std::size_t>(count) * gamedata::kDrawEntryBytes};
}

std::optional<std::uint64_t> listedFigure(const void *world, const gamedata::DrawListPlaces &list,
                                          const gamedata::FigurePlaces &figures) {
    constexpr std::int64_t kMostFigures = 256;  // far more than the game draws at once
    constexpr std::size_t kNumbers = gamedata::kFigureRecordBytes / sizeof(std::int64_t);
    static_assert(gamedata::kFigureWalkerAt == 0 && gamedata::kFigureEntryAt == sizeof(std::int64_t));
    const auto from = reinterpret_cast<std::uint64_t>(world);
    const std::optional<MemoryRange> entries = drawListIn(world, list);
    std::int32_t player = 0;
    std::uint64_t table = 0;
    std::int64_t count = 0;
    if (!entries || readMemory(from + figures.player, &player, sizeof player) != sizeof player ||
        readMemory(from + figures.table, &table, sizeof table) != sizeof table ||
        readMemory(from + figures.table + sizeof table, &count, sizeof count) != sizeof count || table == 0 ||
        count <= 0 || count > kMostFigures) {
        return std::nullopt;
    }
    std::array<std::int64_t, kMostFigures * kNumbers> records{};
    const std::size_t bytes = static_cast<std::size_t>(count) * gamedata::kFigureRecordBytes;
    if (readMemory(table, records.data(), bytes) != bytes) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(count); i++) {
        const std::int64_t entry = records.at(i * kNumbers + 1);
        if (records.at(i * kNumbers) != player) {
            continue;
        }
        const auto offset = static_cast<std::size_t>(entry) * gamedata::kDrawEntryBytes;
        return entry >= 0 && offset < entries->bytes ? std::optional(entries->from + offset + gamedata::kDrawPlaceAt)
                                                     : std::nullopt;
    }
    return std::nullopt;
}

std::optional<Ride> rideOn(const void *world, const gamedata::DrawListPlaces &list, const gamedata::RidePlaces &rides,
                           std::int32_t machine) {
    constexpr std::size_t kMostRides = 64;  // far more than a site has
    constexpr std::size_t kNumbers = gamedata::kRideRecordBytes / sizeof(std::int64_t);
    const auto from = reinterpret_cast<std::uint64_t>(world);
    const std::optional<MemoryRange> entries = drawListIn(world, list);
    std::array<std::uint64_t, 2> table{};  // the pointer, then the count
    if (!entries || readMemory(from + rides.table, table.data(), sizeof table) != sizeof table || table[0] == 0 ||
        table[1] == 0 || table[1] > kMostRides) {
        return std::nullopt;
    }
    std::array<std::int64_t, kMostRides * kNumbers> records{};
    const std::size_t count = static_cast<std::size_t>(table[1]);
    const std::size_t bytes = count * gamedata::kRideRecordBytes;
    if (readMemory(table[0], records.data(), bytes) != bytes) {
        return std::nullopt;
    }
    const std::span<const std::int64_t> read = std::span(records).first(count * kNumbers);
    if (!gamedata::isRideIn(read, machine)) {
        return std::nullopt;
    }
    const std::optional<std::int64_t> entry = gamedata::riderEntryIn(read, machine);
    const std::size_t offset = static_cast<std::size_t>(entry.value_or(0)) * gamedata::kDrawEntryBytes;
    const bool listed = entry && offset < entries->bytes;
    return Ride{.rider = listed ? figureAt(entries->from + offset + gamedata::kDrawPlaceAt) : std::nullopt};
}

std::optional<Pose> FigureMemory::listedWalker() const {
    return role_ == Role::walker && listed_ && !listedGivenUp_ ? figureAt(*listed_) : std::nullopt;
}

std::optional<Pose> FigureMemory::read(const Pose &gameCamera, const std::optional<Pose> &last) {
    const bool checked = std::exchange(checked_, false);
    counted_ = false;
    if (listed_ && listedTrusted_) {
        if (const std::optional<Pose> figure = figureAt(*listed_);
            figure && offRole(role_, *figure, gameCamera, last)) {
            if (!std::exchange(reading_, true)) {
                log::info("stereo: the {} is read from the game's table of figures", nameOf(role_));
            }
            return figure;
        }
    }
    std::optional<Pose> best;
    std::uint64_t bestAddress = 0;
    for (Place &place : places_) {
        place.figure = figureAt(place.address);
        // A place with the figure of the frame before is right too while nothing moves. It shows as soon as something
        // does, when the drawing is there to compare it with.
        const bool trusted = place.moving >= kConfirmed || (place.right >= kConfirmed && checked);
        if (!best && trusted && place.figure && offRole(role_, *place.figure, gameCamera, last)) {
            best = place.figure;
            bestAddress = place.address;
        }
    }
    if (best && !std::exchange(reading_, true)) {
        // The address, to compare with the player's machine in the log (docs/game-memory.md).
        log::info("stereo: the {} is read from the game's memory, at {:#x}", nameOf(role_), bestAddress);
    }
    return best;
}

void FigureMemory::learn(const Pose &figure, const std::optional<MemoryRange> &drawList) {
    if (std::exchange(reading_, false)) {
        log::info("stereo: the {} is asked from the game's renderer", nameOf(role_));
    }
    keepRight(figure);
    countRight(figure);
    // The game's list of what it draws holds the figure (docs/game-memory.md): a few hundred kilobytes, where all the
    // memory is gigabytes, searched 4 MB a frame for seconds after a map loads or in a new kind of machine.
    if (places_.empty() && drawList) {
        searchPart(drawList->from, std::min(drawList->bytes, kPartBytes), figure);
    }
    if (places_.empty()) {
        search(figure);
    }
}

void FigureMemory::check(const Pose &drawn) {
    checkListed(drawn);
    checked_ = true;
    keepRight(drawn);
    if (!counted_) {
        countRight(drawn);  // otherwise it was counted when the figure was learned
    }
}

// The table's entry is this frame's, never a copy from the frame before: one frame in which it is the drawn figure is
// enough to read it.
void FigureMemory::checkListed(const Pose &drawn) {
    constexpr int kMostWrong = 30;  // frames, before it was right once
    const std::optional<std::uint64_t> listed = std::exchange(listed_, std::nullopt);
    if (!listed || listedGivenUp_) {
        return;
    }
    const std::optional<Pose> figure = figureAt(*listed);
    const bool right = figure && isSame(*figure, drawn);
    if (right && !listedEverRight_) {
        log::info("stereo: the {} is in the game's table of figures", nameOf(role_));
    }
    listedTrusted_ = right;
    listedEverRight_ = listedEverRight_ || right;
    listedWrong_ = right ? 0 : listedWrong_ + 1;
    if (!listedEverRight_ && listedWrong_ >= kMostWrong) {
        listedGivenUp_ = true;
        log::info("stereo: the {} is not in the game's table of figures; it is looked for in the draw list",
                  nameOf(role_));
    }
}

void FigureMemory::countRight(const Pose &figure) {
    counted_ = true;
    const bool moved = known_ && !isSame(*known_, figure);
    known_ = figure;
    for (Place &place : places_) {
        place.right++;
        place.moving += moved ? 1 : 0;
    }
}

void FigureMemory::keepRight(const Pose &figure) {
    constexpr std::uint64_t kAround = std::uint64_t{2} << 20U;  // bytes, half of what is searched in a frame
    constexpr std::uint64_t kPage = 4096;
    if (places_.empty()) {
        return;
    }
    // When the game puts its list in another order, the figure is still close by.
    const std::uint64_t address = places_.front().address;
    searchedTo_ = address > kAround ? (address - kAround) / kPage * kPage : 0;
    std::erase_if(places_, [&figure](const Place &place) { return !place.figure || !isSame(*place.figure, figure); });
}

void FigureMemory::leave() {
    listed_.reset();
    listedTrusted_ = false;
    known_.reset();
    reading_ = false;
    searches_ = 0;
}

// A part of the memory in each frame, with the figure of that frame: all of it at once takes an eighth of a second.
void FigureMemory::search(const Pose &figure) {
    constexpr std::uint64_t kEnd = 0x7FFF'FFFF'0000;  // of a program's memory
    constexpr int kMostSearches = 3;
    if (searches_ >= kMostSearches) {
        return;
    }
    // Regions looked at in a frame, data or not: the regions without data took no part of kPartBytes, so a game with
    // many of them could ask Windows thousands of times in one frame.
    constexpr int kMostRegions = 256;
    std::size_t left = kPartBytes;
    for (int regions = 0; left > 0 && regions < kMostRegions; regions++) {
        MEMORY_BASIC_INFORMATION region{};
        // NOLINTNEXTLINE(performance-no-int-to-ptr): the next address to look at
        const auto *const next = reinterpret_cast<const void *>(searchedTo_);
        if (searchedTo_ >= kEnd || VirtualQuery(next, &region, sizeof region) == 0) {
            searchedTo_ = 0;
            searches_++;
            if (searches_ == kMostSearches) {
                log::info("stereo: the {} was not found in the game's memory", nameOf(role_));
            }
            return;
        }
        const std::uint64_t end = reinterpret_cast<std::uint64_t>(region.BaseAddress) + region.RegionSize;
        if (!holdsData(region)) {
            searchedTo_ = end;
            continue;
        }
        const std::size_t size = std::min<std::uint64_t>(end - searchedTo_, left);
        searchPart(searchedTo_, size, figure);
        searchedTo_ += size;
        left -= size;
    }
}

void FigureMemory::searchPart(std::uint64_t from, std::size_t size, const Pose &figure) {
    // Made once at its largest: growing it again would fill it with zeros in every frame of a search.
    constexpr std::size_t kPartDoubles = kPartBytes / sizeof(double);
    if (part_.size() < kPartDoubles) {
        part_.resize(kPartDoubles);
    }
    const std::size_t wanted = std::min(size, kPartBytes) / sizeof(double) * sizeof(double);
    const std::size_t count = readMemory(from, part_.data(), wanted) / sizeof(double);
    for (std::size_t i = 0; i < count; i++) {
        if (std::fabs(part_[i] - figure.place.x) < kSamePlace) {
            const std::uint64_t address = from + i * sizeof(double);
            const std::optional<Pose> found = figureAt(address);
            if (found && isSame(*found, figure)) {
                places_.push_back({.address = address, .figure = found});
                searches_ = 0;
            }
        }
    }
}

}  // namespace dtvr::stereo
