// mirror_draw_hook.h - which of a machine's mirrors the game draws anew in a run of its renderer.
// The game lists the mirrors in sight, at most three, selects the machines' parts each shows, then draws each into one
// small image and copies that beside the others', at its place in the list. Two hooks leave mirrors out: one on the
// selection, one on the function that draws them all, which is called for one mirror at a time, with the list cut down
// to that one meanwhile. So for a mirror left out the game's own work is saved too, not only its draws.
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include "common/geometry.h"

struct SDL_GPUCommandBuffer;
struct SDL_GPUTexture;

namespace dtvr::gamedata {

constexpr std::size_t kMostListed = 3;  // mirrors: the most the game draws

// A mirror of the game's list: metres, world axes, from the camera the renderer draws from.
struct ListedMirror {
    Vector3 centre;
    Vector3 normal;  // length 1, towards the eye
};

// Who says which mirrors are drawn, and keeps the pictures of the others.
class MirrorDrawer {
  public:
    MirrorDrawer() = default;
    MirrorDrawer(const MirrorDrawer &) = default;
    MirrorDrawer(MirrorDrawer &&) = default;
    MirrorDrawer &operator=(const MirrorDrawer &) = default;
    MirrorDrawer &operator=(MirrorDrawer &&) = default;
    virtual ~MirrorDrawer() = default;

    // Once in a run, before the game selects anything for its mirrors: all of them, and the side of the square picture
    // it draws of each, pixels.
    virtual void listed(std::span<const ListedMirror> mirrors, std::uint32_t side) = 0;

    // Whether this one of the list is drawn in this run.
    virtual bool draws(std::size_t mirror) const = 0;

    // The game has drawn it: its picture is at the first place of this image, which has one place for each mirror, side
    // by side. False when it cannot be kept: all mirrors are then drawn, by the game alone.
    virtual bool drawn(std::size_t mirror, SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) = 0;

    // All that are drawn in this run are: each picture is to be put at its mirror's place in the list.
    virtual void allDrawn(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *pictures) = 0;
};

// Once, before the game plays: finds the two functions in the game's code and hooks them. False when that is not
// possible, with the reason in the log: the game then draws each mirror in every run.
bool hookMirrorDraws();

// Who says so from now on; null: the game draws them all. On the thread the game's renderer runs on, around each of its
// runs.
void drawMirrorsBy(MirrorDrawer *drawer);

}  // namespace dtvr::gamedata
