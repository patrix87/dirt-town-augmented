// flat_mirrors.h - mirrors that show as much as a flat mirror does.
// The game's show more, as on a monitor that helps. With two eyes near a mirror, the picture in it is then at the wrong
// distance. The mod has the game draw each mirror from each eye, so a flat one is right.
#pragma once

namespace dtvr::gamedata {

// Before the game reads its settings.
void flattenMirrors();

}  // namespace dtvr::gamedata
