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
void main() {
    vWorld = placeVertex();
    vNormal = turnNormal(aNormal.xyz);
    vColor = aColor;
    vRest = aPos;
    vStuff = int(aBone.w);
    gl_Position = F.viewProj * vec4(vWorld, 1.0);
}
