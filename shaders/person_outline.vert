#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
#include "person.glsl"
layout(location = 0) out vec3 vWorld;
layout(location = 1) flat out vec4 vInfo;  // opacity, clip height, glow
void main() {
    vec3 p = placeVertex(), n = turnNormal(aNormal.xyz);
    vec2 dir = plane(n);
    dir /= max(length(dir), 1e-3);
    float px = clamp(F.right.w * 0.010, 0.6, 1.5) * (1.0 + 0.3 * dot(dir, vec2(0.6, -0.8))) * aNormal.w;
    vWorld = p;
    vInfo = vec4(P.params.y, 1e6, 0.0, 0.0);
    vec4 c = F.viewProj * vec4(p, 1.0);
    c.xy += dir * px * 2.0 / F.screen.xy * c.w;
    c.z += 0.00004 * c.w;
    if (aNormal.w < 0.02) c.z = 2.0 * c.w;      // linings and lashes have none
    gl_Position = c;
}
