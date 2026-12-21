// fake_scene.hlsl - the shaders the fake game draws its scene with: yellow over the whole picture, at a depth between
// the ends of the range, and in the lower part of the picture what the mod's smoothing of edges is tested with.
// Their compiled code is in fake_scene_shaders.h, which says how it is made.

// One triangle that covers the picture, from the numbers of its corners alone.
float4 vertexMain(uint corner : SV_VertexID) : SV_Position {
    return float4(corner == 1 ? 3.0 : -1.0, corner == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

// From row 54 of the picture down, as hard steps, the way a renderer leaves them (fake_game.cpp has the same numbers):
// a dark line one pixel thick that rises by a pixel every 8, orange ground below an edge that falls by a pixel every
// 12, and in the ground, below such an edge 25 rows further down, an orange so little darker that it is no edge to
// the smoothing.
float4 pixelMain(float4 position : SV_Position) : SV_Target0 {
    const float2 at = floor(position.xy);
    const float ground = 70.0 + floor(at.x / 12.0);
    if (at.y == 66.0 - floor(at.x / 8.0)) {
        return float4(0.2, 0.2, 0.0, 1.0);
    }
    if (at.y >= ground + 25.0) {
        return float4(1.0, 0.57, 0.0, 1.0);
    }
    if (at.y >= ground) {
        return float4(1.0, 0.6, 0.0, 1.0);
    }
    return float4(1.0, 1.0, 0.0, 1.0);
}
