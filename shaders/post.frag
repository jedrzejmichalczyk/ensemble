#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D bloom;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
    float night = F.sunColor.w;
    vec3 c = texture(scene, vUv).rgb + texture(bloom, vUv).rgb * (0.8 + 0.5 * night);
    c = c / (1.0 + max(c - 0.75, 0.0) * 0.6);

    // richer pigment, firmer tones, cool shadows against warm paper
    float l = dot(c, vec3(0.3, 0.59, 0.11));
    c = max(mix(vec3(l), c, 1.02), 0.0);
    c = mix(c, c * c * (3.0 - 2.0 * min(c, 1.0)), 0.16 * (1.0 - night));
    c *= mix(vec3(0.95, 0.97, 1.07), vec3(1.02, 1.0, 0.96), smoothstep(0.12, 0.6, l));
    c = mix(c, pow(c, vec3(0.76)) * 1.04 + vec3(0.008, 0.014, 0.030), night);  // moonlight you can still play by

    // paper: fibres and tooth, fixed to the sheet
    vec2 f = gl_FragCoord.xy;
    float fibre = noise(vec2(f.x * 0.09 + f.y * 0.03, f.y * 0.55)) - 0.5;
    float tooth = noise(f * 0.55) - 0.5;
    c *= 1.0 + fibre * 0.045 + tooth * 0.06 + (hash(f) - 0.5) * 0.03;

    // edges of the page, closing in like torchlight after dusk
    float v = length((vUv - 0.5) * vec2(1.15, 1.0));
    v += (noise(vUv * 7.0) - 0.5) * 0.06 + night * 0.012 * sin(F.sunDir.w * 7.0 + noise(vec2(F.sunDir.w * 3.0)) * 4.0);
    vec3 edge = mix(vec3(0.62, 0.50, 0.40), vec3(0.55, 0.47, 0.54), night);
    c *= mix(vec3(1.0), edge, smoothstep(0.44 - 0.08 * night, 0.86, v));
    oColor = vec4(c, 1.0);
}
