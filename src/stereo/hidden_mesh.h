// hidden_mesh.h - the part of an eye's picture its lens never shows, as the corners to draw it with, and the depth that
// keeps the game from drawing there.
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "common/eye_view.h"

namespace dtvr::stereo {

// A corner as the graphics card takes it: x to the right and y up, -1 to 1 across the picture, and the depth, 0 to 1.
struct MaskVertex {
    float x = 0.0f;
    float y = 0.0f;
    float depth = 0.0f;
};

// The corners of the hidden area in the picture of an eye that is drawn with the edges of `eye`, all at one depth.
// points: on the plane 1 ahead of the eye, as OpenXR gives them.
std::vector<MaskVertex> maskVertices(std::span<const ViewPoint> points, const EyeView &eye, float depth);

// How the game's pipelines that draw into one kind of depth image test depth: how many let the nearer pass as the
// greater depth, and how many as the lesser.
struct DepthTests {
    std::uint32_t greater = 0;
    std::uint32_t less = 0;
};

// The depth nothing can be in front of, for a pass that clears its depth to clearDepth: the other end of the range from
// the cleared one, which is the farthest. Nothing when the game's pipelines do not agree with that, or the pass clears
// to a depth inside the range: the hidden area is not drawn then.
std::optional<float> nearestDepth(float clearDepth, const DepthTests &tests);

}  // namespace dtvr::stereo
