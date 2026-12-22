// taa.hlsl - the mod's own smoothing of an eye's picture over frames (TAA): each pixel of the result is this frame's
// picture around it, weighed by how far each pixel's middle is from it with the frame's shift, mixed with the last
// result where the pixel's point was then, which is held to the colours around the pixel now. One compute shader,
// run by src/stereo/taa.cpp; its sums are in taa_maths.h, and its compiled code in taa_shaders.cpp, which says how it
// is made.
#include "taa_maths.h"

// As TaaConstants in taa.h.
cbuffer Constants : register(b0) {
    // From (x, y, depth, 1) of a pixel, x and y from -1 at the left and bottom edge to 1 at the right and top one in
    // the picture without the frame's shift, to the same point in the last picture (src/stereo/eye_motion.h).
    float4x4 still;      // for what stands still in the world
    float4x4 carried;    // for what moves with the cab the player sits in
    float2 size;         // of the picture, pixels
    float2 shift;        // of this frame's picture, pixels: x to the right, y down
    float carriedDepth;  // pixels of a greater depth, which is nearer, are the cab's; above 1: none are
    float history;       // 1, or 0 in a frame with no picture before it
    float depthScale;    // of the depth range: a point so many metres ahead has the depth offset / metres - scale
    float turn;          // the frame's place among 64, for the noise the colours are rounded with
    float3 across;       // the weights of the pixels of the column before, of the pixel's own and of the one after
    float unusedToo;
    float3 down;         // and of the rows
};

Texture2D<float4> picture : register(t0);       // this frame's, as the game drew it: sRGB values
Texture2D<float> depthImage : register(t1);     // this frame's: 1 is nearest
Texture2D<float> lastDepth : register(t2);      // the last frame's
Texture2D<float4> lastSmoothed : register(t3);  // the last result
RWTexture2D<float4> smoothed : register(u0);
SamplerState between : register(s0);  // mixes the four pixels around a place, and stops at the picture's edges

// Where the lenses' hidden area is drawn (src/stereo/hidden_area.cpp): nothing is seen there.
static const float kHiddenDepth = 1.0;

float3 spaceOf(float3 colour) {
    return float3(lumaOf(colour.r, colour.g, colour.b), orangeOf(colour.r, colour.b),
                  limeOf(colour.r, colour.g, colour.b));
}

float3 colourOf(float3 space) {
    return float3(redOf(space.x, space.y, space.z), greenOf(space.x, space.z), blueOf(space.x, space.y, space.z));
}

// The last result at a place between its pixels, in pixels: the Catmull-Rom curve over 4 x 4 of them, read as five
// mixes of four, without the four corners, whose weights are small (Jimenez 2016).
float3 lastAt(float2 place) {
    const float2 middle = floor(place - 0.5) + 0.5;  // of the pixel before the place, each way
    const float2 along = place - middle;
    const float2 before = float2(cubicBefore(along.x), cubicBefore(along.y));
    const float2 beyond = float2(cubicBeyond(along.x), cubicBeyond(along.y));
    const float2 after = float2(cubicAfter(along.x), cubicAfter(along.y));
    const float2 inner = float2(cubicAt(along.x), cubicAt(along.y)) + after;  // of the two pixels around the place
    const float2 first = (middle - 1.0) / size;
    const float2 mid = (middle + after / inner) / size;
    const float2 third = (middle + 2.0) / size;
    const float4 weights = float4(inner.x * before.y, before.x * inner.y, beyond.x * inner.y, inner.x * beyond.y);
    const float centre = inner.x * inner.y;
    const float3 sum = lastSmoothed.SampleLevel(between, float2(mid.x, first.y), 0.0).rgb * weights.x +
                       lastSmoothed.SampleLevel(between, float2(first.x, mid.y), 0.0).rgb * weights.y +
                       lastSmoothed.SampleLevel(between, mid, 0.0).rgb * centre +
                       lastSmoothed.SampleLevel(between, float2(third.x, mid.y), 0.0).rgb * weights.z +
                       lastSmoothed.SampleLevel(between, float2(mid.x, third.y), 0.0).rgb * weights.w;
    return sum / (centre + weights.x + weights.y + weights.z + weights.w);
}

[numthreads(8, 8, 1)]
void taaMain(uint3 id : SV_DispatchThreadID) {
    const int2 at = int2(id.xy);
    const int2 end = int2(size) - 1;
    const float4 here = picture.Load(int3(at, 0));
    const float depth = depthImage.Load(int3(at, 0));
    if (depth >= kHiddenDepth) {
        smoothed[id.xy] = here;
        return;
    }

    // This frame's colour for the pixel, and the box of the colours around it: their mean and deviation, within the
    // least and the most of them.
    float3 now = float3(0.0, 0.0, 0.0);
    float3 sum = float3(0.0, 0.0, 0.0);
    float3 squares = float3(0.0, 0.0, 0.0);
    float3 least = float3(1.0, 1.0, 1.0);
    float3 most = float3(-1.0, -1.0, -1.0);
    for (int row = -1; row <= 1; row++) {
        for (int column = -1; column <= 1; column++) {
            const float3 colour = spaceOf(picture.Load(int3(clamp(at + int2(column, row), 0, end), 0)).rgb);
            now += colour * (across[column + 1] * down[row + 1]);
            sum += colour;
            squares += colour * colour;
            least = min(least, colour);
            most = max(most, colour);
        }
    }
    const float3 mean = sum / 9.0;
    const float3 deviation = sqrt(max(squares / 9.0 - mean * mean, 0.0));
    const float3 low = max(least, mean - kBoxSpread * deviation);
    const float3 high = min(most, mean + kBoxSpread * deviation);

    // The nearest of the pixel and the four beside it tells where the pixel's point was: an edge's pixels, which are
    // partly of what is behind it, then go with the edge. Never the hidden area's depth.
    int2 nearest = int2(0, 0);
    float nearestDepth = depth;
    const int2 beside[4] = {int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1)};
    for (int i = 0; i < 4; i++) {
        const float other = depthImage.Load(int3(clamp(at + beside[i], 0, end), 0));
        if (other > nearestDepth && other < kHiddenDepth) {
            nearestDepth = other;
            nearest = beside[i];
        }
    }
    const float2 pixel = float2(at + nearest) + 0.5 - shift;
    const float4 seen = float4(pixel.x / size.x * 2.0 - 1.0, 1.0 - pixel.y / size.y * 2.0, nearestDepth, 1.0);
    float4 then;
    if (nearestDepth > carriedDepth) {
        then = mul(carried, seen);
    } else {
        then = mul(still, seen);
    }
    const float2 was = float2(then.x / then.w * 0.5 + 0.5, 0.5 - then.y / then.w * 0.5) * size;
    const float2 motion = was - pixel;
    const float2 place = float2(at) + 0.5 + motion;  // of the pixel's point in the last result, pixels

    float3 result = now;
    if (history > 0.0 && then.w > 0.0 && all(place > 0.0) && all(place < size)) {
        // The farthest of the four depths around where the point was: nearer than the point was, something hid it.
        const float4 depths = lastDepth.GatherRed(between, place / size);
        const float farthest = min(min(depths.x, depths.y), min(depths.z, depths.w));
        const float hidden = hiddenShare(then.z / then.w, farthest, depthScale);
        // The last result, held to the box: from the box's middle towards its colour, as far as the box goes.
        const float3 middle = 0.5 * (low + high);
        const float3 half = 0.5 * (high - low);
        const float3 off = spaceOf(max(lastAt(place), 0.0)) - middle;
        const float3 last = middle + off * clipShare(off.x, off.y, off.z, half.x, half.y, half.z);
        const float current = currentShare(length(motion), hidden, history);
        result = lerp(now, last, historyShare(current, now.x, last.x));
    }
    // Rounded to a byte up or down by chance, as often as the rest is large: so a small share of this frame still
    // moves the colour.
    const float rounding = (roundingNoise(float(id.x), float(id.y), turn) - 0.5) / 255.0;
    smoothed[id.xy] = float4(saturate(colourOf(result) + rounding), here.a);
}
