// window_message.hlsl - the shaders that put a key's message on the flat game's window: one triangle over the viewport,
// which is the message's place, and its picture there, mixed over what the window has. Their compiled code is in
// window_message_shaders.cpp, which says how it is made.

// SDL gives a pixel shader its textures and samplers in space2, each texture with the sampler of its number.
Texture2D picture : register(t0, space2);
SamplerState pictureSampler : register(s0, space2);

struct Corner {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;  // in the picture: 0 to 1 from its left and its top
};

// One triangle that covers the viewport, from the numbers of its corners alone.
Corner vertexMain(uint corner : SV_VertexID) {
    Corner result;
    result.place = float2(corner == 1 ? 2.0 : 0.0, corner == 2 ? 2.0 : 0.0);
    result.position = float4(result.place.x * 2.0 - 1.0, 1.0 - result.place.y * 2.0, 0.0, 1.0);
    return result;
}

// The picture as it is, its colours premultiplied by its alpha: the pipeline's blend puts it over the window.
float4 pixelMain(Corner corner) : SV_Target {
    return picture.SampleLevel(pictureSampler, corner.place, 0);
}
