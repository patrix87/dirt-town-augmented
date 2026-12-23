// mirror_view.h - how much wider than flat mirrors the machines' mirrors show.
// The game's show more than flat ones, as convex mirrors do: 3 times outside a cab, 2 in one. It draws a mirror from a
// camera nearer the glass than the eye's reflection, so a mirror drawn from each eye, as the mod has the game do, looks
// in the headset as a convex one does: the world in it smaller, and its far end a little behind the glass. The player
// chooses a share of the game's widening; at the game's own the mod changes nothing.
#pragma once

namespace dtvr::gamedata {

// Once, on the thread that loads the mod, before the game reads its settings. percent: of the game's widening, 0 for
// flat mirrors (Settings::mirrorView).
void setMirrorView(int percent);

}  // namespace dtvr::gamedata
