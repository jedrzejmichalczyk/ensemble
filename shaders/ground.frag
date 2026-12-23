#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(set = 2, binding = 3) uniform sampler2D paintMap;   // r trails, g forest floor, b contact shade; one texel per tile
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 0) out vec4 oColor;
void main() {
    vec3 paint = texture(paintMap, vWorld.xz / F.screen.z).rgb;
    float h = vWorld.y + (noise(vWorld.xz * 1.7) - 0.5) * 0.25;
    vec3 grass = mix(vec3(0.50, 0.47, 0.24), vec3(0.60, 0.52, 0.27), fbm(vWorld.xz * 0.35));
    grass = mix(grass, vec3(0.36, 0.33, 0.20), paint.g);
    vec3 c = mix(vec3(0.74, 0.62, 0.42), grass, smoothstep(0.12, 0.35, h));
    c = mix(c, vec3(0.62, 0.49, 0.33), smoothstep(0.08, 0.4, paint.r));
    c = mix(c, vec3(0.45, 0.39, 0.33), smoothstep(0.82, 0.66, vNormal.y));
    c *= 1.0 - 0.45 * paint.b;
    oColor = vec4(fogOfWar(shade(c, normalize(vNormal), vWorld, plane(vWorld)), vWorld), 1.0);
}
