// render_hook.h - the hooks on the game's scene renderer and on the function that sets its size, once found.
#pragma once

namespace dtvr::stereo {

class StereoView;

// From now on the view handles each call of the game's renderer. False when it could not be hooked.
bool hookRenderer(void *renderer, StereoView &view);

// From now on the view decides the size of the scene. After hookRenderer.
bool hookResize(void *function);

}  // namespace dtvr::stereo
