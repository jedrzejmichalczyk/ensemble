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
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec4 vColor;
layout(location = 3) out vec4 vTint;
layout(location = 4) out vec4 vParams;
layout(location = 5) out vec3 vOrigin;
#include "instance.glsl"

void main() {
    vec3 p = placeVertex();
    vWorld = p;
    vNormal = normalize(rotateNormal(aNormal.xyz));
    vColor = aColor;
    vTint = iTint;
    vParams = iParams;
    vOrigin = vec3(iRow0.w, iRow1.w, iRow2.w);
    gl_Position = F.viewProj * vec4(p, 1.0);
}
