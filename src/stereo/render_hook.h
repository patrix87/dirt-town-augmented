// render_hook.h - the hook on the game's scene renderer, once it has been found.
#pragma once

namespace dtvr::stereo {

class StereoView;

// From now on the view handles each call of the game's renderer. False when it could not be hooked.
bool hookRenderer(void *renderer, StereoView &view);

}  // namespace dtvr::stereo
