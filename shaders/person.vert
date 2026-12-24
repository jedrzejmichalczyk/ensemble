#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
#include "person.glsl"
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColor;
layout(location = 3) out vec3 vRest;            // the spot on the sculpture, where paint and scars stay put
layout(location = 4) flat out int vStuff;
layout(location = 5) out vec4 vAlong;           // the way hair runs, and how far across its lock this is
layout(location = 6) out vec3 vStrand;          // from root to tip, which lock, and how thin the hair grows
void main() {
    vWorld = placeVertex();
    vNormal = turnNormal(aNormal.xyz);
    vColor = aColor;
    vRest = aPos;
    vStuff = int(aBone.w);
    vAlong = vec4(dot(aAlong.xyz, aAlong.xyz) > 0.1 ? turnNormal(aAlong.xyz) : vec3(0.0), aAlong.w);
    vStrand = aStrand.xyz;
    gl_Position = F.viewProj * vec4(vWorld, 1.0);
}
