// chain_entry.cpp - remove seat choices before the game selects a nearby action.
#include "gamedata/chain_entry.h"
#include <algorithm>
#include <cstring>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// Build 27535554 only. Check both the caller's list layout and the builder's call to the walking test.
constexpr std::size_t kBuildCall = 0x1250468;
constexpr std::size_t kWalkingCall = 0x124e343;
constexpr std::size_t kToolLoad = 0x96731e;
constexpr std::size_t kBuilder = 0x124e200;
constexpr std::size_t kWalking = 0xd14640;
constexpr std::size_t kTool = 0xa88;

struct Actions {
    NearbyAction *data;
    std::size_t count;
    std::size_t capacity;
};

using Build = Actions *(*)(Actions *, const std::byte *);
using Walking = bool (*)(const std::byte *);

struct Hook {
    void *target = nullptr;
    Build original = nullptr;
    Walking walking = nullptr;
    bool active = false;
};

Hook &hook() {
    static Hook instance;
    return instance;
}

// Called on the play screen thread only when the game offers a seat.
bool carryingHook(const std::byte *world) {
    constexpr std::size_t kLines = 0x10f70;
    constexpr std::size_t kCount = 0x10f78;
    constexpr std::size_t kPlayer = 0x15c14;
    constexpr std::size_t kMaxLines = 65536;  // reject implausible lists over 66 MiB
    const TowLine *lines = nullptr;
    std::size_t count = 0;
    std::int32_t player = 0;
    std::memcpy(static_cast<void *>(&lines), world + kLines, sizeof(const TowLine *));
    std::memcpy(&count, world + kCount, sizeof count);
    std::memcpy(&player, world + kPlayer, sizeof player);
    return lines != nullptr && count <= kMaxLines && holdsWinchHook({lines, count}, player);
}

// Play screen thread. The two functions are set before enabling and never replaced.
Actions *nearby(Actions *output, const std::byte *world) {
    const Hook &state = hook();
    if (state.original == nullptr) {
        *output = {};
        return output;
    }
    Actions *const actions = state.original(output, world);
    if (actions == nullptr || actions->data == nullptr || actions->count == 0 || actions->count > actions->capacity) {
        return actions;
    }
    std::int32_t tool = 0;
    std::memcpy(&tool, world + kTool, sizeof tool);
    const std::span<NearbyAction> choices{actions->data, actions->count};
    const bool chain = tool == static_cast<std::int32_t>(HandTool::chain);
    if ((chain || (std::ranges::any_of(choices, isSeat) && carryingHook(world))) && state.walking(world)) {
        actions->count = filterSeats(choices);
    }
    return actions;
}

template <std::size_t Size>
bool matches(const Program &program, std::size_t offset, const char (&bytes)[Size]) {
    constexpr std::size_t kLength = Size - 1;
    for (const Section &section : program.sections) {
        if (section.code && offset >= section.begin && offset + kLength <= section.begin + section.size &&
            offset + kLength <= program.bytes.size()) {
            return std::memcmp(&program.bytes[offset], bytes, kLength) == 0;
        }
    }
    return false;
}

bool install(Hook &state) {
    constexpr std::size_t kLineTable = 0xe50564;
    constexpr std::size_t kLineType = 0xe50fb5;
    constexpr std::size_t kHandCheck = 0xe50706;
    const Program program = gameProgram();
    if (!matches(program, kLineTable, "\x49\x69\x8b\x78\x0f\x01\x00\x20\x04\x00\x00\x49\x8b\x83\x70\x0f\x01\x00") ||
        !matches(program, kLineType, "\x41\x80\x39\x02\x75\x0d\x41\x80\x79\x08\x04") ||
        !matches(program, kHandCheck, "\x80\x78\x60\x00\x75\x9d\x45\x8b\x8b\x14\x5c\x01\x00\x44\x39\x48\x64") ||
        !matches(program, kBuilder, "\x41\x57\x41\x56\x41\x55\x41\x54\x55\x57\x56\x53\x48\x81\xec\x38\x03\x00\x00") ||
        !matches(program, kBuildCall, "\xe8\x93\xdd\xff\xff\x48\x8b\x8b\x98\x13\x01\x00") ||
        !matches(program, kWalkingCall, "\xe8\xf8\x62\xac\xff\x84\xc0") ||
        !matches(program, kWalking, "\x48\x83\xec\x38\x49\x89\xca\x83\xb9\x60\x5b\x01\x00\x02") ||
        !matches(program, kToolLoad, "\x8b\x90\x88\x0a\x00\x00")) {
        log::info("Unknown game layout, vehicle entry with the chain or hook left as in the game");
        return false;
    }
    auto *const target = const_cast<std::byte *>(&program.bytes[kBuilder]);
    void *original = nullptr;
    const MH_STATUS status = MH_CreateHook(target, reinterpret_cast<void *>(&nearby), &original);
    if (status != MH_OK) {
        log::info("Cannot hook nearby actions ({})", MH_StatusToString(status));
        return false;
    }
    state.target = target;
    state.original = reinterpret_cast<Build>(original);
    state.walking = reinterpret_cast<Walking>(const_cast<std::byte *>(&program.bytes[kWalking]));
    return true;
}

}  // namespace

void blockChainEntry(bool enabled) {
    Hook &state = hook();
    if (state.active == enabled || (state.target == nullptr && !install(state))) {
        return;
    }
    const MH_STATUS status = enabled ? MH_EnableHook(state.target) : MH_DisableHook(state.target);
    if (status == MH_OK) {
        state.active = enabled;
    } else {
        log::info("Cannot change vehicle entry with the chain or hook ({})", MH_StatusToString(status));
    }
}

}  // namespace dtvr::gamedata
