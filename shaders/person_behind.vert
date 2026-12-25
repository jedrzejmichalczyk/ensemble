#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
#include "person.glsl"
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
void main() {
    vWorld = placeVertex();
    vNormal = turnNormal(aNormal.xyz);
    gl_Position = F.viewProj * vec4(vWorld + normalize(cross(F.right.xyz, F.up.xyz)) * 0.9, 1.0);      // only what stands a good way in front counts: not the grass about their feet
}
