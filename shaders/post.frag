#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D bloom;
layout(set = 2, binding = 2) uniform sampler2D air;
layout(set = 2, binding = 3) uniform sampler2D wide;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;

// A film curve: deep blacks, a long shoulder, so fire can be bright without the land being pale.
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

// Shade where surfaces close in on each other. Samples come in opposite pairs, so a plane never darkens itself.
float crevices(float d) {
    float turn = 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))), sum = 0.0;
    vec2 unit = F.right.w / F.screen.xy;
    float slack = 0.02 + 0.0010 * abs(d);      // half floats grow coarse far from the middle
    const int N = 9;
    for (int i = 0; i < N; ++i) {
        float r = 0.07 + 0.95 * pow((float(i) + 0.5) / float(N), 1.5), a = turn + float(i) * 2.39996;
        vec2 o = vec2(cos(a), sin(a)) * r * unit;
        float h = 0.5 * (clamp(texture(scene, vUv + o).a, d - 7.0, d + 7.0) + clamp(texture(scene, vUv - o).a, d - 7.0, d + 7.0)) - d;
        sum += clamp((h - slack) / (0.35 * r + 0.05), 0.0, 1.0) * (1.0 - smoothstep(1.2, 3.5, h));
    }
    return sum / float(N);
}

void main() {
    float night = F.sunColor.w;
    vec4 s = texture(scene, vUv);
    vec3 c = s.rgb;
    float bright = dot(c, vec3(0.3, 0.6, 0.1));
    if (s.a > -60.0 && F.focus.w >= 0.0)      // portraits do without: the ground behind them is seen nearly edge on
        c *= mix(vec3(1.0), vec3(0.30, 0.31, 0.36), crevices(s.a) * (1.0 - smoothstep(0.6, 1.4, bright)));
    vec2 px = 2.0 / F.screen.xy;       // the march is dithered; four taps smooth it out
    vec4 haze = 0.25 * (texture(air, vUv + px * vec2(0.9, 0.4)) + texture(air, vUv + px * vec2(-0.4, 0.9))
                        + texture(air, vUv + px * vec2(-0.9, -0.4)) + texture(air, vUv + px * vec2(0.4, -0.9)));
    c = c * haze.a + haze.rgb;
    c += texture(bloom, vUv).rgb * 0.22 + texture(wide, vUv).rgb * mix(0.75, 1.3, night);   // a tight glow and a wide one

    c = film(c * mix(1.45, 1.75, night));
    c = pow(c, vec3(1.0 / 1.12));
    // little colour in the land, so that blood, ochre and fire have it to themselves
    float l = dot(c, vec3(0.3, 0.59, 0.11)), warm = smoothstep(0.04, 0.35, c.r - c.b);
    c = max(mix(vec3(l), c, mix(0.74, 1.04, warm)), 0.0);
    c *= mix(vec3(0.88, 0.98, 1.12), vec3(1.06, 1.0, 0.90), smoothstep(0.06, 0.50, l));   // cold shade, warm light
    c = mix(c, c * c * (3.0 - 2.0 * c), 0.35);
    c += (hash(gl_FragCoord.xy + fract(F.sunDir.w) * 61.0) - 0.5) * 0.014;
    float v = length((vUv - 0.5) * vec2(1.12, 1.0));
    c *= mix(1.0, 0.58, smoothstep(0.40, 0.90, v));
    oColor = vec4(c, 1.0);
}
