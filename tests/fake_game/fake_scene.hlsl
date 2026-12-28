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

// For the run with smoothing over frames, a wall that stands in the world, drawn through the game's view as the mod
// gives it for each eye and frame: only what is drawn so shifts with a frame's shift of the picture and moves as the
// camera does. SDL binds a vertex shader's constants in space 1.
cbuffer View : register(b0, space1) {
    float4x4 viewProjection;  // the first matrix of the game's view block
};

cbuffer Wall : register(b1, space1) {
    float4 corners[4];  // from the camera, in the world's axes, metres: bottom left, bottom right, top left, top right
};

struct WallVertex {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;  // on the wall, 0 to 1 each way
};

// Two triangles, from the numbers of their corners alone.
WallVertex wallVertexMain(uint corner : SV_VertexID) {
    static const uint kCorners[6] = {0, 1, 2, 2, 1, 3};
    const uint which = kCorners[corner];
    WallVertex vertex;
    vertex.position = mul(viewProjection, float4(corners[which].xyz, 1.0));
    vertex.place = float2(which & 1, which >> 1);
    return vertex;
}

// Slanted stripes, white and dark blue, with hard edges.
float4 wallPixelMain(WallVertex vertex) : SV_Target0 {
    if (frac(dot(vertex.place, float2(3.0, 1.5))) < 0.5) {
        return float4(1.0, 1.0, 1.0, 1.0);
    }
    return float4(0.1, 0.1, 0.3, 1.0);
}

// For the pair runs, a pole drawn from a vertex buffer the game uploads anew before the scene's pass, and again with
// other places after it: a pass played again later than right after it ends would draw it elsewhere. Its places are
// from the camera, in the world's axes, metres.
float4 poleVertexMain(float4 place : TEXCOORD0) : SV_Position {
    return mul(viewProjection, float4(place.xyz, 1.0));
}

float4 polePixelMain() : SV_Target0 {
    return float4(1.0, 0.0, 1.0, 1.0);
}

// For the pair runs, the pass after the scene: the scene's picture read into the final one, as the game's last passes
// read its scene. SDL binds a pixel shader's textures and samplers in space 2.
Texture2D<float4> scenePicture : register(t0, space2);
SamplerState scenePoint : register(s0, space2);

float4 postPixelMain(float4 position : SV_Position) : SV_Target0 {
    return scenePicture.Load(int3(position.xy, 0));
}

// For the pair runs, the pass after that again, over a corner of 16 by 16 pixels: the shadow maps looked up all over by
// the texel the game's view block gives, as the game's shaders do. Nothing where they are as the shared pass drew them,
// at the game's size or another; black where they are not. SDL binds a pixel shader's constants in space 3.
cbuffer PixelView : register(b0, space3) {
    float4 before[17];
    float4 params;  // its fourth: one over the shadow maps' height in texels
};

float4 shadowPixelMain(float4 position : SV_Position) : SV_Target0 {
    const float2 place = floor(position.xy) + 0.5;
    const float2 texel = place * float2(3072.0, 2048.0) / 16.0;  // of the game's own
    const bool drawn = texel.x >= 2048.0 && texel.x < 2560.0 && texel.y >= 1024.0;
    const float depth = scenePicture.Load(int3(texel / (2048.0 * params.w), 0)).r;
    if ((depth > 0.25) == drawn) {
        discard;
    }
    return float4(0.0, 0.0, 0.0, 1.0);
}

// For the mirror runs, the cab's mirrors, an instance for each: the block of the game's own mirrors, then the glass,
// which looks each of its points up through the matrix its picture was drawn with, in the one picture that has all of
// them side by side.
cbuffer Glasses : register(b2, space1) {
    float4x4 pictures[3];
    float4 centres[3];  // from the camera, in the world's axes, metres
    float4 normals[3];
    float4 across[3];   // from the centre to an edge
    float4 upwards[3];
};

struct GlassVertex {
    float4 position : SV_Position;
    float4 inPicture : TEXCOORD0;
    nointerpolation uint mirror : TEXCOORD1;
};

GlassVertex glassVertexMain(uint corner : SV_VertexID, uint mirror : SV_InstanceID) {
    static const uint kCorners[6] = {0, 1, 2, 2, 1, 3};
    const uint which = kCorners[corner];
    const float3 aside = across[mirror].xyz * ((which & 1) != 0 ? 1.0 : -1.0);
    const float3 above = upwards[mirror].xyz * (which >= 2 ? 1.0 : -1.0);
    const float4 place = float4(centres[mirror].xyz + aside + above, 1.0);
    GlassVertex vertex;
    vertex.position = mul(viewProjection, place);
    vertex.inPicture = mul(pictures[mirror], place);
    vertex.mirror = mirror;
    return vertex;
}

Texture2D<float4> mirrorPictures : register(t0, space2);

float4 glassPixelMain(GlassVertex vertex) : SV_Target0 {
    uint width;
    uint side;  // of one mirror's picture, a square
    mirrorPictures.GetDimensions(width, side);
    const float2 place = (vertex.inPicture.xy / vertex.inPicture.w * float2(0.5, -0.5) + 0.5) * side;
    const int2 texel = clamp(int2(place), 0, int(side) - 1);
    return mirrorPictures.Load(int3(texel.x + int(vertex.mirror * side), texel.y, 0));
}

// For the pair runs, clods of dirt in a row across the view, as the game draws its ground's: a compute shader leaves out
// those that its view does not see, once in each run of the renderer, and lists the others with how many there are for
// an indirect draw. SDL binds a compute shader's constants in space 2, the buffers it writes in space 1.
cbuffer ClodView : register(b0, space2) {
    float4x4 clodViewProjection;  // the first matrix of the game's view block
};

cbuffer ClodRow : register(b1, space2) {
    float4 firstClod;  // from the camera, in the world's axes, metres; the fourth: from one to the next, along x
    uint clodCount;
};

static const float kClodHalf = 0.2;  // metres: half as wide and as high

RWByteAddressBuffer clodList : register(u0, space1);
RWByteAddressBuffer clodDraw : register(u1, space1);

[numthreads(1, 1, 1)] void clodCullMain() {
    uint seen = 0;
    for (uint i = 0; i < clodCount; i++) {
        const float4 place = float4(firstClod.xyz + float3(firstClod.w * i, 0.0, 0.0), 1.0);
        const float4 clip = mul(clodViewProjection, place);
        if (abs(clip.x) <= clip.w + kClodHalf * 1.5) {
            clodList.Store4(16 * seen, asuint(place));
            seen++;
        }
    }
    clodDraw.Store4(0, uint4(6, seen, 0, 0));
}

ByteAddressBuffer clodsSeen : register(t0, space0);

float4 clodVertexMain(uint corner : SV_VertexID, uint clod : SV_InstanceID) : SV_Position {
    static const float2 kCorners[6] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
    const float3 place = asfloat(clodsSeen.Load3(16 * clod));
    return mul(viewProjection, float4(place + float3(kCorners[corner] * kClodHalf, 0.0), 1.0));
}
