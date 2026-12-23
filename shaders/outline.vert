#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in vec4 aSmooth;
layout(location = 3) in vec4 aColor;
layout(location = 4) in vec4 iRow0;
layout(location = 5) in vec4 iRow1;
layout(location = 6) in vec4 iRow2;
layout(location = 7) in vec4 iTint;
layout(location = 8) in vec4 iParams;
layout(location = 0) out vec3 vWorld;
layout(location = 1) flat out vec4 vInfo;  // opacity, clip height, glow
#include "instance.glsl"

// The ink line: the back of every shape, pushed outwards by a few hand-wobbled pixels.
void main() {
    vec3 p = placeVertex();
    vec3 n = normalize(rotateNormal(aSmooth.xyz));
    vec2 dir = plane(n);
    float len = max(length(dir), 1e-3);
    float wobble = 0.55 + 0.9 * hash(floor(aPos.xy * 37.0) + floor(aPos.zx * 23.0) + F.up.w + iParams.x);
    float px = clamp(F.right.w * 0.045, 1.0, 3.4) * wobble * aSmooth.w * (1.0 - iParams.y);
    vWorld = p;
    vInfo = vec4(iTint.a, iParams.z, iParams.y, 0.0);
    vec4 c = F.viewProj * vec4(p, 1.0);
    c.xy += dir / len * px * 2.0 / F.screen.xy;
    c.z += 0.00012;
    gl_Position = c;
}
