// menu.hlsl - the shaders that draw the mod's settings menu: Dear ImGui's triangles, each corner with its place, its
// place in a texture and its colour, multiplied by that texture (the letters' atlas, or white). Their compiled code is
// in menu_shaders.cpp, which says how it is made.

// SDL gives a vertex shader its constants in space1, a pixel shader its textures and samplers in space2.
cbuffer Transform : register(b0, space1) {
    float2 scale;      // from the menu's pixels to the viewport's -1 to 1, y up
    float2 translate;
};

Texture2D atlas : register(t0, space2);
SamplerState atlasSampler : register(s0, space2);

// SDL names each vertex attribute TEXCOORD with its location.
struct Vertex {
    float2 position : TEXCOORD0;  // pixels of the menu, from its top left corner
    float2 place : TEXCOORD1;     // in the texture, 0 to 1
    float4 colour : TEXCOORD2;    // 8 bits each, straight alpha
};

struct Corner {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;
    float4 colour : TEXCOORD1;
};

Corner vertexMain(Vertex vertex) {
    Corner corner;
    corner.position = float4(vertex.position * scale + translate, 0.0, 1.0);
    corner.place = vertex.place;
    corner.colour = vertex.colour;
    return corner;
}

// Straight alpha: the pipeline's blend mixes it over what is there, and keeps the picture's colours premultiplied.
float4 pixelMain(Corner corner) : SV_Target {
    return corner.colour * atlas.Sample(atlasSampler, corner.place);
}
