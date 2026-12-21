// edge_smoothing.hlsl - the shaders that smooth the edges of an eye's picture: SMAA 1x (Jimenez, Echevarria, Sousa and Gutierrez,
// "SMAA: Enhanced Subpixel Morphological Antialiasing", 2012), in three passes over the whole picture.
// The first two passes are the reference implementation's, SMAA.hlsl (MIT licence, github.com/iryoku/smaa), which the
// build downloads; the third is written here, as it has to mix colours in linear light. Their compiled code is in
// edge_smoothing_shaders.cpp, which says how it is made. A fourth pixel shader shows what the first two found.

// SDL gives a pixel shader its textures and samplers in space2, each texture with the sampler of its number.
Texture2D texture0 : register(t0, space2);
Texture2D texture1 : register(t1, space2);
Texture2D texture2 : register(t2, space2);
SamplerState sampler0 : register(s0, space2);

// The size of the picture: 1 / width, 1 / height, width, height. Set by each pass from its first texture, so that
// no constants go through the game's commands.
static float4 pictureMetrics;

#define SMAA_RT_METRICS pictureMetrics
#define SMAA_CUSTOM_SL
#define SMAA_PRESET_HIGH
#define SMAATexture2D(tex) Texture2D tex
#define SMAATexturePass2D(tex) tex
#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(sampler0, coord, 0)
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(sampler0, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(sampler0, coord, 0, offset)
#define SMAASample(tex, coord) tex.SampleLevel(sampler0, coord, 0)
#define SMAASamplePoint(tex, coord) tex.SampleLevel(sampler0, coord, 0)
#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(sampler0, coord, 0, offset)
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#include "SMAA.hlsl"

float4 metricsOf(Texture2D picture) {
    float width;
    float height;
    picture.GetDimensions(width, height);
    return float4(1.0 / width, 1.0 / height, width, height);
}

// One triangle that covers the picture, from the numbers of its corners alone.
float4 vertexMain(uint corner : SV_VertexID) : SV_Position {
    return float4(corner == 1 ? 3.0 : -1.0, corner == 2 ? -3.0 : 1.0, 0.0, 1.0);
}

// First pass: where the picture's brightness steps to the pixel on the left (red) and to the one above (green).
// texture0: the eye's picture, whose bytes are sRGB values, as SMAA wants them here; its sampler takes single pixels.
// Pixels without an edge are dropped: the pass clears its image first.
float4 edgesMain(float4 position : SV_Position) : SV_Target {
    pictureMetrics = metricsOf(texture0);
    const float2 place = position.xy * pictureMetrics.xy;
    float4 offsets[3];
    SMAAEdgeDetectionVS(place, offsets);
    return float4(SMAALumaEdgeDetectionPS(place, offsets, texture0), 0.0, 0.0);
}

// Second pass: how much of each edge pixel the line through the steps covers, found by following the edge both ways.
// texture0: the edges, with a sampler that mixes neighbours; texture1 and texture2: SMAA's area and search tables.
float4 weightsMain(float4 position : SV_Position) : SV_Target {
    pictureMetrics = metricsOf(texture0);
    const float2 place = position.xy * pictureMetrics.xy;
    float2 pixel;
    float4 offsets[3];
    SMAABlendingWeightCalculationVS(place, pixel, offsets);
    return SMAABlendingWeightCalculationPS(place, pixel, offsets, texture0, texture1, texture2,
                                           float4(0.0, 0.0, 0.0, 0.0));
}

// sRGB bytes to linear light and back (IEC 61966-2-1).
float3 linearOf(float3 srgb) {
    return lerp(srgb / 12.92, pow((srgb + 0.055) / 1.055, 2.4), step(0.04045, srgb));
}

float3 srgbOf(float3 light) {
    return lerp(light * 12.92, 1.055 * pow(light, 1.0 / 2.4) - 0.055, step(0.0031308, light));
}

// In the place of the third pass, to look at what the first two found, as SMAA's own demo shows them: the picture at a
// quarter of its brightness, and over it each pixel with a step in full colours. Red: a step to the pixel on the left;
// green: to the one above; blue with them (so magenta, cyan or white): the second pass gave the pixel a weight, so the
// third would mix it. A step with no blue is one along a straight row or column of pixels, which needs no mixing.
// texture0: the eye's picture; texture1: the edges; texture2: the weights.
float4 edgesViewMain(float4 position : SV_Position) : SV_Target {
    const int3 at = int3(position.xy, 0);
    const float4 here = texture0.Load(at);
    const float2 steps = texture1.Load(at).rg;
    const float4 weights = texture2.Load(at);
    const float weight = max(max(weights.r, weights.g), max(weights.b, weights.a));
    const float3 marks = float3(step(0.5, steps), weight > 0.0 ? 1.0 : 0.0);
    return float4(any(marks > 0.0) ? marks : here.rgb * 0.25, here.a);
}

// Third pass: each edge pixel mixed with its neighbour across the edge, by those weights. As SMAA's
// SMAANeighborhoodBlendingPS, but the reference has the sampler mix the two pixels, which is only right for a
// texture the graphics card knows as sRGB: the game's is not, so they are mixed here, in linear light. A pixel
// with no weight keeps its bytes as they are.
// texture0: the eye's picture; texture1: the weights.
float4 blendMain(float4 position : SV_Position) : SV_Target {
    pictureMetrics = metricsOf(texture0);
    const int2 last = int2(pictureMetrics.zw) - 1;
    const int2 at = int2(position.xy);
    const float4 here = texture0.Load(int3(at, 0));
    // The weights towards the right, below, left and above: the first two are kept with the neighbours there.
    float4 weights;
    weights.x = texture1.Load(int3(min(at + int2(1, 0), last), 0)).a;
    weights.y = texture1.Load(int3(min(at + int2(0, 1), last), 0)).g;
    weights.zw = texture1.Load(int3(at, 0)).zx;
    if (dot(weights, float4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        return here;
    }
    // Along the stronger of the two directions only, as the reference does.
    const bool sideways = max(weights.x, weights.z) > max(weights.y, weights.w);
    const int2 next = sideways ? int2(1, 0) : int2(0, 1);
    const float2 amounts = sideways ? weights.xz : weights.yw;  // towards the neighbour after, and the one before
    const float2 shares = amounts / (amounts.x + amounts.y);
    const float3 light = linearOf(here.rgb);
    const float3 after = linearOf(texture0.Load(int3(min(at + next, last), 0)).rgb);
    const float3 before = linearOf(texture0.Load(int3(max(at - next, int2(0, 0)), 0)).rgb);
    const float3 mixed = shares.x * lerp(light, after, amounts.x) + shares.y * lerp(light, before, amounts.y);
    return float4(srgbOf(mixed), here.a);
}
