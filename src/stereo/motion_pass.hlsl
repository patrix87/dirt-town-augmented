// motion_pass.hlsl - where each pixel of an eye's picture was in the picture of the frame before, from the depth of
// the pixel and the eye's two cameras: the game makes no such image. One compute shader, run by
// src/stereo/motion_pass.cpp; its compiled code is in motion_pass_shaders.cpp, which says how it is made.

// As MotionConstants in motion_pass.h.
cbuffer Constants : register(b0) {
    // From (x, y, depth, 1) of a pixel, x and y from -1 at the left and bottom edge to 1 at the right and top one in
    // the picture without the frame's shift, to the same point in the last picture (src/stereo/eye_motion.h).
    float4x4 still;       // for what stands still in the world
    float4x4 carried;     // for what moves with the cab the player sits in
    float2 size;          // of the picture, pixels
    float2 shift;         // of this frame's picture, pixels: x to the right, y down
    float carriedDepth;   // pixels of a greater depth, which is nearer, are the cab's; above 1: none are
};

Texture2D<float> depthImage : register(t0);
RWTexture2D<float2> motionImage : register(u0);

// For each pixel, how far to go from it to where it was, in pixels, x to the right and y down: what DLSS asks for.
[numthreads(8, 8, 1)]
void motionMain(uint3 id : SV_DispatchThreadID) {
    const float depth = depthImage[id.xy];
    const float2 pixel = float2(id.xy) + 0.5 - shift;
    const float4 now = float4(pixel.x / size.x * 2.0 - 1.0, 1.0 - pixel.y / size.y * 2.0, depth, 1.0);
    float4 then;
    if (depth > carriedDepth) {
        then = mul(carried, now);
    } else {
        then = mul(still, now);
    }
    float2 motion = float2(0.0, 0.0);
    if (then.w > 0.0) {  // else the point was not ahead of the eye
        const float2 was = float2(then.x / then.w * 0.5 + 0.5, 0.5 - then.y / then.w * 0.5) * size;
        motion = was - pixel;
    }
    motionImage[id.xy] = motion;
}
