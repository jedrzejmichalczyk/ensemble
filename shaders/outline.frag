#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) flat in vec4 vInfo;
layout(location = 0) out vec4 oColor;
void main() {
    if (vWorld.y > vInfo.y || vInfo.z > 0.5 || hash(floor(gl_FragCoord.xy)) >= vInfo.x) discard;
    oColor = vec4(fogOfWar(INK * (0.6 + F.ambient.rgb), vWorld), 1.0);
}
