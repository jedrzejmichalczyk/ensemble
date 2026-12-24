#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "cover.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) flat in vec4 vInfo;
layout(location = 0) out vec4 oColor;
void main() {
    thin(vInfo.x);
    if (vWorld.y > vInfo.y || vInfo.z > 0.5) discard;
    oColor = vec4(fogOfWar(INK * 0.55 * (0.4 + F.ambient.rgb), vWorld, 1.0), nearness(vWorld));
}
