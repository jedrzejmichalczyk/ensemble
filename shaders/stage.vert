#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in float aLit;
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out float vLit;
void main() {
    vWorld = aPos;
    vNormal = aNormal;
    vLit = aLit;
    gl_Position = F.viewProj * vec4(aPos, 1.0);
}
