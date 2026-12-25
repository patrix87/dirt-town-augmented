// mirror_view.h - how wide the game draws the machines' mirrors, for the mod's to show the player's width of them.
// The game's show more than flat ones, as convex mirrors do: 3 times outside a cab, 2 in one. It draws a mirror from a
// camera nearer the glass than the eye's reflection; the mod then makes each mirror's picture a convex mirror's, as
// wide as the player chooses (src/stereo/mirror_turn.h). The game reads these widths as it loads (at the start and, in
// the logs, as the player takes another machine), so it draws its mirrors as wide as the player's choice at the start
// asks, five times that (mirrorDrawnWidth, src/common/settings.h); the mod shows the player's width of the moment.
#pragma once

namespace dtvr::gamedata {

// Once, on the thread that loads the mod, before the game reads its settings. percent: of the game's widening at the
// start, 0 for flat mirrors (Settings::mirrorView).
void setMirrorView(int percent);

}  // namespace dtvr::gamedata
