// player_machine.cpp - reading the player's machine from the game's world, with every pointer checked first.
#include "gamedata/player_machine.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <windows.h>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// A machine's name: a pointer to its letters, then their count. Read so by the game's F8 dump (build 27366926, at
// 0x111867a in dirttown.exe), which writes the name as the machine's class without its number.
constexpr std::size_t kNameAt = 8;
constexpr std::size_t kNameSizeAt = 16;
constexpr std::size_t kPointerBytes = 8;
constexpr std::size_t kMostMachines = 100000;  // far more than a map has; more means the list is not one

template <class Value>
Value load(const std::byte *place) {
    Value value{};
    std::memcpy(&value, place, sizeof value);
    return value;
}

const std::byte *loadPointer(const std::byte *place) {
    const std::byte *pointer = nullptr;
    std::memcpy(static_cast<void *>(&pointer), place, sizeof pointer);
    return pointer;
}

// Whether these bytes of the game's memory can be read. A system call: only when a pointer changes.
bool readable(const void *place, std::size_t bytes) {
    MEMORY_BASIC_INFORMATION info{};
    if (place == nullptr || VirtualQuery(place, &info, sizeof info) == 0 || info.State != MEM_COMMIT) {
        return false;
    }
    constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                                PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if ((info.Protect & kReadable) == 0 || (info.Protect & PAGE_GUARD) != 0) {
        return false;
    }
    const auto end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return reinterpret_cast<std::uintptr_t>(place) + bytes <= end;
}

}  // namespace

void PlayerMachine::find() {
    places_ = findPlayerPlaces(gameProgram());
    if (!places_) {
        log::write("the game's check whether the player walks was not found; every machine has one eye offset, and the "
                   "camera tells the cab view");
        return;
    }
    log::info("the player's machine is at {:#x}, {:#x} and {:#x} in the game's world", places_->controls,
              places_->index, places_->machines);
    const Program program = gameProgram();
    view_ = findViewPlace(program, places_->controls);
    record_ = findViewRecord(program);
    if (record_) {
        log::info("the game's record of its view is at {:#x} in the game's world", *record_);
    } else {
        log::write(
            "the game's record of its view was not found; getting in, the player changes the view to the cab themselves");
    }
    if (view_) {
        log::info("the game's view is at {:#x} in the game's world", *view_);
    } else {
        log::write("the game's view was not found in its code; the cab view is known by the camera");
    }
}

std::string_view PlayerMachine::read(const void *world) {
    cabView_.reset();
    if (!places_ || world == nullptr) {
        return {};
    }
    const auto *base = static_cast<const std::byte *>(world);
    if (world != world_) {
        const std::size_t view = view_.value_or(places_->controls);
        const std::size_t first = std::min({places_->controls, places_->index, places_->machines, view});
        const std::size_t last = std::max({places_->controls, places_->index, places_->machines + kPointerBytes, view});
        if (!readable(base + first, last + kPointerBytes - first)) {
            giveUp("the game's world");
            return {};
        }
        world_ = world;
    }
    if (load<std::int32_t>(base + places_->controls) != kControlsMachine) {
        return {};
    }
    const auto index = load<std::int32_t>(base + places_->index);
    const auto *first = loadPointer(base + places_->machines);
    if (index < 0 || first == nullptr) {
        return {};
    }
    // The list's pointer, then its count (build 27535554 on) or one past its last pointer (before).
    const auto *end = loadPointer(base + places_->machines + kPointerBytes);
    const std::size_t count = places_->counted ? load<std::size_t>(base + places_->machines + kPointerBytes)
                              : end > first    ? static_cast<std::size_t>(end - first) / kPointerBytes
                                               : 0;
    if (count > kMostMachines || static_cast<std::size_t>(index) >= count) {
        return {};
    }
    const std::byte *slot = first + (static_cast<std::size_t>(index) * kPointerBytes);
    // Checked when it moves only, as the world: each check is a call to Windows.
    if (slot != slot_ && !readable(slot, kPointerBytes)) {
        giveUp("the game's machine list");
        return {};
    }
    slot_ = slot;
    const auto *machine = loadPointer(slot);
    if (machine == nullptr) {
        return {};
    }
    const std::string_view name = readName(machine);
    index_ = index;
    if (!name.empty() && name != kWalkerName) {
        readView(base, index);
    } else {
        lastCab_.reset();  // the view is logged again at the next machine, to see when the game changes it
    }
    return name;
}

// The game's view of the machine the player sits in: its index plus one in the cab view, 0 in the chase view, nothing
// else (build 27366926, while the player pressed C: docs/game-memory.md).
void PlayerMachine::readView(const std::byte *world, std::int32_t index) {
    if (!view_) {
        return;
    }
    const auto view = load<std::int32_t>(world + *view_);
    if (view != 0 && view != index + 1) {
        log::info("the game's view is {} in machine {}, not as the mod expects; the cab view is known by the camera",
                  view, index);
        view_.reset();
        return;
    }
    const bool cab = view != 0;
    if (cab != lastCab_) {
        log::info("the game shows its {} view", cab ? "cab" : "chase");
        lastCab_ = cab;
    }
    cabView_ = cab;
}

std::string_view PlayerMachine::readName(const std::byte *machine) {
    if (machine != machine_ && !readable(machine, kNameSizeAt + kPointerBytes)) {
        giveUp("a machine");
        return {};
    }
    machine_ = machine;
    const auto *text = loadPointer(machine + kNameAt);
    const auto size = load<std::size_t>(machine + kNameSizeAt);
    if (text == text_ && size == size_) {
        return name_;
    }
    if (size == 0 || size > kMostMachines || !readable(text, size)) {
        giveUp("a machine's name");
        return {};
    }
    std::string name(size, '\0');
    std::memcpy(name.data(), text, size);
    if (!looksLikeName(name)) {
        giveUp("a machine's name");
        return {};
    }
    text_ = text;
    size_ = size;
    name_ = std::move(name);
    // The addresses, to find the machine's other values in the game's memory (docs/game-memory.md).
    log::info("the player controls {}, at {:#x} in a world at {:#x}", name_, reinterpret_cast<std::uintptr_t>(machine),
              reinterpret_cast<std::uintptr_t>(world_));
    return name_;
}

// Read with a Windows function that fails, instead of crashing, where the game has given memory back.
std::optional<ViewNow> PlayerMachine::viewNow(const void *world) const {
    std::array<std::byte, ViewRecord::kBytes> record{};
    SIZE_T got = 0;
    if (!record_ || world == nullptr ||
        ReadProcessMemory(GetCurrentProcess(), static_cast<const std::byte *>(world) + *record_, record.data(),
                          record.size(), &got) == 0 ||
        got != record.size()) {
        return std::nullopt;
    }
    return viewIn(record);
}

bool PlayerMachine::showCab(void *world) {
    if (!record_ || world != world_ || !cabView_ || index_ < 0) {
        return false;
    }
    auto *record = static_cast<std::byte *>(world) + *record_;
    if (!readable(record, ViewRecord::kUnlessAt + 1)) {
        log::write(
            "the game's record of its view cannot be read; getting in, the player changes the view to the cab themselves");
        record_.reset();
        return false;
    }
    // The record is the player's machine, waiting for its kind (headset test of 2026-12-19: kind 0, then 1 with the
    // cab view at once). Anything else: the game is not as the mod expects, and is left alone.
    const bool expected = load<std::int32_t>(record + ViewRecord::kIndexAt) == index_ &&
                          std::to_integer<int>(record[ViewRecord::kTargetAt]) == 1 &&
                          std::to_integer<int>(record[ViewRecord::kUnlessAt]) == 0;
    if (!expected) {
        log::write(
            "the game's record of its view is not as the mod expects; getting in, the player changes the view to "
            "the cab themselves");
        record_.reset();
        return false;
    }
    std::memcpy(record, &ViewRecord::kCabKind, sizeof ViewRecord::kCabKind);
    return true;
}

void PlayerMachine::giveUp(std::string_view why) {
    log::info("{} is not as the mod expects; every machine has one eye offset, and the camera tells the cab view", why);
    places_.reset();
    text_ = nullptr;
    slot_ = nullptr;
    machine_ = nullptr;
    size_ = 0;
    name_.clear();
}

}  // namespace dtvr::gamedata
