// outline.hlsl - the game's outline shader, outline_fs, written again from its compiled code, with the mod's ring and
// the player's choices for each type of outline: its width, whether it goes around things or on their edge, and
// whether it has a real size, as a line on the thing would. The game's pipeline takes it in the place of its own: the same inputs, constants,
// textures and samplers. Its compiled code is in outline_shaders.cpp, which says how it is made;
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
//
// The three types the player sets (src/common/settings.h): the black ink (kind 4 and every other edge), the white
// edge (kind 1) and the coloured highlights (kinds 2 and 3). With the game's width for all three, all of them around
// things and none of real size, this shader draws what the game's does, but for the ring's diagonals.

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
    float4 toolRing : packoffset(c117);    // rgb: the edge of kind 2; w: no shader of the game reads it: kChoices
    float4 gateRing : packoffset(c118);    // rgb: the edge of kind 3
};

// The player's choices, which the mod writes where no shader of the game reads (src/stereo/outline_choices.h, which
// has the same numbers): kChoicesMark, plus the white edge's width, plus 32 times the coloured highlights', plus 1024
// times the ink's millimetres, plus 32768 times a bit for each choice. A width is in whole pixels, or in millimetres
// for a type of real size; 0 is none of that type. The black ink's width in pixels is the game's own constant,
// outline.x, which the game's ground shaders read too, for the dark rings they draw. Without the mark the constants
// are the game's own: its one width for every type, around things. tools/outline_check.py compiles this file with
// GAME_CHOICES, which leaves the choices out, to compare it with the game's shader.
static const float kChoicesMark = 4194304.0;
static const uint kInkOnEdge = 1;      // the ink on the pixels of the thing itself: of the nearer of two at an edge
static const uint kWhiteOnEdge = 2;    // the white edge on the pixels of the thing the player is about to use
static const uint kColourOnEdge = 4;   // the coloured highlights on the pixels of their things
static const uint kInkReal = 8;        // each type's lines of real size: millimetres on the thing they belong to
static const uint kWhiteReal = 16;
static const uint kColourReal = 32;

// A line of real size is drawn this many pixels wide at most, close up: the product owner's choice (2026-12-22); a
// centimetre is some 50 pixels at 30 cm in a Valve Index. Under one pixel it is one pixel, fainter by as much as it is
// thinner.
static const float kMostPixels = 8.0;

struct Choices {
    float ink;      // width in pixels, or millimetres when of real size
    float white;
    float colour;
    bool inkDrawn;  // a type that is not drawn has no width
    bool whiteDrawn;
    bool colourDrawn;
    bool inkOnEdge;
    bool whiteOnEdge;
    bool colourOnEdge;
    bool inkReal;
    bool whiteReal;
    bool colourReal;
};

Choices choicesOf() {
    Choices choices;
    choices.ink = outline.x;
    choices.white = outline.x;
    choices.colour = outline.x;
    choices.inkDrawn = true;
    choices.whiteDrawn = true;
    choices.colourDrawn = true;
    choices.inkOnEdge = false;
    choices.whiteOnEdge = false;
    choices.colourOnEdge = false;
    choices.inkReal = false;
    choices.whiteReal = false;
    choices.colourReal = false;
#ifndef GAME_CHOICES
    if (toolRing.w >= kChoicesMark) {
        const uint bits = (uint)(toolRing.w - kChoicesMark);
        const uint flags = bits >> 15;
        choices.white = (float)(bits & 31);
        choices.colour = (float)((bits >> 5) & 31);
        choices.inkOnEdge = (flags & kInkOnEdge) != 0;
        choices.whiteOnEdge = (flags & kWhiteOnEdge) != 0;
        choices.colourOnEdge = (flags & kColourOnEdge) != 0;
        choices.inkReal = (flags & kInkReal) != 0;
        choices.whiteReal = (flags & kWhiteReal) != 0;
        choices.colourReal = (flags & kColourReal) != 0;
        if (choices.inkReal) {
            choices.ink = (float)((bits >> 10) & 31);
        }
        choices.inkDrawn = choices.ink > 0.5;
        choices.whiteDrawn = choices.white > 0.5;
        choices.colourDrawn = choices.colour > 0.5;
    }
#endif
    return choices;
}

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

// The way this pixel looks, in the world's axes around the camera, from the eye's own view.
float3 rayAt(float2 ndc) {
    const float4 point4 = mad(invViewProj1, ndc.y, invViewProj0 * ndc.x) + invViewProj3;
    return normalize(point4.xyz / point4.w);
}

// How many pixels wide a line of this many millimetres is on a thing this far ahead of the camera, seen at this
// pixel, unrounded: from the angle between this pixel's way and the next one's up, and the distance along the way.
float realPixels(float millimetres, float2 ndc, float depth) {
    const float3 ray = rayAt(ndc);
    const float pixelAngle = max(lengthOf(rayAt(ndc + float2(0.0, 2.0 / post01.y)) - ray), 0.000001);
    const float3 ahead = -float3(view0.z, view1.z, view2.z);
    const float along = max(depth / max(dot(ray, ahead), 0.001), 0.001);
    return millimetres * 0.001 / (along * pixelAngle);
}

// The width a type's ring and edge are looked for at, in pixels: the player's, or for a real size its pixels on a
// thing this far ahead, whole, from one to kMostPixels.
float widthAt(float value, bool real, float2 ndc, float depth) {
    if (real) {
        return clamp(round(realPixels(value, ndc, depth)), 1.0, kMostPixels);
    }
    return value;
}

// How much of a type's line is drawn on a thing this far ahead: all of it, or for a real size under a pixel as much
// as it is of a pixel.
float shareAt(float value, bool real, float2 ndc, float depth) {
    if (real) {
        return saturate(realPixels(value, ndc, depth));
    }
    return 1.0;
}

// A white or coloured line over the picture: all of it, or as much as is left of a line under a pixel.
float4 coloured(float3 lit, float3 colour, float amount) {
    if (amount >= 1.0) {
        return float4(colour, 1.0);
    }
    return float4((colour - lit) * amount + lit, 1.0);
}

// The strength of a marked kind on a ring, for the types the ring is for: over 1.5 is white, over 0.75 the tool's
// colour, over 0.4 the gate's, over 0 the black ink.
float strengthOf(float kind, bool forWhite, bool forColour, bool forInk) {
    if (kind > 3.5) {
        return forInk ? 0.25 : 0.0;
    }
    if (kind > 2.5) {
        return forColour ? 0.5 : 0.0;
    }
    if (kind > 1.5) {
        return forColour ? 1.0 : 0.0;
    }
    if (kind > 0.5) {
        return forWhite ? 2.0 : 0.0;
    }
    return 0.0;
}

// Looks for marked things on a ring of 8 places around a pixel that is not marked, or of kind 1, at twice this width
// in pixels, for the types that have this width, and keeps the strongest kind found so far and how far ahead of the
// camera the nearest thing of that kind is. A place counts when it is not well behind the pixel; a pixel of kind 1
// sees only kind 2.
void lookAround(float2 uv, float4 nd, float kind, float width, bool forWhite, bool forColour, bool forInk,
                inout float strongest, inout float nearest) {
    const float2 ring = width * 2.0 / post01.xy;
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
            const float strength = strengthOf(placeKind, forWhite, forColour, forInk);
            if (strength > strongest) {
                strongest = strength;
                nearest = place.w;
            } else if (strength == strongest) {
                nearest = min(nearest, place.w);
            }
        }
    }
}

// A pixel of a marked thing is on the thing's edge when one of the 8 pixels around it, this width away, is not of its
// kind (between `above` and `below`) and not well in front of it: a stick one or two pixels wide is edge all over, a
// whole line.
bool onOwnEdge(float2 uv, float4 nd, float width, float above, float below) {
    const float2 pixel = width / post01.xy;
    bool edge = false;
    for (int i = 0; i < 8; ++i) {
        const float4 place = ndTexture.Sample(ndSampler, sign(kRing[i]) * pixel + uv);
        const float placeLength = lengthOf(place.xyz);
        const float placeKind = round((placeLength - 1.0) * 2.0);
        const bool other = placeLength <= kMarked || placeKind < above || placeKind > below;
        if (other && place.w > nd.w * kNotBehind - kBehindBy) {
            edge = true;
        }
    }
    return edge;
}

static const float kAnyKindAbove = 1000000.0;  // more than any kind: kinds over 4 count as 4

float4 outline_fs(float4 position : SV_Position, float2 uv : TEXCOORD0, float2 ndc : TEXCOORD1) : SV_Target {
    const float3 lit = litTexture.Sample(litSampler, uv).rgb;
    const float4 nd = ndTexture.Sample(ndSampler, uv);
    const float normalLength = lengthOf(nd.xyz);
    const bool marked = normalLength > kMarked;
    float kind = 0.0;
    if (marked) {
        kind = round((normalLength - 1.0) * 2.0);
    }
    const Choices choices = choicesOf();

    // Each type's width here: for a real size, its pixels on this pixel's own thing.
    const float inkWidth = widthAt(choices.ink, choices.inkReal, ndc, nd.w);
    const float whiteWidth = widthAt(choices.white, choices.whiteReal, ndc, nd.w);
    const float colourWidth = widthAt(choices.colour, choices.colourReal, ndc, nd.w);

    if (caveB.z > 0.5 && kind < 1.5) {
        // The types that go around things, each on a ring of its width: one ring for those of the same width, so the
        // game's 8 places when all three are; none for a type that is on the edge or not drawn. The first ring has
        // the ink's width, the second the white edge's when it is another, the third the coloured highlights' when
        // it is neither. A loop the compiler keeps as one: with the three rings written out, the graphics card took
        // 0.04 ms more for the first alone (tools/outline_check.py --time, RTX 4090).
        const bool ink = choices.inkDrawn && !choices.inkOnEdge;
        const bool white = choices.whiteDrawn && !choices.whiteOnEdge;
        const bool colour = choices.colourDrawn && !choices.colourOnEdge;
        const bool whiteWithInk = white && whiteWidth == inkWidth;
        const bool colourWithInk = colour && colourWidth == inkWidth;
        const bool whiteAlone = white && !whiteWithInk;
        const bool colourWithWhite = whiteAlone && colour && !colourWithInk && colourWidth == whiteWidth;
        const bool colourAlone = colour && !colourWithInk && !colourWithWhite;
        float strongest = 0.0;
        float nearest = kSky;
        [loop] for (int ring = 0; ring < 3; ++ring) {
            float width = inkWidth;
            bool walked = ink || whiteWithInk || colourWithInk;
            bool forWhite = whiteWithInk;
            bool forColour = colourWithInk;
            bool forInk = ink;
            if (ring == 1) {
                width = whiteWidth;
                walked = whiteAlone;
                forWhite = true;
                forColour = colourWithWhite;
                forInk = false;
            } else if (ring == 2) {
                width = colourWidth;
                walked = colourAlone;
                forWhite = false;
                forColour = true;
                forInk = false;
            }
            [branch] if (walked) {
                lookAround(uv, nd, kind, width, forWhite, forColour, forInk, strongest, nearest);
            }
        }
        // A type of real size is wider around a thing nearer than this pixel, as the ground beside a near stick: when
        // the rings found nothing, one more ring at the most width finds such a thing, and one at its own width tells
        // whether this pixel is that close to it.
        const bool inkReaches = ink && choices.inkReal && inkWidth < kMostPixels;
        const bool whiteReaches = white && choices.whiteReal && whiteWidth < kMostPixels;
        const bool colourReaches = colour && choices.colourReal && colourWidth < kMostPixels;
        [branch] if (strongest == 0.0 && (inkReaches || whiteReaches || colourReaches)) {
            float farStrongest = 0.0;
            float farNearest = kSky;
            lookAround(uv, nd, kind, kMostPixels, whiteReaches, colourReaches, inkReaches, farStrongest, farNearest);
            float value = choices.ink;
            float own = inkWidth;
            if (farStrongest > 1.5) {
                value = choices.white;
                own = whiteWidth;
            } else if (farStrongest > 0.4) {
                value = choices.colour;
                own = colourWidth;
            }
            const float reach = widthAt(value, true, ndc, farNearest);
            if (farStrongest > 0.0 && reach >= kMostPixels) {
                strongest = farStrongest;
                nearest = farNearest;
            } else if (farStrongest > 0.0 && reach > own) {
                lookAround(uv, nd, kind, reach, farStrongest > 1.5, farStrongest > 0.4 && farStrongest < 1.5,
                           farStrongest < 0.4, strongest, nearest);
            }
        }
        if (strongest > 0.4) {
            if (strongest > 1.5) {
                return coloured(lit, float3(1.0, 1.0, 1.0), shareAt(choices.white, choices.whiteReal, ndc, nearest));
            }
            const float share = shareAt(choices.colour, choices.colourReal, ndc, nearest);
            if (strongest > 0.75) {
                return coloured(lit, toolRing.rgb, share);
            }
            return coloured(lit, gateRing.rgb, share);
        }
        if (strongest > 0.0) {
            return inked(lit, inkLeft(ndc, nearest) * shareAt(choices.ink, choices.inkReal, ndc, nearest));
        }
    }

    // The white edge and the coloured highlights on the edge of their own things, for the player who chose that.
    [branch] if (caveB.z > 0.5 && marked && kind < 3.5) {
        if (kind < 1.5) {
            if (choices.whiteDrawn && choices.whiteOnEdge && onOwnEdge(uv, nd, whiteWidth, 0.5, 1.5)) {
                return coloured(lit, float3(1.0, 1.0, 1.0), shareAt(choices.white, choices.whiteReal, ndc, nd.w));
            }
        } else if (choices.colourDrawn && choices.colourOnEdge &&
                   onOwnEdge(uv, nd, colourWidth, kind - 0.5, kind + 0.5)) {
            const float share = shareAt(choices.colour, choices.colourReal, ndc, nd.w);
            if (kind < 2.5) {
                return coloured(lit, toolRing.rgb, share);
            }
            return coloured(lit, gateRing.rgb, share);
        }
    }

    if (!choices.inkDrawn) {
        return float4(lit, 1.0);
    }
    if (kind > 3.5) {
        [branch] if (choices.inkOnEdge && caveB.z > 0.5 && onOwnEdge(uv, nd, inkWidth, 3.5, kAnyKindAbove)) {
            return inked(lit, inkLeft(ndc, nd.w) * shareAt(choices.ink, choices.inkReal, ndc, nd.w));
        }
        return float4(lit, 1.0);
    }
    if (nd.w >= kSky || normalLength < 0.7) {
        return float4(lit, 1.0);
    }

    // The 4 pixels beside this one, a width away; up to 4 widths for a thing that asks for it.
    const bool reaches = normalLength > 1.02 && normalLength < kMarked;
    const float2 pixel = inkWidth / post01.xy;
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
    float bend = (abs(up) + abs(across)) / max(nd.w, 0.5);
    if (choices.inkOnEdge) {
        // Only where this pixel is the nearer one: the edge of the thing in front, not the ground beside it.
        bend = (max(up, 0.0) + max(across, 0.0)) / max(nd.w, 0.5);
    }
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
            // On the edge: not against a thing in front of this pixel, nor one of kind 4: their edge is on themselves.
            if (choices.inkOnEdge && (place.w < nd.w * kNotBehind - kBehindBy || lengthOf(place.xyz) > 2.75)) {
                continue;
            }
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
    float amount = inkLeft(ndc, nd.w) * edge * shareAt(choices.ink, choices.inkReal, ndc, nd.w);
    if (fade >= 0.0) {
        amount = amount * fade;
    }
    return inked(lit, amount);
}
