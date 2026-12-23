#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D bloom;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

// A film curve: deep blacks, a long shoulder, so fire can be bright without the land being pale.
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main() {
    float night = F.sunColor.w;
    vec3 c = texture(scene, vUv).rgb;
    // haze: the far side of the picture sinks into the air of the valley
    vec3 air = F.ambient.rgb * 0.34 + F.sunColor.rgb * 0.10;
    float far = smoothstep(0.62, 0.0, vUv.y);
    vec2 drift = vec2(F.sunDir.w * 0.012, 0.0);
    c = mix(c, air, far * (0.10 + 0.22 * fbm(vUv * vec2(3.0, 5.0) + drift)));
    c += texture(bloom, vUv).rgb * (0.9 + 0.6 * night);

    c = film(c * mix(1.38, 1.62, night));
    c = pow(c, vec3(1.0 / 1.18));
    // little colour in the land, so that blood, ochre and fire have it to themselves
    float l = dot(c, vec3(0.3, 0.59, 0.11)), warm = smoothstep(0.05, 0.40, c.r - c.b);
    c = max(mix(vec3(l), c, mix(0.76, 1.0, warm)), 0.0);
    c *= mix(vec3(0.90, 0.98, 1.10), vec3(1.05, 1.0, 0.91), smoothstep(0.08, 0.55, l));
    c += (hash(gl_FragCoord.xy + fract(F.sunDir.w) * 61.0) - 0.5) * 0.018;

    float v = length((vUv - 0.5) * vec2(1.12, 1.0));
    c *= mix(1.0, 0.36, smoothstep(0.34, 0.84, v));
    oColor = vec4(c, 1.0);
}
