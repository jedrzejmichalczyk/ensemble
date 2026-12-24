#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in uvec4 aGrain;
layout(location = 3) in vec4 aColor;
layout(location = 4) in vec4 iRow0;
layout(location = 5) in vec4 iRow1;
layout(location = 6) in vec4 iRow2;
layout(location = 7) in vec4 iTint;
layout(location = 8) in vec4 iParams;
layout(location = 0) out vec2 vGrain;
layout(location = 1) flat out int vKind;
layout(location = 2) flat out float vBare;
#include "instance.glsl"
void main() {
    vec3 p = placeVertex();
    p.y = min(p.y, iParams.z);
    vGrain = vec2(aGrain.xy) / 255.0;
    vKind = int(aGrain.z);
    vBare = aColor.a == 0.0 ? bare() : 0.0;
    gl_Position = F.shadowProj * vec4(p, 1.0);
}
