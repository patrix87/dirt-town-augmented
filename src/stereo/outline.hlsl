// outline.hlsl - the game's outline shader, outline_fs, written again from its compiled code, with the mod's ring and
// the player's choices: the width of each type of outline, the black ink's for each kind of thing (machines, the
// ground and nature, grade sticks, everything else). The game's pipeline takes it in the place of its own: the same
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
//
// The types the player sets (src/common/settings.h): the black ink, with a width of its own for machines, for the
// ground and nature, around grade sticks (kind 4) and for everything else; the white edge (kind 1) and the coloured
// highlights (kinds 2 and 3). With the game's width for all of them, this shader draws what the game's does, but for
// the ring's diagonals and the spot of the chain on machines (showsAimDot).

// How far across and up the ring's 4 diagonal places are, as a share of its 4 straight ones. The game's is 0.7071:
// between pixels at a width of one pixel, where a stick a pixel or two wide is missed by the pixel next to it, which
// gives distant sticks lines beside them. At 0.5 every place is on a pixel (the width is in whole pixels,
// src/stereo/outline_choices.cpp). tools/outline_check.py compiles this file with the game's value to compare the two.
#ifndef RING_DIAGONAL
#define RING_DIAGONAL 0.5
#endif

// The game's view block (cbuffer V_0, 2128 bytes): only the rows this shader reads, at the game's places.
cbuffer View : register(b0, space3) {
    float4 invViewProj0 : packoffset(c4);  // columns of the matrix from the picture to the world around the camera:
    float4 invViewProj1 : packoffset(c5);  // x, y, z (for the chain's spot only) and w
    float4 invViewProj2 : packoffset(c6);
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
    float4 gateRing : packoffset(c118);    // rgb: the edge of kind 3; w: no shader of the game reads it: kStrengths
    float4 aimDot : packoffset(c131);      // where the chain would hook on: xyz: from the camera; w: metres around it
    float4 aimDotColor : packoffset(c132); // rgb
};

// The player's choices, which the mod writes where no shader of the game reads (src/stereo/outline_choices.h, which
// has the same numbers): kChoicesMark, plus 4 bits each for the widths in pixels of the white edge, the coloured
// highlights, the black ink around grade sticks, on machines and on the ground and nature, and a bit for things
// tagged. The black ink's width on everything else is the game's own constant, outline.x, which the game's ground
// shaders read too, for the dark rings they draw. A width is in whole pixels; 0 is none of that type. Under 2^24, so a
// float holds it exactly.
// With the mark, the strength of each type is in gateRing.w, which no shader of the game reads either: 4 bits each,
// for the black ink on everything else, the white edge, the coloured highlights, the black ink around grade sticks,
// on machines and on the ground and nature, each 16 less sixteenths of the line drawn: 0 is all of it, 15 a
// sixteenth. A width below a whole pixel is drawn a pixel wide and that much fainter, so the player's share changes
// the look from the least to all of it, also where 100 % is a pixel (a headset's eye), and the ring stays on whole
// pixels (the reason is above, at RING_DIAGONAL). Under 2^24 too.
// Without the mark the constants are the game's own: its one width for every type, around things, all of the line.
// tools/outline_check.py compiles this file with GAME_CHOICES, which leaves the choices out, to compare it with the
// game's shader.
static const float kChoicesMark = 8388608.0;  // 2^23
static const uint kTaggedBit = 20;
static const float kSixteenths = 16.0;

// A tagged thing, a machine or the ground and nature: the mod has the game's pipelines that draw it (by their pixel
// shader, src/stereo/outline_tags.h) write, for a machine, its normal kMachineScale times as short, with the blend
// constant of the eyes' scene passes; for the ground and nature, its depth negated (no depth is below 0). No other
// shader of the game reads the normals image (dxc -dumpbin of all 135, build 27535554). Here the normal and the depth
// are made whole again, so the marks are as before, and the thing takes the black ink's width of its type. The game's
// normals are 0.4 to 3 long (kinds over 4 count as 4: up to 3.5 here), so a machine's are 0.006 to 0.055, between
// kMachineLeast and kMachineMost; one without a normal (under 0.3) stays under kMachineLeast, so stays without one.
// The lengths alone could not tell a third group apart: anything under 0.3 is a thing without a normal.
static const float kMachineScale = 64.0;
static const float kMachineLeast = 0.005;
static const float kMachineMost = 0.06;
static const uint kUntagged = 0;
static const uint kMachine = 1;
static const uint kNature = 2;

struct Choices {
    float ink;  // widths in pixels: the black ink on everything else
    float white;
    float colour;
    float sticks;    // the black ink around grade sticks
    float machines;  // the black ink on machines
    float nature;    // and on the ground and nature
    bool tagged;     // some things are tagged
    // How much of each type's line is drawn, 1/16 to 1, in the same order.
    float inkStrength;
    float whiteStrength;
    float colourStrength;
    float sticksStrength;
    float machinesStrength;
    float natureStrength;
};

// How much of a line is drawn, from its 4 bits in kStrengths: 16 less that many sixteenths.
float strengthAt(uint bits, uint at) {
    return (kSixteenths - (float)((bits >> at) & 15)) / kSixteenths;
}

Choices choicesOf() {
    Choices choices;
    choices.ink = outline.x;
    choices.white = outline.x;
    choices.colour = outline.x;
    choices.sticks = outline.x;
    choices.machines = outline.x;
    choices.nature = outline.x;
    choices.tagged = false;
    choices.inkStrength = 1.0;
    choices.whiteStrength = 1.0;
    choices.colourStrength = 1.0;
    choices.sticksStrength = 1.0;
    choices.machinesStrength = 1.0;
    choices.natureStrength = 1.0;
#ifndef GAME_CHOICES
    if (toolRing.w >= kChoicesMark) {
        const uint bits = (uint)(toolRing.w - kChoicesMark);
        choices.white = (float)(bits & 15);
        choices.colour = (float)((bits >> 4) & 15);
        choices.sticks = (float)((bits >> 8) & 15);
        choices.machines = (float)((bits >> 12) & 15);
        choices.nature = (float)((bits >> 16) & 15);
        choices.tagged = ((bits >> kTaggedBit) & 1) != 0;
        const uint strengths = (uint)gateRing.w;
        choices.inkStrength = strengthAt(strengths, 0);
        choices.whiteStrength = strengthAt(strengths, 4);
        choices.colourStrength = strengthAt(strengths, 8);
        choices.sticksStrength = strengthAt(strengths, 12);
        choices.machinesStrength = strengthAt(strengths, 16);
        choices.natureStrength = strengthAt(strengths, 20);
    }
#endif
    return choices;
}

// The black ink's width on a thing of this type.
float inkWidthOf(uint type, Choices choices) {
    if (type == kMachine) {
        return choices.machines;
    }
    return type == kNature ? choices.nature : choices.ink;
}

// How much of the black ink is drawn on a thing of this type.
float inkStrengthOf(uint type, Choices choices) {
    if (type == kMachine) {
        return choices.machinesStrength;
    }
    return type == kNature ? choices.natureStrength : choices.inkStrength;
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

// Whether this pixel shows the spot where the chain would hook on. The game's shaders of the ground, the grass, trees
// and rocks paint it on what they draw, and that of the machines on things of kind 4 only, so on a truck, which the
// chain does hook on, there was none (product owner, 2026-12-27). Here it is on everything with a depth: where the
// game has painted it too, it is the same disc in the same colour. The place in the world is found by the depth alone,
// so it is right for an eye drawn beside the camera as well.
bool showsAimDot(float2 ndc, float depth) {
    const float4 middle = mad(invViewProj1, ndc.y, invViewProj0 * ndc.x) + invViewProj3;
    const float along = (1.0 / depth - middle.w) / invViewProj2.w;
    const float3 place = (middle.xyz + invViewProj2.xyz * along) * depth;
    return lengthOf(place - aimDot.xyz) < aimDot.w;
}

float4 inked(float3 lit, float amount) {
    const float3 dark = (ink.rgb + lit) * 0.35;
    return float4((dark - lit) * amount + lit, 1.0);
}

// A highlight's colour over the picture, as much of it as its type's strength: all of it as the game draws it.
float4 highlighted(float3 lit, float3 colour, float strength) {
    if (strength >= 1.0) {
        return float4(colour, 1.0);
    }
    return float4((colour - lit) * strength + lit, 1.0);
}

// The normal and depth at a place, a tagged thing's made whole again; type: of the thing there.
// A depth below 0 is always made whole again, even in a picture whose block has not the mod's choices (a mirror's):
// only a tagged pipeline writes one (review of 2026-12-23).
float4 ndAt(float2 at, bool tagged, out uint type) {
    float4 place = ndTexture.Sample(ndSampler, at);
    type = kUntagged;
    if (place.w < 0.0) {
        type = kNature;
        place.w = -place.w;
    } else if (tagged) {
        const float placeLength = lengthOf(place.xyz);
        if (placeLength > kMachineLeast && placeLength < kMachineMost) {
            type = kMachine;
            place.xyz = place.xyz * kMachineScale;
        }
    }
    return place;
}

// A thing no ink edge is drawn against: one without a normal, as the game has it, one whose type has no black ink,
// and a grade stick (a thing of kind 4: a normal over 2.75 long) when the black ink does not go around them.
bool edgeless(float4 place, uint type, Choices choices) {
    return hasNoNormal(place) || inkWidthOf(type, choices) < 0.5 ||
           (choices.sticks < 0.5 && lengthOf(place.xyz) > 2.75);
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
void lookAround(float2 uv, float4 nd, float kind, float width, bool tagged, bool forWhite, bool forColour,
                bool forInk, inout float strongest, inout float nearest) {
    const float2 ring = width * 2.0 / post01.xy;
    for (int i = 0; i < 8; ++i) {
        uint type;
        const float4 place = ndAt(kRing[i] * ring + uv, tagged, type);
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

float4 outline_fs(float4 position : SV_Position, float2 uv : TEXCOORD0, float2 ndc : TEXCOORD1) : SV_Target {
    const float3 lit = litTexture.Sample(litSampler, uv).rgb;
    const Choices choices = choicesOf();
    uint type;
    const float4 nd = ndAt(uv, choices.tagged, type);
#ifndef GAME_CHOICES
    [branch] if (aimDot.w > 0.0 && nd.w < kSky) {
        if (showsAimDot(ndc, nd.w)) {
            return float4(aimDotColor.rgb, 1.0);
        }
    }
#endif
    const float normalLength = lengthOf(nd.xyz);
    const bool marked = normalLength > kMarked;
    float kind = 0.0;
    if (marked) {
        kind = round((normalLength - 1.0) * 2.0);
    }

    if (caveB.z > 0.5 && kind < 1.5) {
        // The types that go around things, each on a ring of its width: one ring for those of the same width, so the
        // game's 8 places when all three are; none for a type that is not drawn. The first ring has the width of the
        // ink around grade sticks, the second the white edge's when it is another, the third the coloured
        // highlights' when it is neither. A loop the compiler keeps as one: with the three rings written out, the
        // graphics card took 0.04 ms more for the first alone (tools/outline_check.py --time, RTX 4090).
        const bool ink = choices.sticks > 0.5;
        const bool white = choices.white > 0.5;
        const bool colour = choices.colour > 0.5;
        const bool whiteWithInk = white && choices.white == choices.sticks;
        const bool colourWithInk = colour && choices.colour == choices.sticks;
        const bool whiteAlone = white && !whiteWithInk;
        const bool colourWithWhite = whiteAlone && colour && !colourWithInk && choices.colour == choices.white;
        const bool colourAlone = colour && !colourWithInk && !colourWithWhite;
        float strongest = 0.0;
        float nearest = kSky;
        [loop] for (int ring = 0; ring < 3; ++ring) {
            float width = choices.sticks;
            bool walked = ink || whiteWithInk || colourWithInk;
            bool forWhite = whiteWithInk;
            bool forColour = colourWithInk;
            bool forInk = ink;
            if (ring == 1) {
                width = choices.white;
                walked = whiteAlone;
                forWhite = true;
                forColour = colourWithWhite;
                forInk = false;
            } else if (ring == 2) {
                width = choices.colour;
                walked = colourAlone;
                forWhite = false;
                forColour = true;
                forInk = false;
            }
            [branch] if (walked) {
                lookAround(uv, nd, kind, width, choices.tagged, forWhite, forColour, forInk, strongest, nearest);
            }
        }
        if (strongest > 0.4) {
            if (strongest > 1.5) {
                return highlighted(lit, float3(1.0, 1.0, 1.0), choices.whiteStrength);
            }
            if (strongest > 0.75) {
                return highlighted(lit, toolRing.rgb, choices.colourStrength);
            }
            return highlighted(lit, gateRing.rgb, choices.colourStrength);
        }
        if (strongest > 0.0) {
            return inked(lit, inkLeft(ndc, nearest) * choices.sticksStrength);
        }
    }

    // The ink of the pixel's own type, at that type's width. At 0 the pixel would only be compared with itself, and
    // get no ink: the test only saves that work.
    const float inkWidth = inkWidthOf(type, choices);
    if (inkWidth < 0.5 || kind > 3.5) {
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
    uint types[4];
    places[0] = ndAt(float2(uv.x - beside.x, uv.y), choices.tagged, types[0]);
    places[1] = ndAt(float2(beside.x + uv.x, uv.y), choices.tagged, types[1]);
    places[2] = ndAt(float2(uv.x, uv.y - beside.y), choices.tagged, types[2]);
    places[3] = ndAt(float2(uv.x, beside.y + uv.y), choices.tagged, types[3]);

    // How much the depth bends at this pixel, across and up, as a share of its depth.
    float across = 0.0;
    if (!(edgeless(places[0], types[0], choices) || edgeless(places[1], types[1], choices))) {
        across = places[0].w - nd.w * 2.0 + places[1].w;
    }
    float up = 0.0;
    if (!(edgeless(places[2], types[2], choices) || edgeless(places[3], types[3], choices))) {
        up = places[2].w - nd.w * 2.0 + places[3].w;
    }
    float bend = (abs(up) + abs(across)) / max(nd.w, 0.5);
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
            uint placeType = types[i];
            if (far) {
                place = ndAt(kBeside[i] * pixel + uv, choices.tagged, placeType);
            }
            if (edgeless(place, placeType, choices)) {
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
    float amount = inkLeft(ndc, nd.w) * edge * inkStrengthOf(type, choices);
    if (fade >= 0.0) {
        amount = amount * fade;
    }
    return inked(lit, amount);
}
