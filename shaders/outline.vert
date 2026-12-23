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

// The ink line: the back of every shape, pushed outwards by a few pixels of living pen.
void main() {
    vec3 p = placeVertex();
    vec3 n = normalize(rotateNormal(aSmooth.xyz));
    vec2 dir = plane(n);
    dir /= max(length(dir), 1e-3);
    // swells and thins smoothly along the shape; three drawings taken in turn make it boil
    vec2 along = vec2(aPos.x + 0.7 * aPos.z, aPos.y - 0.6 * aPos.z) * 7.0;
    float swell = 0.55 + 0.95 * noise(along + mod(F.up.w, 3.0) * 0.37 + iParams.x * 13.0);
    float weight = 1.0 + 0.3 * dot(dir, vec2(0.6, -0.8));  // heavier on the side away from the light
    float px = clamp(F.right.w * 0.042, 0.8, 3.8) * swell * weight * aSmooth.w * (1.0 - iParams.y);
    vWorld = p;
    vInfo = vec4(iTint.a, iParams.z, iParams.y, 0.0);
    vec4 c = F.viewProj * vec4(p, 1.0);
    c.xy += dir * px * 2.0 / F.screen.xy;
    c.z += 0.00012;
    gl_Position = c;
}
