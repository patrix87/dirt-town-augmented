// interface_hooks.h - the SDL functions the game draws its interface with, repeated for the headset.
#pragma once
#include "mod/sdl_table.h"
#include "ui/interface_mirror.h"

namespace dtvr::ui {

// Replaces them in the game's table. The mirror must stay as long as the game runs; it does nothing until started.
void installInterfaceHooks(SdlTable &game, InterfaceMirror &mirror);

}  // namespace dtvr::ui
