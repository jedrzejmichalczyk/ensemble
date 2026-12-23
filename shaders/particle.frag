#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in vec4 vInfo;
layout(location = 3) in vec3 vWorld;
layout(location = 0) out vec4 oColor;  // premultiplied
void main() {
    int shape = int(vInfo.x + 0.5);
    float r = length(vUv), a = smoothstep(1.0, 0.85, r);
    if (shape == 4 || shape == 6) a = smoothstep(0.72, 0.8, r) * smoothstep(1.0, 0.92, r);
    if (shape == 7) a = smoothstep(1.0, 0.2, r);
    bool glows = shape == 3 || shape == 8;
    vec3 c = glows ? vColor.rgb * 2.5 : vColor.rgb * (shape == 6 ? vec3(1.0) : F.ambient.rgb + F.sunColor.rgb * 0.6 + pointLights(vWorld, vec3(0, 1, 0)));
    a *= vColor.a * smoothstep(0.35, 0.6, texture(sightMap, vWorld.xz / F.screen.z).g);
    oColor = vec4(c * a, a);
}
