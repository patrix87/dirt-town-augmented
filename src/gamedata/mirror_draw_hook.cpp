// mirror_draw_hook.cpp - MinHook hooks on the game's functions that select the parts a mirror shows and that draw the
// mirrors.
#include "gamedata/mirror_draw_hook.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <windows.h>
#include <MinHook.h>
#include "gamedata/player_places.h"
#include "gamedata/reader_hook.h"
#include "mod/log.h"

namespace dtvr::gamedata {
namespace {

// The game's (build 27535554, 0xca4460): the renderer, its commands, the world's draws, the view block and the camera's
// place, then three switches it is called with in its different ways of drawing. It begins no pass before, and leaves
// none open.
using MirrorsDrawer = void (*)(std::byte *renderer, SDL_GPUCommandBuffer *commands, void *draws, void *view,
                               void *camera, int first, int second, int third);

// The game's (0xc80c90): selects the machines' parts a camera sees, for a mirror's or another's, and returns the place
// of the first in the list they go into, which is kept in the mirror's entry; there it writes their counts too, which
// are 0 before. Nothing reads these but the drawing of that mirror.
using PartsSelector = std::uint32_t (*)(std::byte *renderer, const float *viewProjection, const double *camera,
                                        std::uint32_t kind, float least, void *draws, void *firsts, float reach,
                                        void *counts, std::uint32_t shadows);

// In the renderer: the list's entries and their number, the side of a mirror's picture as set, pixels, and the image
// that has the pictures side by side. The same places are in the functions' beginnings, by which they are found.
constexpr std::size_t kEntriesAt = 0xae8;
constexpr std::size_t kCountAt = 0xaf0;
constexpr std::size_t kSideAt = 0x65c;
constexpr std::size_t kPicturesAt = 0xb58;

// An entry: the glass (src/gamedata/mirror_hook.cpp), then its camera, whose view-projection the selection is given.
constexpr std::size_t kEntryBytes = 0x170;
constexpr std::size_t kNormalAt = 0x10;
constexpr std::size_t kViewProjectionAt = 0xd0;

struct State {
    MirrorsDrawer draw = nullptr;  // the game's two, set once, before the hooks are on
    PartsSelector select = nullptr;
    MirrorDrawer *drawer = nullptr;  // written and read on the thread the renderer runs on, as is the next
    bool listed = false;             // the drawer has this run's mirrors
};

State &state() {
    static State instance;
    return instance;
}

template <class Value>
Value valueAt(const std::byte *from, std::size_t place) {
    Value value{};
    std::memcpy(static_cast<void *>(&value), from + place, sizeof(Value));
    return value;
}

template <class Value>
void putAt(std::byte *into, std::size_t place, Value value) {
    std::memcpy(into + place, static_cast<const void *>(&value), sizeof(Value));
}

Vector3 vectorAt(const std::byte *from, std::size_t place) {
    const auto floats = valueAt<std::array<float, 3>>(from, place);
    return {floats[0], floats[1], floats[2]};
}

// The game's list of the mirrors in sight.
struct List {
    std::byte *entries = nullptr;
    std::size_t count = 0;
};

List listOf(const std::byte *renderer) {
    return {.entries = valueAt<std::byte *>(renderer, kEntriesAt), .count = valueAt<std::size_t>(renderer, kCountAt)};
}

// The side of a mirror's picture, as the game works it out of what is set.
std::uint32_t sideOf(const std::byte *renderer) {
    constexpr float kLeast = 16.0F;
    constexpr float kMost = 1024.0F;
    return static_cast<std::uint32_t>(std::min(std::max(kLeast, valueAt<float>(renderer, kSideAt)), kMost));
}

// Tells the drawer this run's mirrors, once. Whether it says which are drawn: not of a list the mod does not know.
bool isListed(const std::byte *renderer, const List &list) {
    State &now = state();
    if (now.drawer == nullptr || list.entries == nullptr || list.count == 0 || list.count > kMostListed) {
        return false;
    }
    if (!now.listed) {
        std::array<ListedMirror, kMostListed> mirrors{};
        for (std::size_t i = 0; i < list.count; i++) {
            const std::byte *const entry = list.entries + i * kEntryBytes;
            mirrors.at(i) = {.centre = vectorAt(entry, 0), .normal = vectorAt(entry, kNormalAt)};
        }
        now.drawer->listed(std::span(mirrors).first(list.count), sideOf(renderer));
        now.listed = true;
    }
    return true;
}

// On the thread the game's renderer runs on, for each camera it selects parts for: nothing for a mirror left out.
std::uint32_t selectParts(std::byte *renderer, const float *viewProjection, const double *camera, std::uint32_t kind,
                          float least, void *draws, void *firsts, float reach, void *counts, std::uint32_t shadows) {
    const State &now = state();
    if (now.drawer != nullptr) {
        const List list = listOf(renderer);
        for (std::size_t i = 0; i < std::min(list.count, kMostListed); i++) {
            const std::byte *const its = list.entries + i * kEntryBytes + kViewProjectionAt;
            if (its == reinterpret_cast<const std::byte *>(viewProjection) && isListed(renderer, list) &&
                !now.drawer->draws(i)) {
                return 0;
            }
        }
    }
    // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
    return now.select(renderer, viewProjection, camera, kind, least, draws, firsts, reach, counts, shadows);
}

// The game's list cut down to one of its mirrors, until the end of the scope.
class OnlyOne {
  public:
    OnlyOne(std::byte *renderer, const List &list, std::size_t mirror) : renderer_(renderer), list_(list) {
        put({.entries = list.entries + mirror * kEntryBytes, .count = 1});
    }

    ~OnlyOne() {
        put(list_);
    }

    OnlyOne(const OnlyOne &) = delete;
    OnlyOne &operator=(const OnlyOne &) = delete;
    OnlyOne(OnlyOne &&) = delete;
    OnlyOne &operator=(OnlyOne &&) = delete;

  private:
    void put(const List &list) {
        putAt(renderer_, kEntriesAt, list.entries);
        putAt(renderer_, kCountAt, list.count);
    }

    std::byte *renderer_;
    List list_;
};

// On the thread the game's renderer runs on, once in a run: those to be drawn, one at a time, each into the first
// place. A single mirror is in its place there, and drawn in every run.
void drawMirrors(std::byte *renderer, SDL_GPUCommandBuffer *commands, void *draws, void *view, void *camera, int first,
                 int second, int third) {
    const State &now = state();
    const List list = listOf(renderer);
    if (!isListed(renderer, list) || list.count == 1) {
        // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage): set before the hook that calls this function is on
        now.draw(renderer, commands, draws, view, camera, first, second, third);
        return;
    }
    for (std::size_t i = 0; i < list.count; i++) {
        if (!now.drawer->draws(i)) {
            continue;
        }
        {
            const OnlyOne one(renderer, list, i);
            now.draw(renderer, commands, draws, view, camera, first, second, third);
        }
        if (!now.drawer->drawn(i, commands, valueAt<SDL_GPUTexture *>(renderer, kPicturesAt))) {
            now.draw(renderer, commands, draws, view, camera, first, second, third);
            return;
        }
    }
    now.drawer->allDrawn(commands, valueAt<SDL_GPUTexture *>(renderer, kPicturesAt));
}

// Hooks one of them; original is then how to call it.
template <class Function>
MH_STATUS hook(const Program &program, std::size_t place, Function with, Function &original) {
    auto *function = const_cast<std::byte *>(&program.bytes[place]);
    void *found = nullptr;
    MH_STATUS status = MH_CreateHook(function, reinterpret_cast<void *>(with), &found);
    if (status == MH_OK) {
        original = reinterpret_cast<Function>(found);  // before the hook is on: the game may call it at once
        status = MH_EnableHook(function);
    }
    return status;
}

}  // namespace

bool hookMirrorDraws() {
    State &now = state();
    if (now.draw != nullptr) {
        return true;  // hooked before: the game made its graphics device again
    }
    const Program program = gameProgram();
    const std::optional<MirrorDrawPlaces> places = findMirrorDraws(program);
    if (!places) {
        log::write("mirrors: the game's functions that draw them were not found; each is drawn in every frame");
        return false;
    }
    // The drawing first: without the selection's hook a mirror left out only costs the game more.
    MH_STATUS status = hook(program, places->draw, &drawMirrors, now.draw);
    if (status == MH_OK) {
        status = hook(program, places->select, &selectParts, now.select);
    }
    if (status != MH_OK) {
        log::info("mirrors: the game's functions that draw them could not be hooked ({}); the mod does less or none of "
                  "their turns",
                  MH_StatusToString(status));
        return false;
    }
    log::info("mirrors: one is drawn in each frame, in turn (the game's functions at {:#x} and {:#x})", places->draw,
              places->select);
    return true;
}

void drawMirrorsBy(MirrorDrawer *drawer) {
    state().drawer = drawer;
    state().listed = false;
}

}  // namespace dtvr::gamedata
