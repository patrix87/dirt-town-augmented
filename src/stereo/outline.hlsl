// outline.hlsl - the game's outline shader, outline_fs, written again from its compiled code, with the mod's ring and
// the player's choice of where the black ink goes. The game's pipeline takes it in the place of its own: the same
// inputs, constants, textures and samplers. Its compiled code is in outline_shaders.cpp, which says how it is made;
// tools/outline_check.py draws it beside the game's own and compares every pixel.
//
// What the game's shader does (dxc -dumpbin of shaders/outline_fs.dxil, build 27535554), kept here step for step, in
// the same order of sums, so the pictures are the same:
// - The image of normals and depth ("nd") has the normal in xyz and the distance ahead of the camera in w, 100000 or
//   more for the sky. The normal's length says more than its direction: 1 is an ordinary thing; under 0.3 a thing
//   without a normal, which makes no edge; under 0.92 one whose depth edges start at a constant of the game's; 1.02 to
//   1.25 one whose edges are looked for up to 4 times as far and fade; and over 1.25 a marked thing, of kind
//   round((length - 1) * 2): 1 to 4.
// - A pixel that is not marked looks for marked things on a ring of 8 places around it, at twice the outline's width,
//   and takes the strongest kind it finds that is not well behind it: kind 1 gives white, kind 2 and 3 a colour each
//   of the game's constants, kind 4 the black ink, as far away as the nearest thing of kind 4 found. So a marked thing
//   has its edge around it, on the pixels beside it. A pixel of kind 1 looks only for kind 2.
// - A pixel that found nothing, and is not of kind 4, is inked where the depth bends or the normal turns between it
//   and the pixels beside it, one outline's width away: the ink of everything else, on both sides of an edge.
// - The ink is the picture's colour pulled toward a dark mix with the game's ink colour, less with distance.

// The player's choice (outline_ink, src/common/settings.h): one compiled shader for each.
#define INK_AROUND 0  // the game's look
#define INK_ON_EDGE 1 // the ink on the pixels of the thing itself: of the nearer of two things at an edge
#define INK_OFF 2     // no black ink; white and the two colours stay
#ifndef OUTLINE_INK
#define OUTLINE_INK INK_AROUND
#endif

// How far across and up the ring's 4 diagonal places are, as a share of its 4 straight ones. The game's is 0.7071:
// between pixels at a width of one pixel, where a stick a pixel or two wide is missed by the pixel next to it, which
// gives distant sticks lines beside them. At 0.5 every place is on a pixel (the width is in whole pixels,
// src/stereo/eye_camera.cpp). tools/outline_check.py compiles this file with the game's value to compare the two.
#ifndef RING_DIAGONAL
#define RING_DIAGONAL 0.5
#endif

// The game's view block (cbuffer V_0, 2128 bytes): only the rows this shader reads, at the game's places.
cbuffer View : register(b0, space3) {
    float4 invViewProj0 : packoffset(c4);  // columns of the matrix from the picture to the world around the camera:
    float4 invViewProj1 : packoffset(c5);  // x, y (z is not used) and w
    float4 invViewProj3 : packoffset(c7);
    float4 view0 : packoffset(c12);        // columns of the view matrix: their z, negated, is the way the camera looks
    float4 view1 : packoffset(c13);
    float4 view2 : packoffset(c14);
    float4 ground : packoffset(c20);       // x: how fast the ink fades with distance
    float4 outline : packoffset(c25);      // x: width in pixels, y: strength, z: of depth edges, w: of normal edges
    float4 ink : packoffset(c26);          // rgb: the ink's colour
    float4 post01 : packoffset(c49);       // xy: the picture's size in pixels
    float4 caveB : packoffset(c57);        // z: over 0.5, marked things get their edge
    float4 grainD : packoffset(c91);       // z: where depth edges start on things with a normal shorter than 0.92
    float4 toolRing : packoffset(c117);    // rgb: the edge of kind 2
    float4 gateRing : packoffset(c118);    // rgb: the edge of kind 3
};

Texture2D<float4> litTexture : register(t0, space2);
Texture2D<float4> ndTexture : register(t1, space2);
SamplerState litSampler : register(s0, space2);
SamplerState ndSampler : register(s1, space2);

static const float kSky = 100000.0;    // depth of the sky, and more than any thing's
static const float kMarked = 1.25;     // a normal longer than this is a marked thing's
static const float kNotBehind = 0.97;  // a place counts when its depth times this, less kBehindBy, is under the pixel's
static const float kBehindBy = 0.25;   // metres

static const float2 kRing[8] = {
    float2(-1.0, 0.0), float2(1.0, 0.0), float2(0.0, -1.0), float2(0.0, 1.0),
    float2(-RING_DIAGONAL, -RING_DIAGONAL), float2(RING_DIAGONAL, -RING_DIAGONAL),
    float2(-RING_DIAGONAL, RING_DIAGONAL), float2(RING_DIAGONAL, RING_DIAGONAL)};
static const float2 kBeside[4] = {float2(-1.0, 0.0), float2(1.0, 0.0), float2(0.0, -1.0), float2(0.0, 1.0)};

float lengthOf(float3 v) {
    return sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

// 0 to 4 for a normal's length of 1.04 to 1.2: how many widths away such a thing looks for its edges.
float reachOf(float normalLength) {
    return saturate((normalLength - 1.04) * 6.2499967) * 4.0;
}

// A thing without a normal that is not the sky: no edge is drawn against it.
bool hasNoNormal(float4 place) {
    return lengthOf(place.xyz) < 0.3 && place.w < kSky;
}

// How much ink is left at a depth along this pixel's ray: 1 at the camera, less with distance.
float inkLeft(float2 ndc, float depth) {
    const float4 point4 = mad(invViewProj1, ndc.y, invViewProj0 * ndc.x) + invViewProj3;
    const float3 ray = normalize(point4.xyz / point4.w);
    const float3 ahead = -float3(view0.z, view1.z, view2.z);
    const float3 to = ray * (depth / max(dot(ray, ahead), 0.001));
    return exp(-lengthOf(to) * ground.x);
}

float4 inked(float3 lit, float amount) {
    const float3 dark = (ink.rgb + lit) * 0.35;
    return float4((dark - lit) * amount + lit, 1.0);
}

// The strength of a marked kind on the ring: over 1.5 is white, over 0.75 the tool's colour, over 0.4 the gate's,
// over 0 the black ink.
float strengthOf(float kind) {
    if (kind > 3.5) {
#if OUTLINE_INK == INK_AROUND
        return 0.25;
#else
        return 0.0;
#endif
    }
    if (kind > 2.5) {
        return 0.5;
    }
    if (kind > 1.5) {
        return 1.0;
    }
    if (kind > 0.5) {
        return 2.0;
    }
    return 0.0;
}

#if OUTLINE_INK == INK_ON_EDGE
// A pixel of a thing of kind 4 is on the thing's edge when one of the 8 pixels around it, one outline's width away, is
// not of that kind and not well in front of it: a stick one or two pixels wide is edge all over, a whole line.
bool onOwnEdge(float2 uv, float4 nd) {
    const float2 pixel = outline.x / post01.xy;
    bool edge = false;
    for (int i = 0; i < 8; ++i) {
        const float4 place = ndTexture.Sample(ndSampler, sign(kRing[i]) * pixel + uv);
        const float placeLength = lengthOf(place.xyz);
        const bool other = placeLength <= kMarked || round((placeLength - 1.0) * 2.0) < 3.5;
        if (other && place.w > nd.w * kNotBehind - kBehindBy) {
            edge = true;
        }
    }
    return edge;
}
#endif

float4 outline_fs(float4 position : SV_Position, float2 uv : TEXCOORD0, float2 ndc : TEXCOORD1) : SV_Target {
    const float3 lit = litTexture.Sample(litSampler, uv).rgb;
    const float4 nd = ndTexture.Sample(ndSampler, uv);
    const float normalLength = lengthOf(nd.xyz);
    const bool marked = normalLength > kMarked;
    float kind = 0.0;
    if (marked) {
        kind = round((normalLength - 1.0) * 2.0);
    }

    if (caveB.z > 0.5 && kind < 1.5) {
        const float2 ring = outline.x * 2.0 / post01.xy;
        float strongest = 0.0;
        float nearest = kSky;
        for (int i = 0; i < 8; ++i) {
            const float4 place = ndTexture.Sample(ndSampler, kRing[i] * ring + uv);
            const float placeLength = lengthOf(place.xyz);
            const float placeKind = min(round((placeLength - 1.0) * 2.0), 4.0);
            bool found = false;
            if (placeLength > kMarked) {
                if (kind < 0.5) {
                    found = true;
                } else if (placeKind > 1.5) {
                    found = placeKind < 2.5;
                }
            }
            if (found) {
                found = nd.w > place.w * kNotBehind - kBehindBy;
            }
            if (found) {
                strongest = max(strongest, strengthOf(placeKind));
                if (placeKind > 3.5) {
                    nearest = min(nearest, place.w);
                }
            }
        }
        if (strongest > 0.4) {
            if (strongest > 1.5) {
                return float4(1.0, 1.0, 1.0, 1.0);
            }
            if (strongest > 0.75) {
                return float4(toolRing.rgb, 1.0);
            }
            return float4(gateRing.rgb, 1.0);
        }
#if OUTLINE_INK == INK_AROUND
        if (strongest > 0.0) {
            return inked(lit, inkLeft(ndc, nearest));
        }
#endif
    }

#if OUTLINE_INK == INK_OFF
    return float4(lit, 1.0);
#else
    if (kind > 3.5) {
#if OUTLINE_INK == INK_ON_EDGE
        if (caveB.z > 0.5 && onOwnEdge(uv, nd)) {
            return inked(lit, inkLeft(ndc, nd.w));
        }
#endif
        return float4(lit, 1.0);
    }
    if (nd.w >= kSky || normalLength < 0.7) {
        return float4(lit, 1.0);
    }

    // The 4 pixels beside this one, a width away; up to 4 widths for a thing that asks for it.
    const bool reaches = normalLength > 1.02 && normalLength < kMarked;
    const float2 pixel = outline.x / post01.xy;
    float2 beside = pixel;
    if (reaches) {
        beside = reachOf(normalLength) * pixel;
    }
    float4 places[4];
    places[0] = ndTexture.Sample(ndSampler, float2(uv.x - beside.x, uv.y));
    places[1] = ndTexture.Sample(ndSampler, float2(beside.x + uv.x, uv.y));
    places[2] = ndTexture.Sample(ndSampler, float2(uv.x, uv.y - beside.y));
    places[3] = ndTexture.Sample(ndSampler, float2(uv.x, beside.y + uv.y));

    // How much the depth bends at this pixel, across and up, as a share of its depth.
    float across = 0.0;
    if (!(hasNoNormal(places[0]) || hasNoNormal(places[1]))) {
        across = places[0].w - nd.w * 2.0 + places[1].w;
    }
    float up = 0.0;
    if (!(hasNoNormal(places[2]) || hasNoNormal(places[3]))) {
        up = places[2].w - nd.w * 2.0 + places[3].w;
    }
#if OUTLINE_INK == INK_ON_EDGE
    // Only where this pixel is the nearer one: the edge of the thing in front, not the ground beside it.
    float bend = (max(up, 0.0) + max(across, 0.0)) / max(nd.w, 0.5);
#else
    float bend = (abs(up) + abs(across)) / max(nd.w, 0.5);
#endif
    const bool far = reaches && reachOf(normalLength) > 1.0;
    if (far) {
        bend = bend / reachOf(normalLength);
    }
    const bool faint = normalLength < 0.92;
    float least = 0.004;
    if (faint) {
        least = grainD.z;
    }
    const float depthEdge = saturate((bend - least) * 60.0 * outline.z);

    // How far the normal turns between this pixel and the 4 beside it, one width away.
    float turn = 0.0;
    if (!faint) {
        for (int i = 0; i < 4; ++i) {
            float4 place = places[i];
            if (far) {
                place = ndTexture.Sample(ndSampler, kBeside[i] * pixel + uv);
            }
            if (hasNoNormal(place)) {
                continue;
            }
#if OUTLINE_INK == INK_ON_EDGE
            // Not against a thing in front of this pixel, nor one of kind 4: their edge is on themselves.
            if (place.w < nd.w * kNotBehind - kBehindBy || lengthOf(place.xyz) > 2.75) {
                continue;
            }
#endif
            float scale = 1.0;
            if (marked || reaches) {
                scale = 1.0 / normalLength;
            }
            turn = max(turn, 1.0 - dot(nd.xyz * scale, normalize(place.xyz + 0.000001)));
        }
    }

    // Beside a thing that reaches far, the edge fades as that thing's does.
    float fade = -1.0;
    if (!reaches) {
        for (int i = 0; i < 4; ++i) {
            const float placeLength = lengthOf(places[i].xyz);
            if (placeLength > 1.02 && placeLength < kMarked) {
                fade = max(fade, saturate(reachOf(placeLength)));
            }
        }
    }

    const float normalEdge = saturate((turn - 0.25) * 3.0 * outline.w);
    const float edge = saturate(outline.y * max(depthEdge, normalEdge));
    float amount = inkLeft(ndc, nd.w) * edge;
    if (fade >= 0.0) {
        amount = amount * fade;
    }
    return inked(lit, amount);
#endif
}
