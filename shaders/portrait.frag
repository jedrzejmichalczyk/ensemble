#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "pictures.glsl"
#include "film.glsl"
PICTURE(0, scene);
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
layout(std140, set = 3, binding = 1) uniform Cut { vec4 part; } C;      // xy the share of the picture that was used, zw one pixel of it

// A portrait is developed like the valley, with a glow of its own.
void main() {
    vec2 at = vUv * C.part.xy;
    vec3 c = texture(AT(scene), at).rgb, glow = vec3(0.0);
    float turn = hash(gl_FragCoord.xy) * 0.9, all = 0.0;
    for (int i = 0; i < 32; ++i) {
        float a = float(i) * 2.39996 + turn, k = (float(i) + 0.5) / 32.0, r = 26.0 * k * F.screen.y / 260.0, weight = 1.0 - k * 0.7;
        vec3 s = texture(AT(scene), clamp(at + vec2(cos(a), sin(a)) * r * C.part.zw, vec2(0.0), C.part.xy - C.part.zw)).rgb;
        glow += min(s, vec3(2.5)) * smoothstep(0.45, 1.3, dot(s, vec3(0.3, 0.6, 0.1))) * weight, all += weight;
    }
    c = develop(c + glow / all * 0.30);
    float v = length((vUv - 0.5) * vec2(1.05, 1.0));
    c *= mix(1.0, 0.75, smoothstep(0.45, 0.78, v));
    c += (hash(gl_FragCoord.xy + fract(F.sunDir.w) * 61.0) - 0.5) * 0.012;
    oColor = vec4(c, 1.0);
}
