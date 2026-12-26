#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in vec4 vInfo;  // shape, rotation, seed, flat
layout(location = 3) in vec3 vWorld;
layout(location = 0) out vec4 oColor;  // premultiplied

// The order of game::Shape.
const int PUFF = 0, LEAF = 1, CHIP = 2, SPARK = 3, RIPPLE = 4, DROP = 5, RING = 6, SHADOW = 7, FLAME = 8, SKULL = 9, HEART = 10, BLAZE = 12, POINT = 13;

float aa;  // one pixel in shape units
float inside(float d) { return 1.0 - smoothstep(-aa, aa, d); }
// Ink rim just inside an edge; fades out when the shape is too small to carry a line.
float rim(float d) {
    float w = clamp(aa * 1.7, 0.09, 0.3);
    return smoothstep(-w - aa, -w + aa, d) * smoothstep(0.55, 0.22, aa) * 0.45;
}

void main() {
    int shape = int(vInfo.x + 0.5);
    vec2 p = vUv;
    float seed = vInfo.z * 61.0, r = length(p), turn = atan(p.y, p.x);
    aa = max(length(fwidth(vUv)) * 0.6, 1e-3);
    vec3 fill = vColor.rgb;
    float a = 0.0, ink = 0.0;
    vec2 around = vec2(cos(turn), sin(turn));  // noise on a circle has no seam

    if (shape == PUFF) {
        float curl = fbm(p * 1.6 + seed);  // smoke, dust and breath have no edge
        a = smoothstep(1.0, 0.15, r + (curl - 0.5) * 0.9) * (0.55 + 0.6 * curl);
        fill *= 0.75 + 0.5 * curl + 0.15 * p.y;
    } else if (shape == LEAF) {
        float d = abs(p.x - 0.12 * p.y * p.y) - 0.5 * (1.0 - p.y * p.y);
        a = inside(d) * inside(abs(p.y) - 0.96);
        fill *= p.x > 0.12 * p.y * p.y ? 1.12 : 0.88;
        ink = max(rim(d), inside(abs(p.x - 0.12 * p.y * p.y) - 0.05) * step(aa, 0.3) * 0.6);
    } else if (shape == CHIP) {
        float d = max(max(dot(p, vec2(0.94, 0.34)) - 0.55 - 0.2 * hash(vec2(seed, 1.0)), dot(p, vec2(-0.87, 0.5)) - 0.5),
                      max(dot(p, vec2(-0.2, -0.98)) - 0.42 - 0.25 * hash(vec2(seed, 2.0)), dot(p, vec2(0.1, 0.99)) - 0.7));
        a = inside(d);
        fill *= p.y + p.x * 0.3 > 0.05 ? 1.2 : 0.85;
        ink = rim(d);
    } else if (shape == SPARK) {
        float star = max(0.0, 1.0 - (abs(p.x * p.y) * 14.0 + r * 0.9));
        a = clamp(smoothstep(0.42, 0.2, r) + star + 0.35 * max(1.0 - r, 0.0), 0.0, 1.0);
        fill *= 1.0 + 1.2 * smoothstep(0.35, 0.0, r);
    } else if (shape == RIPPLE) {
        float d = abs(r - 0.82 - 0.09 * (noise(around * 2.6 + seed + F.up.w * 0.31) - 0.5)) - max(0.022, aa * 0.6);
        a = inside(d) * smoothstep(0.25, 0.45, noise(around * 2.0 + seed * 5.0)) * 0.4;
    } else if (shape == DROP) {
        float y = clamp(p.y, -0.35, 0.95);
        float d = length(p - vec2(0.0, y)) - 0.55 * (0.95 - y) / 1.3;
        a = inside(d);
        fill = mix(fill, vec3(0.93), inside(length(p - vec2(-0.16, -0.36)) - 0.13) * 0.7);
        ink = rim(d) * 0.8;
    } else if (shape == RING) {
        // chalk dragged round by hand: the two ends overshoot each other and the dust breaks up
        float sweep = turn / 6.2832 + 0.5;
        float wander = 0.05 * (noise(around * 1.7 + seed) - 0.5) + 0.035 * (sweep - 0.5) * smoothstep(0.0, 0.08, min(sweep, 1.0 - sweep));
        float width = max(0.045 + 0.04 * noise(around * 3.0 + seed * 2.0), aa);
        float d = abs(r - 0.86 - wander) - width;
        float gaps = smoothstep(0.18, 0.28, noise(around * 2.4 + seed * 7.0));
        float dust = 0.7 + 0.3 * smoothstep(0.25, 0.6, noise(p * 23.0 + seed));
        a = inside(d) * gaps * dust;
        float under = inside(d - max(0.05, aa * 1.2)) * gaps * 0.55;  // a charcoal edge keeps it legible on sand
        fill = mix(INK, fill, a / max(max(a, under), 1e-4));
        a = max(a, under);
    } else if (shape == POINT) {
        // the head of an arrow, barbed: one half in the light, the other in the shade, and dark all round it
        float across = abs(p.y), d = max(across - 0.31 * (0.92 - p.x), (-0.42 - 0.80 * across - p.x) * 0.78);
        a = inside(d + 0.09);
        fill *= (p.y < 0.0 ? 1.18 : 0.74) + 0.30 * smoothstep(0.12, 0.0, across);
        float under = inside(d) * 0.85;
        fill = mix(INK, fill, a / max(max(a, under), 1e-4));
        a = max(a, under);
    } else if (shape == SHADOW) {
        a = smoothstep(1.0, 0.25, r + (noise(p * 4.0 + seed) - 0.5) * 0.35);
    } else if (shape == FLAME) {
        float lick = noise(vec2(p.y * 2.6 - F.sunDir.w * 5.0, seed)) - 0.5;
        float x = p.x - lick * 0.45 * (p.y + 1.0) * 0.5;
        float y = clamp(p.y, -0.4, 0.95);
        float d = length(vec2(x, p.y - y)) - 0.56 * (0.95 - y) / 1.35;
        a = inside(d);
        fill = mix(fill * vec3(0.9, 0.55, 0.35), fill * vec3(1.15, 1.2, 0.9), inside(length(vec2(x * 1.6, p.y + 0.35)) - 0.45));
    } else if (shape == SKULL) {
        float d = min(length(p - vec2(0.0, 0.22)) - 0.64, max(abs(p.x) - 0.36, abs(p.y + 0.46) - 0.3));
        a = inside(d);
        float holes = min(min(length((p - vec2(-0.27, 0.1)) * vec2(1.0, 1.15)) - 0.19, length((p - vec2(0.27, 0.1)) * vec2(1.0, 1.15)) - 0.19),
                          length((p - vec2(0.0, -0.2)) * vec2(1.6, 1.0)) - 0.1);
        float teeth = max(abs(fract(p.x * 4.2) - 0.5) / 4.2 - 0.03, abs(p.y + 0.6) - 0.14);
        ink = max(rim(d), max(inside(holes), inside(teeth) * step(abs(p.x), 0.3)));
    } else if (shape == HEART) {
        vec2 q = vec2(abs(p.x), p.y);  // two lobes resting on a point
        float d = min(length(q - vec2(0.34, 0.25)) - 0.42, max(dot(q - vec2(0.0, -0.82), vec2(0.761, -0.648)), q.y));
        d += (noise(p * 3.0 + seed) - 0.5) * 0.07;
        a = inside(d);
        fill = mix(fill, vec3(0.95, 0.85, 0.7), inside(length(p - vec2(-0.36, 0.24)) - 0.11) * 0.6);
        ink = rim(d);
    } else if (shape == BLAZE) {
        float t = F.sunDir.w * (0.9 + 0.2 * vInfo.z) + seed, y = clamp(p.y * 0.5 + 0.5, 0.0, 1.0);        // at the rim of the picture a little less than nothing
        float x = p.x + (noise(vec2(y * 2.4 - t * 1.7, seed)) - 0.5) * y * 0.85 + (noise(vec2(y * 7.0 - t * 4.1, seed + 3.0)) - 0.5) * y * 0.22;
        float body = 1.0 - abs(x) / mix(0.66, 0.16, pow(y, 0.7));
        float heat = body * 1.05 + (fbm(vec2(x * 2.7 + seed, y * 1.9 - t * 1.9)) - 0.5) * 1.7 + (fbm(vec2(x * 7.0 - seed, y * 4.4 - t * 3.4)) - 0.5) * 0.9 - y * 0.92 + 0.10;
        heat *= smoothstep(0.02, 0.12, y);
        a = smoothstep(0.02, 0.30, heat);
        fill = mix(vec3(0.42, 0.045, 0.006), vec3(1.25, 0.34, 0.040), smoothstep(0.10, 0.46, heat));
        fill = mix(fill, vec3(2.1, 1.10, 0.34), smoothstep(0.46, 1.05, heat));
    } else {
        a = smoothstep(1.0, 0.45, r);
    }

    bool glows = shape == SPARK || shape == FLAME;
    vec3 light = shape == RING || shape == SHADOW || shape == POINT ? vec3(1.0)
               : F.ambient.rgb + F.sunColor.rgb * 0.6 + pointLights(vWorld, vec3(0, 1, 0));
    vec3 c = glows ? fill * 2.8 : mix(fill, INK, ink) * light;
    a *= vColor.a * (staged() ? 1.0 : smoothstep(0.35, 0.6, textureLod(AT(sightMap), vWorld.xz / F.screen.z, 0.0).g));
    if (shape == BLAZE) c = fill;
    oColor = vec4(c * a, shape == BLAZE ? a * 0.55 : a);
}
