#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D bloom;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
    vec3 c = texture(scene, vUv).rgb + texture(bloom, vUv).rgb * 0.8;
    c = c / (1.0 + max(c - 0.75, 0.0) * 0.6);
    float v = length((vUv - 0.5) * vec2(1.15, 1.0));
    c *= 1.0 - smoothstep(0.42, 0.85, v) * 0.55;
    c *= 0.97 + 0.05 * hash(gl_FragCoord.xy);
    oColor = vec4(c, 1.0);
}
