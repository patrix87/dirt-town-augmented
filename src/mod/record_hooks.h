// record_hooks.h - the hooks on the game's SDL calls inside its renderer that the mod's other hooks leave alone: the
// end of a pass, every call that sets a pass's state (its pipeline, viewport, scissor, blend constants, stencil
// reference, buffers and textures), the compute passes, copies and mipmaps. They tell the stereo view, for the census
// of a run with the debug setting (src/stereo/run_census.h), and for drawing both eyes from one run (Eye Drawing: One
// Run). Put into the game's table of SDL functions only when needed: at start with the debug setting, else when One
// Run is first chosen; until then the game's calls go straight to SDL.
#pragma once
#include "mod/sdl_table.h"

namespace dtvr {
namespace stereo {
class StereoView;
}

// Once, as the mod's hooks go into the game's table, on the game's main thread: where the table is, what it has for
// these calls (the mod's lower hooks, then SDL), and how to find the stereo view for the calls of the render thread
// (nullptr on other threads). Nothing is hooked yet.
void prepareRecordHooks(SdlTable &game, stereo::StereoView *(*view)());

// Puts the hooks into the game's table, once; later calls do nothing. Any thread: each entry is written whole, as the
// game may be reading the table.
void installRecordHooks();

}  // namespace dtvr
