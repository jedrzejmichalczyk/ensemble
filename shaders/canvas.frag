#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec2 vUv;
layout(std140, set = 3, binding = 1) uniform Canvas {   // mirrors Canvas in src/game/scene.h
    vec4 year;      // x how green it is, y how far autumn has got, z how hard it storms, w how near a fire is
    vec4 tribe;     // rgb their pigment, w 1 where there is a wall behind them, 2 where they are in the water
    vec4 land;      // x where the ground is, y which piece of country, z how sharp it is, w small: hardly anything can be told apart
} C;
layout(location = 0) out vec4 oColor;

// What a portrait is painted on: the country they live in, at this hour and in this weather, laid in with a broad brush and out of focus.
float ridge(float x, float rough) { return 0.62 * noise(vec2(x, 3.0)) + 0.26 * noise(vec2(x * 2.3 + 7.0, 5.0)) + rough * (0.5 - abs(noise(vec2(x * 5.1, 9.0)) - 0.5)); }

vec3 country(vec2 at) {     // at: aside and up from the horizon, as tangents
    float night = F.sunColor.w, snow = F.ambient.w, soft = mix(0.030, 0.008, C.land.z), side = at.x + C.land.y;
    vec3 sun = F.sunColor.rgb, sky_ = F.ambient.rgb;
    // the light side of a face stands against the dark side of the sky, and the other way about
    float across = smoothstep(-0.34, 0.34, at.x);
    vec3 zenith = sky_ * vec3(0.72, 0.92, 1.18) * 0.85, low = sky_ * vec3(1.25, 1.15, 1.02) + sun * vec3(0.20, 0.15, 0.10) * (1.0 - 0.5 * night);
    vec3 c = mix(low, zenith, smoothstep(0.02, 0.22, at.y));
    float bank = fbm(vec2(side * 9.0 + F.sunDir.w * 0.010, at.y * 22.0) + 3.0), torn = fbm(vec2(side * 20.0 - F.sunDir.w * 0.014, at.y * 40.0) + 11.0);
    float cloud = smoothstep(0.44, 0.70, bank * 0.7 + torn * 0.3 + 0.16 * C.year.z);
    c = mix(c, mix(low * 1.18, zenith * 0.80, smoothstep(0.35, 0.75, torn)), cloud * 0.75);
    c = mix(c, sky_ * 0.92, C.year.z * 0.8);
    c += sun * vec3(1.0, 0.82, 0.62) * 0.16 * exp(-dot(vec2(at.x - 0.30, at.y - 0.10), vec2(at.x - 0.30, at.y - 0.10)) * 16.0) * (1.0 - night) * (1.0 - C.year.z);
    if (night > 0.3) {
        vec2 q = vec2(side, at.y) * 26.0, id = floor(q);
        vec2 o = fract(q) - 0.5 - (hash2(id) - 0.5) * 0.6;
        c += vec3(0.55, 0.68, 0.95) * smoothstep(0.17, 0.02, length(o)) * step(0.80, hash(id + 5.0)) * (0.5 + 0.5 * sin(F.sunDir.w * 1.7 + hash(id) * 40.0)) * 0.5 * (night - 0.3) * (1.0 - cloud) * smoothstep(0.06, 0.2, at.y);
        float veil = noise(vec2(side * 4.0 + F.sunDir.w * 0.03, 1.0)) - 0.5, over = (at.y - 0.13 - veil * 0.14) * 6.0;
        c += vec3(0.05, 0.30, 0.18) * smoothstep(-0.1, 0.15, over) * exp(-max(over, 0.0) * 2.2) * snow * (0.5 + 0.8 * noise(vec2(side * 30.0, F.sunDir.w * 0.2))) * (1.0 - C.year.z) * night;
    }
    // two ranges of mountains, the nearer with snow in its gullies
    for (int i = 0; i < 2; ++i) {
        float k = float(i), s = side * mix(8.0, 11.0, k) + k * 31.0, h = mix(0.030, 0.006, k) + mix(0.085, 0.060, k) * ridge(s, 0.5);
        float in_ = smoothstep(soft * 0.5, -soft * 0.5, at.y - h);
        // the slope falls to one side or the other: one lies in the light, the other in the shade
        float slope = ridge(s + 0.10, 0.5) - ridge(s - 0.10, 0.5), lee = clamp(0.5 + slope * 2.4 + 0.5 * (noise(vec2(side * 60.0 + at.y * 70.0, at.y * 40.0 + k * 9.0)) - 0.5), 0.0, 1.0);
        vec3 rock = mix(vec3(0.17, 0.155, 0.15), vec3(0.115, 0.10, 0.095), k) * (sky_ * 1.2 + sun * 0.55 * smoothstep(0.35, 0.65, lee));
        vec3 white = (sky_ * 1.05 + sun * 0.42 * smoothstep(0.35, 0.65, lee)) * 0.62;
        rock = mix(rock, white, smoothstep(0.62, 0.80, noise(vec2(side * 44.0, at.y * 30.0 + k * 5.0)) * 0.45 + clamp(at.y / max(h, 0.01), 0.0, 1.0) * 0.55 + 0.35 * snow));
        c = mix(c, mix(rock, low * 0.75, mix(0.48, 0.24, k) + 0.3 * C.year.z), in_);
    }
    // the edge of the forest
    float x = side * 90.0, id = floor(x), f = fract(x) - 0.5, tall = 0.006 + 0.026 * hash(vec2(id, 3.0)) + 0.016 * noise(vec2(side * 9.0, 8.0));
    float tip = tall * (1.0 - 1.5 * abs(f)) + 0.012 * noise(vec2(x * 5.0, at.y * 90.0));
    vec3 needles = mix(vec3(0.050, 0.068, 0.046), vec3(0.24, 0.125, 0.028), step(0.62, hash(vec2(id, 7.0))) * C.year.y * (1.0 - snow));
    needles = mix(needles, vec3(0.20, 0.23, 0.27), snow * 0.55 * noise(vec2(x * 3.0, at.y * 60.0)));
    c = mix(c, needles * (sky_ * 1.5 + sun * 0.7) + low * 0.10, smoothstep(soft * 0.7, -soft * 0.7, at.y - tip) * 0.94);
    if (at.y < 0.0) {       // the ground, coming towards the eye
        float far = (eyeAt().y - C.land.x) / max(-at.y, 0.004);
        vec2 p = vec2(at.x * far, far) + C.land.y * 7.0;
        float fine = mix(0.35, 1.0, C.land.z), n = fbm(p * 0.9) * 0.6 + noise(p * vec2(3.5, 2.0)) * 0.4, blade = noise(p * vec2(17.0, 6.0));
        vec3 straw = vec3(0.235, 0.185, 0.085), green = vec3(0.120, 0.150, 0.045), rust = vec3(0.255, 0.115, 0.040);
        vec3 turf = mix(straw, green, clamp(C.year.x * (0.45 + n), 0.0, 1.0) * 0.8);
        turf = mix(turf, rust, C.year.y * smoothstep(0.38, 0.68, n) * 0.75);
        turf = mix(turf, vec3(0.165, 0.120, 0.080), smoothstep(0.52, 0.72, noise(p * 0.7 + 4.0)) * 0.5) * (0.72 + 0.45 * mix(0.5, blade, fine) + 0.25 * n);
        turf = mix(turf, vec3(0.44, 0.48, 0.55) * (0.85 + 0.25 * n), smoothstep(0.25, 0.75, snow * 1.5 - n * 0.6));
        vec3 g = turf * (sky_ * 1.25 + sun * 0.62);
        if (C.tribe.w > 1.5) {      // the lake: dark where one looks down into it, and further off the sky lies on it
            float t = F.sunDir.w, wave = noise(p * vec2(3.0, 7.0) + vec2(t * 0.35, t * 0.2)) + 0.5 * noise(p * vec2(8.0, 17.0) - vec2(t * 0.5, 0.0));
            g = mix(vec3(0.030, 0.062, 0.070) * (sky_ * 1.6 + sun * 0.4), mix(zenith, vec3(dot(zenith, vec3(0.33))), 0.45) * 0.62, clamp(0.10 + 0.55 * smoothstep(0.75, 1.15, wave) + 0.5 * smoothstep(3.0, 14.0, far), 0.0, 0.9));
        }
        c = mix(g, mix(c, low * 0.6, 0.5), smoothstep(7.0, 60.0, far) * 0.75);
    }
    return c;
}

void main() {
    vec2 at = (vUv - 0.5) * vec2(2.0, -2.0) * F.lens.x * vec2(F.screen.x / F.screen.y, 1.0);
    vec3 c;
    if (C.tribe.w > 0.5 && C.tribe.w < 1.5) {
        c = caveWall(at * 9.0 + C.land.y * 5.0) * (F.ambient.rgb * 1.8 + vec3(0.34, 0.27, 0.20));
    } else {
        vec3 d = normalize(F.right.xyz * at.x + F.up.xyz * at.y - toEye());
        vec2 level = vec2(at.x, d.y / max(length(d.xz), 1e-3));
        // every dab of the brush takes its colour from one spot of the land
        vec3 sum = vec3(0.0);
        for (int i = 0; i < 2; ++i) {       // two coats, laid across each other
            float turn = i == 0 ? 0.22 : -0.60;
            vec2 q = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * level * mix(vec2(42.0, 130.0), vec2(90.0, 240.0), C.land.z);
            q.x += hash(vec2(floor(q.y), float(i))) * 7.0;
            vec2 dab = (hash2(floor(q) + float(i) * 17.0) - 0.5) * mix(vec2(0.020, 0.0085), vec2(0.006, 0.003), C.land.z) * (1.0 - 0.8 * C.land.w);
            sum += country(level + dab) * (0.93 + 0.14 * noise(q * vec2(0.7, 5.0) + 3.0));
        }
        c = sum * 0.5;
        if (C.year.z > 0.05) {      // driven snow
            float streak = noise(vec2(at.x * 30.0 + at.y * 46.0 + F.sunDir.w * 9.0, (at.y - at.x * 0.35) * 260.0));
            c = mix(c, F.ambient.rgb * 1.5, smoothstep(0.70, 0.92, streak) * C.year.z * 0.5);
        }
    }
    // a fire somewhere behind their shoulder, its light swimming in the dark
    if (C.year.w > 0.0) {
        float t = F.sunDir.w, flick = 0.82 + 0.18 * sin(t * 9.0) * sin(t * 5.3 + 1.0);
        vec2 o = at / F.lens.x - vec2(0.62, -0.62);
        c += vec3(1.0, 0.36, 0.09) * exp(-dot(o, o) * 1.5) * 0.36 * flick * C.year.w;
        for (int i = 0; i < 7; ++i) {
            float k = float(i), up = fract(t * (0.07 + 0.03 * hash(vec2(k, 1.0))) + hash(vec2(k, 2.0)));
            vec2 e = at / F.lens.x - vec2(0.15 + 0.95 * hash(vec2(k, 3.0)) + 0.12 * sin(t * 0.7 + k * 2.0), -1.0 + 1.9 * up);
            float r = 0.030 + 0.060 * hash(vec2(k, 4.0)), l = length(e);
            c += vec3(1.0, 0.42, 0.12) * (smoothstep(r, r * 0.80, l) * 0.55 + smoothstep(r, r * 0.97, l) * smoothstep(r * 0.80, r * 0.92, l) * 0.5) * smoothstep(0.0, 0.15, up) * (1.0 - up) * 0.45 * C.year.w;
        }
    }
    float v = length((vUv - vec2(0.56, 0.46)) * vec2(1.05, 1.0));
    c *= mix(1.0, 0.42, smoothstep(0.26, 0.85, v));
    c = mix(c, c * (0.4 + C.tribe.rgb * 2.2), 0.30 * smoothstep(0.25, 0.75, v));     // the corners take the colour of the tribe
    oColor = vec4(c, -20000.0);
}
