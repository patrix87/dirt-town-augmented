// fake_scene.hlsl - the shaders the fake game draws its scene with: yellow over the whole picture, at a depth between
// the ends of the range. Their compiled code is in fake_scene_shaders.h, which says how it is made.

// One triangle that covers the picture, from the numbers of its corners alone.
float4 vertexMain(uint corner : SV_VertexID) : SV_Position {
    return float4(corner == 1 ? 3.0 : -1.0, corner == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

float4 pixelMain() : SV_Target0 {
    return float4(1.0, 1.0, 0.0, 1.0);
}
