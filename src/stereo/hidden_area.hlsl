// hidden_area.hlsl - the shaders that draw the part of an eye's picture its lens never shows: depth only.
// Their compiled code is in hidden_area_shaders.cpp, which says how it is made.

// A corner of the hidden area, as the picture's own coordinates: x to the right and y up, -1 to 1, and the depth
// nothing the game draws later is in front of. SDL gives every vertex attribute the semantic TEXCOORD.
float4 vertexMain(float3 position : TEXCOORD0) : SV_Position {
    return float4(position, 1.0);
}

// No colour: the pipeline writes none.
void pixelMain() {
}
