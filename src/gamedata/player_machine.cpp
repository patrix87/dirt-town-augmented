// player_machine.cpp - reading the player's machine from the game's world, with every pointer checked first.
#include "gamedata/player_machine.h"
#include <algorithm>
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

bool PlayerMachine::find() {
    places_ = findPlayerPlaces(gameProgram());
    if (!places_) {
        log::write("the game's check whether the player walks was not found; machines are known by their cabs");
        return false;
    }
    log::info("the player's machine is at {:#x}, {:#x} and {:#x} in the game's world", places_->controls,
              places_->index, places_->machines);
    return true;
}

std::string_view PlayerMachine::read(const void *world) {
    if (!places_ || world == nullptr) {
        return {};
    }
    const auto *base = static_cast<const std::byte *>(world);
    if (world != world_) {
        const std::size_t first = std::min({places_->controls, places_->index, places_->machines});
        const std::size_t last = std::max({places_->controls, places_->index, places_->machines + kPointerBytes});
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
    const auto *end = loadPointer(base + places_->machines + kPointerBytes);
    if (index < 0 || first == nullptr || end <= first) {
        return {};
    }
    const auto count = static_cast<std::size_t>(end - first) / kPointerBytes;
    if (count > kMostMachines || static_cast<std::size_t>(index) >= count) {
        return {};
    }
    const std::byte *slot = first + (static_cast<std::size_t>(index) * kPointerBytes);
    if (!readable(slot, kPointerBytes)) {
        giveUp("the game's machine list");
        return {};
    }
    const auto *machine = loadPointer(slot);
    return machine == nullptr ? std::string_view() : readName(machine);
}

std::string_view PlayerMachine::readName(const std::byte *machine) {
    if (!readable(machine, kNameSizeAt + kPointerBytes)) {
        giveUp("a machine");
        return {};
    }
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

void PlayerMachine::giveUp(std::string_view why) {
    log::info("{} is not as the mod expects; machines are known by their cabs", why);
    places_.reset();
    text_ = nullptr;
    size_ = 0;
    name_.clear();
}

}  // namespace dtvr::gamedata
