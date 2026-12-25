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
