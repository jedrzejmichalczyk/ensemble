#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "sky.glsl"
PICTURE(3, paintMap);   // r trodden, g under a roof; one texel per tile
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in float vLit;
layout(location = 0) out vec4 oColor;

// Pigment rubbed or blown on: x aside, y up, how large, which picture (see glyphs.h). They stand where the mouth of the cave leaves room.
void painted(inout vec3 rock, vec2 w, vec2 at, float size, int glyph, vec3 pigment, float turn, float breath) {
    vec2 q = (w - at) / size;
    q = mat2(cos(turn), -sin(turn), sin(turn), cos(turn)) * q;
    q += (vec2(noise(w * 7.0), noise(w * 7.0 + 9.0)) - 0.5) * 0.030;
    q.x += (noise(vec2(w.y * 3.0, F.sunDir.w * 1.7)) - 0.5) * breath;       // by a moving flame they move
    if (max(abs(q.x), abs(q.y)) > 0.49) return;
    vec2 uv = (vec2(glyph % 8, glyph / 8) + vec2(0.5 + q.x, 0.5 - q.y)) / 8.0;
    float a = textureLod(AT(glyphMap), uv, 0.0).r;
    a *= smoothstep(0.12, 0.62, noise(w * 6.0) * 0.6 + noise(w * 23.0) * 0.4) * 0.6 + 0.4;     // flaked, and rubbed into the grain
    rock = mix(rock, pigment * (0.75 + 0.5 * noise(w * 31.0)), a * 0.86);
}
// A hand held to the wall, and paint blown round it.
void blown(inout vec3 rock, vec2 w, vec2 at, float size, int glyph, vec3 pigment, float turn) {
    vec2 q = (w - at) / size;
    float r = length(q * vec2(1.1, 0.95) - vec2(0.0, 0.02));
    if (r > 1.0) return;
    vec2 k = mat2(cos(turn), -sin(turn), sin(turn), cos(turn)) * q;
    float a = 0.0;
    if (max(abs(k.x), abs(k.y)) < 0.49) a = textureLod(AT(glyphMap), (vec2(glyph % 8, glyph / 8) + vec2(0.5 + k.x, 0.5 - k.y)) / 8.0, 0.0).r;
    float spray = smoothstep(0.98, 0.30, r + (noise(w * 9.0) - 0.5) * 0.30) * (0.45 + 0.55 * noise(w * 46.0));
    rock = mix(rock, pigment, spray * (1.0 - a) * 0.80);
}

// The inside of a cave: limestone in beds, iron and soot, and what its people left on it.
vec3 caveIn() {
    vec3 n = normalize(vNormal);
    vec2 w = vec2(dot(vWorld.xz - vec2(100.0), vec2(0.70710678, -0.70710678)), vWorld.y - 3.6);
    float ahead = -dot(vWorld.xz - vec2(100.0), vec2(0.70710678));
    vec3 big = noised(w * vec2(0.55, 1.1) + 3.0), mid = noised(w * vec2(1.9, 3.4) + 31.0), fine = noised(w * 8.5 + 7.0), grit = noised(w * 31.0);
    vec3 c = mix(vec3(0.150, 0.118, 0.090), vec3(0.330, 0.268, 0.200), smoothstep(0.25, 0.8, big.x * 0.6 + mid.x * 0.4));
    c = mix(c, vec3(0.265, 0.125, 0.060), smoothstep(0.50, 0.80, noise(w * 0.62 + 13.0 + big.yz * 0.1)) * 0.55);                 // iron
    c = mix(c, vec3(0.42, 0.37, 0.30), smoothstep(0.62, 0.86, noise(vec2(w.x * 2.6 + mid.x, w.y * 0.35))) * 0.35);               // lime that ran down
    c = mix(c, vec3(0.040, 0.034, 0.032), smoothstep(0.30, 1.0, noise(w * 0.8 + 41.0) * 0.6 + smoothstep(2.2, 4.4, w.y) * 0.7) * 0.80);     // soot of a thousand fires
    c *= 0.82 + 0.30 * fine.x + 0.14 * grit.x;
    float crack = 1.0 - smoothstep(0.0, 0.016, abs(noise(w * vec2(0.9, 1.7) + mid.yz * 0.10 + fine.yz * 0.012 + 57.0) - 0.5));
    c *= 1.0 - 0.45 * crack * smoothstep(0.45, 0.65, noise(w * 0.9 + 77.0));

    // Before anybody drew here the wall was scraped with a flint until it was pale: under the name, and under what can be chosen, see Hud::drawOverlay.
    float scraped = 0.0;
    if (S.land.w <= 0.5) {
        float out_ = min(length(max(abs(w - vec2(-2.98, 2.60)) - vec2(1.04, 0.24), 0.0)), length(max(abs(w - vec2(-3.34, 1.34)) - vec2(0.62, 0.56), 0.0)));
        float strokes = noise(vec2(dot(w, vec2(0.90, 0.44)) * 1.7, dot(w, vec2(-0.44, 0.90)) * 34.0)) * 0.6 + noise(vec2(dot(w, vec2(0.97, -0.24)) * 2.3, dot(w, vec2(0.24, 0.97)) * 52.0)) * 0.4;
        scraped = smoothstep(0.42, 0.04, out_ + (strokes - 0.5) * 0.36 + (mid.x - 0.5) * 0.22);
        c = mix(c, vec3(0.375, 0.318, 0.240) * (0.72 + 0.50 * strokes) * (0.90 + 0.20 * fine.x), scraped * 0.86);
    }

    const vec3 RED = vec3(0.150, 0.026, 0.012), BLACK = vec3(0.022, 0.018, 0.018), GOLD = vec3(0.34, 0.170, 0.045);
    float wake = 0.035;
    painted(c, w, vec2(-4.05, 3.38), 1.10, 49, BLACK, 0.06, wake);
    painted(c, w, vec2(-2.90, 3.62), 0.74, 49, RED, -0.05, wake);
    painted(c, w, vec2(-2.05, 3.72), 0.80, 50, BLACK, 0.10, wake);
    painted(c, w, vec2(-4.20, 0.36), 0.62, 48, BLACK, 0.05, wake);
    painted(c, w, vec2(-3.58, 0.40), 0.52, 48, RED, -0.04, wake);
    painted(c, w, vec2(-3.02, 0.38), 0.48, 55, BLACK, 0.0, wake);
    if (S.land.w > 0.5)     // a whole tribe has been here: where the title has its letters, hands upon hands
        for (int i = 0; i < 26; ++i) {
            float k = float(i), at = 1.0 + floor(k / 7.0);
            vec2 p = vec2(-4.35 + 0.34 * mod(k, 7.0) + 0.16 * mod(at, 2.0) + 0.16 * hash(vec2(k, 3.0)), 0.62 + at * 0.44 + 0.22 * hash(vec2(k, 5.0)));
            blown(c, w, p, 0.30 + 0.10 * hash(vec2(k, 7.0)), hash(vec2(k, 9.0)) < 0.5 ? 47 : 57, hash(vec2(k, 11.0)) < 0.45 ? RED : hash(vec2(k, 13.0)) < 0.5 ? BLACK : GOLD, (hash(vec2(k, 17.0)) - 0.5) * 1.1);
        }
    blown(c, w, vec2(-2.38, 1.22), 0.40, 47, RED, 0.12);
    blown(c, w, vec2(-2.05, 0.92), 0.37, 57, RED, -0.20);
    blown(c, w, vec2(-1.98, 1.42), 0.37, 57, BLACK, 0.30);
    blown(c, w, vec2(-2.42, 1.72), 0.36, 47, GOLD, -0.10);
    blown(c, w, vec2(4.85, 1.30), 0.40, 47, RED, -0.15);
    blown(c, w, vec2(4.62, 0.85), 0.37, 57, GOLD, 0.2);
    painted(c, w, vec2(5.0, 2.3), 0.9, 51, BLACK, 0.0, wake);

    // relief at every scale, and firelight that rakes across it
    vec3 chip = noised(w * vec2(3.8, 6.5) + big.yz * 0.4 + 90.0), tiny = noised(w * 74.0);
    vec2 g = big.yz * 0.20 + mid.yz * 0.34 + chip.yz * 0.34 + fine.yz * 0.30 + grit.yz * 0.20 + tiny.yz * 0.10;
    g += vec2(0.0, 1.0) * (smoothstep(0.06, 0.0, abs(fract(w.y * 2.1 + noise(w * 0.8) * 2.0 + mid.x * 0.4) - 0.85)) * 0.9);        // the undersides of the beds
    g *= 1.0 - 0.62 * scraped;
    n = normalize(n - (vec3(0.70710678, 0.0, -0.70710678) * g.x + vec3(0.0, 1.0, 0.0) * g.y) * 0.62);
    c *= 0.80 + 0.40 * tiny.x * grit.x + 0.22 * smoothstep(0.3, 0.7, chip.x);
    vec3 lamps = vec3(0.0);
    for (int i = 0; i < int(F.screen.w); ++i) {
        vec3 to = F.lightPos[i].xyz - vWorld;
        float k = clamp(1.0 - length(to) / F.lightPos[i].w, 0.0, 1.0);
        lamps += F.lightCol[i].rgb * k * k * (0.06 + 1.25 * smoothstep(-0.10, 1.0, dot(n, normalize(to))));
    }
    float outward = dot(n, vec3(-0.70710678, 0.0, -0.70710678));
    float lip = smoothstep(-0.30, 0.75, outward) * smoothstep(8.2, 9.8, ahead);
    vec3 col = c * (lamps * 3.4 + F.ambient.rgb * (0.05 + 0.85 * lip));
    return col;
}

// The land of a tableau, from the feet of the eye to the last peak.
void main() {
    if (vLit > 1.5) { oColor = vec4(caveIn(), nearness(vWorld)); return; }
    vec3 ray = vWorld - eyeAt();
    float far = length(ray);
    ray /= far;
    float dot_ = far * F.lens.x * 2.0 / F.screen.y;     // how much land one pixel covers
    vec2 xz = vWorld.xz;
    vec3 flatN = normalize(vNormal);
    float t = F.sunDir.w, night = F.sunColor.w;

    // roughness at every scale that can still be seen
    vec2 g = vec2(0.0);
    float tone = 0.0, sum = 0.0;
    for (float L = 84.0; L > 0.16; L *= 0.44) {
        float w = smoothstep(dot_ * 2.0, dot_ * 7.0, L) * smoothstep(1.6, 0.4, L / (far * 0.5 + 0.7));
        if (w <= 0.0) continue;
        vec3 n = noised(xz / L + L * 3.1);
        g += n.yz * w;
        tone += (n.x - 0.5) * w;
        sum += w;
    }
    tone = tone / max(sqrt(sum), 1.0);

    float steep = 1.0 - flatN.y, high = vWorld.y;
    float mount = smoothstep(6.0, 26.0, high + tone * 10.0);
    vec4 paint = texture(AT(paintMap), xz / F.screen.z);
    float near = step(max(abs(xz.x - 64.0), abs(xz.y - 64.0)), 63.0), roofed = paint.g * near;

    // --- what grows there
    float patch_ = fbm(xz * 0.11 + 3.0) + tone * 0.35;
    vec3 grass = S.grass.rgb * mix(0.62, 1.22, smoothstep(0.30, 0.72, patch_));
    grass = mix(grass, S.grass.rgb * vec3(0.72, 0.80, 0.66), smoothstep(0.55, 0.75, fbm(xz * 0.05 + 31.0)) * 0.7);      // moss and sedge where it is damp
    vec3 heath = mix(vec3(0.13, 0.085, 0.055), vec3(0.30, 0.070, 0.040), S.land.w);        // dwarf birch and bilberry: brown, and crimson in autumn
    grass = mix(grass, heath * (0.8 + tone), smoothstep(0.54, 0.66, fbm(xz * 0.075 + 57.0) + tone * 0.2) * (0.35 + 0.55 * S.land.w));
    float blades = noise(vec2(dot(xz, F.right.xz) * 21.0, far * 6.0)) * 0.6 + noise(vec2(dot(xz, F.right.xz) * 47.0, far * 14.0)) * 0.4;
    grass *= mix(1.0, 0.55 + 0.9 * blades, smoothstep(26.0, 5.0, far));
    vec3 c = grass;
    vec3 earth = mix(vec3(0.115, 0.085, 0.060), vec3(0.200, 0.155, 0.110), smoothstep(-0.3, 0.4, tone)) * mix(1.0, 0.6, S.grass.w);
    float worn = near * smoothstep(0.25, 0.60, paint.r + tone * 0.35);
    c = mix(c, earth, worn);

    // --- the mountains
    float belt = S.land.y * smoothstep(9.0, 20.0, high) * smoothstep(S.land.x * 0.62, S.land.x * 0.36, high + tone * 26.0) * smoothstep(0.62, 0.40, steep);
    vec3 rock = mix(vec3(0.115, 0.108, 0.110), vec3(0.235, 0.215, 0.200), smoothstep(-0.45, 0.45, tone));
    float beds = high * 0.13 + noise(xz * 0.012) * 6.0 + tone * 0.8;
    rock *= 0.80 + 0.36 * hash(vec2(floor(beds), 3.0));
    c = mix(c, mix(grass * 0.75, rock, smoothstep(0.10, 0.30, steep + tone * 0.12)), mount);
    float spires = noise(vec2(dot(xz, F.right.xz) * 0.55, high * 0.16 + far * 0.02)) * 0.6 + noise(vec2(dot(xz, F.right.xz) * 1.6, high * 0.35)) * 0.4;
    c = mix(c, vec3(0.030, 0.040, 0.034) * (0.6 + 0.9 * spires), belt * smoothstep(0.20, 0.50, spires + belt * 0.5));
    float fallen = smoothstep(S.land.x - 26.0, S.land.x + 34.0, high + tone * 60.0 + (fbm(xz * 0.02) - 0.5) * 60.0);
    float holds = smoothstep(0.62, 0.38, steep + (0.5 - fallen) * 0.18 - tone * 0.10);      // too steep and it slides off
    float snow = mount * fallen * holds;
    snow = max(snow, (1.0 - mount) * S.land.z * smoothstep(-0.32, 0.10, tone + (S.land.z - 0.55) * 1.6 + (0.10 - steep) * 1.5) * (1.0 - worn * 0.75) * (1.0 - roofed));
    snow = max(snow, mount * S.land.z * holds * 0.9 * (1.0 - belt * 0.75));
    c = mix(c, vec3(0.56, 0.60, 0.66) * (0.93 + 0.14 * tone), snow);

    // --- light
    vec3 n = normalize(flatN + vec3(g.x, 0.0, g.y) * mix(0.16, 0.34, mount) * (1.0 - 0.45 * snow));
    float ndl = dot(n, F.sunDir.xyz);
    float shine = far < 60.0 ? shadow(vWorld + flatN * 0.05) : 1.0;
    float lit = smoothstep(-0.06, 0.80, ndl) * clamp(vLit, 0.0, 1.0) * shine;
    vec3 skyLight = F.ambient.rgb * (0.70 + 0.45 * n.y) * (1.0 - 0.90 * roofed);
    lit *= 1.0 - roofed;
    vec3 col = c * (skyLight + F.sunColor.rgb * lit * 1.15 + pointLights(vWorld, n) * (1.0 + 2.2 * roofed));
    // blades and crystals catch a light that stands low and ahead
    float against = pow(max(dot(ray, F.sunDir.xyz), 0.0), 5.0);
    col += c * F.sunColor.rgb * against * (0.55 * (1.0 - mount) + 0.3 * snow) * shine * clamp(vLit, 0.0, 1.0);
    col += F.sunColor.rgb * snow * 0.05 * pow(max(dot(reflect(ray, n), F.sunDir.xyz), 0.0), 9.0) * shine;

    // --- water
    float water = smoothstep(0.0, -0.05, vLit);
    if (water > 0.0) {
        vec2 r1 = noised(xz * vec2(1.3, 1.3) + t * vec2(0.22, 0.13)).yz, r2 = noised(xz * 3.7 - t * vec2(0.31, 0.2)).yz, r3 = noised(xz * 0.35 + t * 0.05).yz;
        float calm = 0.035 * smoothstep(140.0, 14.0, far);
        vec3 wn = normalize(vec3((r1.x + r2.x * 0.5) * calm + r3.x * 0.012, 1.0, (r1.y + r2.y * 0.5) * calm + r3.y * 0.012));
        vec3 back = reflect(ray, wn);
        back.y = abs(back.y);
        vec3 seen = sky(normalize(back), false);
        seen = mix(seen, F.air.rgb * 0.55, smoothstep(0.24, 0.10, back.y) * 0.75);      // the mountains stand on their heads in it
        float fresnel = 0.08 + 0.92 * pow(1.0 - max(dot(-ray, wn), 0.0), 4.0);
        vec3 wet = mix(vec3(0.020, 0.030, 0.034), seen, fresnel) + pointLights(vWorld, wn) * 0.05;
        float shelf = smoothstep(0.0, -0.30, vLit);
        wet = mix(wet, vec3(0.50, 0.55, 0.60) * (F.ambient.rgb + F.sunColor.rgb * 0.4 * lit), S.land.z * (1.0 - shelf) * 0.9);        // ice along the banks
        col = mix(col * 0.5, wet, water);
    }

    // what the wind carries low over the ground: snow in winter, else dust and seed
    if (S.night.w > 0.0) {
        vec2 q = vec2(dot(xz, F.right.xz) * 0.22 - t * 0.75, far * 0.7);
        float veil = fbm(q + noise(xz * 0.2) * 1.3) * smoothstep(3.0, 12.0, far) * smoothstep(220.0, 60.0, far);
        col = mix(col, (F.ambient.rgb + F.sunColor.rgb * (0.35 + against) * 0.6) * mix(vec3(0.42, 0.34, 0.24), vec3(0.62), S.land.z), smoothstep(0.42, 0.80, veil) * S.night.w * (1.0 - mount));
    }
    oColor = vec4(throughAir(col, vWorld), nearness(vWorld));
}
