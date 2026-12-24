#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) in vec4 iPosSize;
layout(location = 1) in vec4 iColor;
layout(location = 2) in vec4 iInfo;    // shape, rotation, seed, flat
layout(location = 0) out vec2 vUv;     // -1..1
layout(location = 1) out vec4 vColor;
layout(location = 2) flat out vec4 vInfo;
layout(location = 3) out vec3 vWorld;
void main() {
    const vec2 corners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
    vUv = corners[gl_VertexIndex];
    float c = cos(iInfo.y), s = sin(iInfo.y);
    vec2 q = mat2(c, s, -s, c) * (vUv * vec2(1.0 + max(-iInfo.w, 0.0), 1.0)) * iPosSize.w;
    vec3 off = iInfo.w > 0.5 ? vec3(q.x, 0.0, q.y) : F.right.xyz * q.x + F.up.xyz * q.y;
    vWorld = iPosSize.xyz + off;
    vColor = iColor;
    vInfo = iInfo;
    gl_Position = F.viewProj * vec4(vWorld, 1.0);
    if (iInfo.w > 0.5) gl_Position.z -= 0.004;  // decals win against bumpy ground
}
