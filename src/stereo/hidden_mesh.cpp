// hidden_mesh.cpp - from the hidden area as OpenXR gives it to corners in an eye's picture, and the depth to draw at.
#include "stereo/hidden_mesh.h"

namespace dtvr::stereo {

// As the eye's projection does it (eye_camera.cpp): the left edge of the view is -1, the right one 1, the top 1.
std::vector<MaskVertex> maskVertices(std::span<const ViewPoint> points, const EyeView &eye, float depth) {
    const double width = eye.right - eye.left;
    const double height = eye.up - eye.down;
    std::vector<MaskVertex> vertices;
    if (width <= 0.0 || height <= 0.0) {
        return vertices;
    }
    vertices.reserve(points.size());
    for (const ViewPoint &point : points) {
        vertices.push_back({.x = static_cast<float>((2.0 * point.x - (eye.right + eye.left)) / width),
                            .y = static_cast<float>((2.0 * point.y - (eye.up + eye.down)) / height),
                            .depth = depth});
    }
    return vertices;
}

std::optional<float> nearestDepth(float clearDepth, const DepthTests &tests) {
    if (clearDepth == 0.0f && tests.greater > tests.less) {
        return 1.0f;  // reversed depth: the far end is 0
    }
    if (clearDepth == 1.0f && tests.less > tests.greater) {
        return 0.0f;
    }
    return std::nullopt;
}

}  // namespace dtvr::stereo
