#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(set = 2, binding = 3) uniform sampler2D heightMap;   // r = ground height at tile corners, (N+1)^2 texels
layout(location = 0) in vec3 vWorld;
layout(location = 0) out vec4 oColor;                       // premultiplied
void main() {
    vec2 uv = (vWorld.xz + 0.5) / (F.screen.z + 1.0);
    float depth = -texture(heightMap, uv).r;
    if (depth < 0.0) discard;
    vec3 c = mix(vec3(0.42, 0.52, 0.48), vec3(0.14, 0.24, 0.28), smoothstep(0.0, 1.2, depth));
    float line = smoothstep(0.90, 0.97, sin(depth * 26.0 - F.sunDir.w * 1.4 + noise(vWorld.xz * 1.5) * 5.0));
    c = mix(c, vec3(0.86, 0.86, 0.76), line * smoothstep(0.7, 0.05, depth) * 0.7);
    c *= F.ambient.rgb + F.sunColor.rgb * 0.7 * shadow(vWorld) + pointLights(vWorld, vec3(0, 1, 0));
    float a = mix(0.55, 0.95, smoothstep(0.0, 0.7, depth));
    float known = smoothstep(0.35, 0.6, texture(sightMap, vWorld.xz / F.screen.z).g);
    a = mix(1.0, a, known);
    oColor = vec4(fogOfWar(c, vWorld) * a, a);
}
