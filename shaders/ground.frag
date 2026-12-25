#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "meadow.glsl"
PICTURE(3, paintMap);   // r trails, g forest floor, b contact shade, a depth of snow; one texel per tile
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in float vFoot;     // how much rock there is round about
layout(location = 3) in float vDug;      // earth that people have heaped up here, or taken away: below 0
layout(location = 0) out vec4 oColor;

// A small drawing scattered over the picture plane: returns ink coverage.
float tufts(vec2 pl, float px) {
    vec2 cell = vec2(0.85, 0.55), id = floor(pl / cell);
    if (hash(id + 3.7) > 0.34) return 0.0;
    vec2 q = pl - (id + 0.3 + hash2(id) * 0.4) * cell;
    float h = 0.11 + 0.08 * hash(id + 1.3);
    float d = min(segment(q, vec2(-0.02, 0.0), vec2(-0.10, h * 0.75)), segment(q, vec2(0.0), vec2(0.015, h)));
    d = min(d, segment(q, vec2(0.03, 0.0), vec2(0.12, h * 0.6)));
    return 1.0 - smoothstep(px * 0.35, px * 1.2, d);
}
float pebbles(vec2 pl, float px) {
    vec2 cell = vec2(0.7, 0.45), id = floor(pl / cell);
    if (hash(id + 9.1) > 0.28) return 0.0;
    vec2 q = (pl - (id + 0.25 + hash2(id + 4.0) * 0.5) * cell) * vec2(1.0, 1.7);
    float ring = abs(length(q) - 0.045 - 0.04 * hash(id));
    return (1.0 - smoothstep(px * 0.4, px * 1.3, ring)) * step(q.y, 0.03);
}
// Prints pressed into bare earth, one every so often along the way.
float footprints(vec2 xz) {
    vec2 id = floor(xz / 0.34);
    if (hash(id + 17.0) > 0.45) return 0.0;
    vec2 q = xz - (id + 0.3 + hash2(id + 23.0) * 0.4) * 0.34;
    float turn = hash(id + 2.0) * 6.28;
    q = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * q;
    float d = min(length(q * vec2(1.6, 1.0)) - 0.07, length(q - vec2(0.0, 0.105)) - 0.028);
    return 1.0 - smoothstep(-0.01, 0.015, d);
}

void main() {
    vec2 xz = vWorld.xz, pl = plane(vWorld);
    float px = 1.0 / F.right.w;
    vec2 warp = vec2(noise(xz * 1.3), noise(xz * 1.3 + 5.2)) - 0.5;
    vec4 paint = texture(AT(paintMap), (xz + warp * 0.9) / F.screen.z);
    float h = vWorld.y + (noise(xz * 1.7) - 0.5) * 0.22;
    float tuft = noise(pl * vec2(11.0, 4.5)) * 0.65 + noise(pl * vec2(23.0, 10.0)) * 0.35 - 0.5;
    vec3 flatN = normalize(vNormal);
    // At the foot of a cliff the tiles would show as teeth. There rock and meadow, or rock and drifted snow, meet along a ragged line of their own.
    float foot = vFoot + (noise(xz * 0.9 + 2.0) - 0.5) * 0.22 + (noise(xz * 2.9) - 0.5) * 0.14 + (noise(xz * 8.0) - 0.5) * 0.06;
    float level = mix(flatN.y, mix(0.96, 0.52, smoothstep(0.46, 0.54, foot)), smoothstep(0.05, 0.22, vFoot) * smoothstep(0.86, 0.66, vFoot));

    // the meadow, brushed on in the direction it stands, down to single blades when the eye is close
    float brush = noise(vec2(dot(pl, vec2(0.9, 0.44)) * 0.9, dot(pl, vec2(-0.44, 0.9)) * 3.6)) - 0.5;
    Meadow m = meadowAt(xz);
    float finer = smoothstep(0.012, 0.004, px);
    float blade = noise(vec2(pl.x * 26.0, pl.y * 9.0)) * 0.42 + noise(vec2(pl.x * 47.0 + 3.0, pl.y * 15.0)) * 0.34 + noise(vec2(pl.x * 104.0 + pl.y * 9.0, pl.y * 27.0)) * 0.24 * (1.0 + finer) + 0.12 * (0.5 - finer);
    vec3 hummock = noised(xz * 5.2 + warp), tuftlet = noised(xz * 11.0 + 7.0);
    float shaggy = 1.0 - 0.65 * m.lichen;
    vec3 grass = m.color * mix(1.0, 0.55 + 0.90 * blade, shaggy) * (0.74 + 0.36 * hummock.x + 0.16 * tuftlet.x);
    float speck = noise(xz * 34.0) * noise(xz * 13.0 + 3.0);
    grass = mix(grass, mix(vec3(0.115, 0.088, 0.060), vec3(0.200, 0.160, 0.115), tuftlet.x), smoothstep(0.36, 0.20, hummock.x + (blade - 0.5) * 0.35) * (0.55 + 0.35 * m.shrub));     // bare soil between the tussocks
    grass *= 1.0 + 0.55 * smoothstep(0.44, 0.62, speck) * (1.0 - m.shrub);                                                                                                          // chaff and dead stalks
    float t = F.sunDir.w;       // the wind runs over the meadow in long bands of light
    float gust = noise(vec2(dot(xz, vec2(0.8, 0.6)) * 0.55 - t * 1.1, dot(xz, vec2(-0.6, 0.8)) * 0.16 + noise(xz * 0.3) * 0.8));
    grass *= 0.90 + 0.40 * smoothstep(0.52, 0.86, gust) * (0.6 + 0.8 * blade) * shaggy;

    float wood = smoothstep(0.40, 0.52, paint.g + tuft * 0.5 + warp.x * 0.25);
    vec3 litter = mix(vec3(0.090, 0.090, 0.058), vec3(0.165, 0.120, 0.070), smoothstep(0.40, 0.62, noise(xz * 2.4) + brush * 0.4));
    litter = mix(litter, vec3(0.26, 0.13, 0.055), smoothstep(0.70, 0.82, noise(pl * vec2(9.0, 14.0))) * 0.55);
    grass = mix(grass, litter, wood);

    vec3 sand = mix(vec3(0.300, 0.255, 0.195), vec3(0.420, 0.360, 0.275), smoothstep(0.32, 0.65, noise(xz * 0.9) + brush * 0.5));
    float turf = h - 0.23 + tuft * 0.16;
    vec3 c = mix(sand, grass, smoothstep(-0.03, 0.03, turf));
    c *= 1.0 - 0.3 * smoothstep(0.035, 0.0, abs(turf - 0.012));                    // the sod's dark lip
    float grassy = step(0.0, turf) * (1.0 - wood);

    float steep = 1.0 - level + (noise(xz * 2.6) - 0.5) * 0.09 + tuft * 0.06;
    float moved = vDug * (0.70 + 0.90 * noise(xz * 3.1 + 4.0)), dug = smoothstep(0.02, 0.09, abs(moved));
    float rock = smoothstep(0.155, 0.175, steep) * (1.0 - dug);
    vec3 stone = mix(vec3(0.190, 0.175, 0.165), vec3(0.330, 0.300, 0.265), smoothstep(0.35, 0.62, noise(xz * 1.4 + 8.0) + brush * 0.4));
    // beds of the rock, dark seams under the ledges, water stains and lichen
    float standing = smoothstep(0.30, 0.60, 1.0 - flatN.y);
    vec2 face = vec2((xz.x - xz.y) * 0.7071, vWorld.y);
    float layer = vWorld.y * 1.05 + noise(xz * 0.35) * 1.4 + (noise(face * vec2(0.7, 1.6)) - 0.5) * 0.5;
    stone *= 0.78 + 0.34 * hash(vec2(floor(layer), 3.0)) + 0.22 * (noise(vec2(face.x * 0.5, layer * 5.0)) - 0.5);
    float seam = 1.0 - smoothstep(0.0, 0.16, fract(layer));
    stone *= 1.0 - 0.38 * seam * standing * smoothstep(0.30, 0.6, noise(face * vec2(0.8, 0.5) + floor(layer) * 5.0));
    float joints = 1.0 - smoothstep(0.0, 0.055, abs(noise(vec2(face.x * 1.7 + floor(layer) * 9.0, vWorld.y * 0.35)) - 0.5));
    stone *= 1.0 - 0.32 * joints * standing;
    stone = mix(stone, stone * vec3(0.50, 0.44, 0.42), smoothstep(0.50, 0.78, noise(vec2(face.x * 1.1, vWorld.y * 0.12 + 3.0)) * 0.7 + noise(vec2(face.x * 4.0, vWorld.y * 0.3)) * 0.3) * standing * 0.75);
    stone = mix(stone, vec3(0.33, 0.22, 0.12), smoothstep(0.62, 0.82, noise(face * vec2(0.45, 0.9) + 21.0)) * 0.30);                     // iron in it
    stone = mix(stone, vec3(0.15, 0.155, 0.085), (1.0 - standing) * smoothstep(0.42, 0.62, noise(xz * 0.9 + 5.0) + tuft * 0.3) * smoothstep(7.5, 4.0, vWorld.y) * 0.85);  // moss on the ledges
    stone *= 1.12;
    c = mix(c, stone, rock);
    grassy *= 1.0 - rock;

    // trodden ways
    float worn = paint.r + (noise(xz * 4.7) - 0.5) * 0.14 + tuft * 0.08;
    float bare = smoothstep(0.07, 0.22, worn) * step(0.0, h);
    c = mix(c, mix(vec3(0.205, 0.160, 0.118), vec3(0.310, 0.250, 0.185), smoothstep(0.2, 0.55, paint.r) + brush * 0.3), bare * 0.92);
    c *= 1.0 - 0.26 * footprints(xz) * smoothstep(0.05, 0.2, worn) * step(0.05, h);
    grassy *= 1.0 - bare;

    // earth that was moved: under the dark sod the pale loess, on a bank both of them, thrown together. Grass comes back over it with the years, but not where it is steep
    if (dug > 0.0) {
        float lump = noise(xz * 6.5 + 1.0), crumb = noise(xz * 17.0 + 3.0), deep = -vDug + (noise(xz * 2.7 + 9.0) - 0.5) * 0.12;
        vec3 sod = vec3(0.088, 0.066, 0.046), loess = mix(vec3(0.300, 0.228, 0.140), vec3(0.370, 0.292, 0.188), noise(vec2((xz.x - xz.y) * 0.8, vWorld.y * 9.0)));
        vec3 wall = mix(sod, loess, smoothstep(0.13, 0.22, deep));
        wall = mix(wall, vec3(0.170, 0.118, 0.074), smoothstep(0.045, 0.02, abs(deep - 0.55)) * 0.55);      // the grass of some warmer age
        wall = mix(wall, wall * vec3(0.50, 0.47, 0.46), smoothstep(0.62, 1.0, deep));                      // damp down there
        float clods = lump * 0.34 + crumb * 0.30 + noise(xz * 33.0 + 5.0) * 0.22 + noise(xz * 1.3 + 7.0) * 0.24;
        vec3 heap = mix(vec3(0.262, 0.200, 0.128), vec3(0.128, 0.096, 0.064), smoothstep(0.30, 0.82, clods));
        vec3 earth = (vDug > 0.0 ? heap : wall) * (0.72 + 0.34 * lump + 0.26 * crumb);
        float raw = dug * max(smoothstep(0.10, 0.36, paint.r + (lump - 0.5) * 0.24), smoothstep(0.13, 0.26, 1.0 - flatN.y));
        c = mix(c, earth, raw);
        grassy *= 1.0 - raw;
        flatN = normalize(flatN + vec3(noised(xz * 6.5 + 1.0).y, 0.0, noised(xz * 6.5 + 1.0).z) * -0.16 * raw + vec3(noised(xz * 17.0 + 3.0).y, 0.0, noised(xz * 17.0 + 3.0).z) * -0.10 * raw * finer);
    }

    c = mix(c, c * 0.45, tufts(pl, px) * grassy * 0.5);

    // where the fire has been: black, flecked with pale ash, ragged at the edge; green comes back in patches
    float burn = smoothstep(0.30, 0.62, texture(AT(sightMap), (xz + warp * 1.1) / F.screen.z).b + (noise(xz * 1.9) - 0.5) * 0.5 + tuft * 0.2) * step(0.0, h) * (1.0 - rock * 0.6);
    c = mix(c, mix(vec3(0.035, 0.031, 0.029), vec3(0.17, 0.16, 0.15), smoothstep(0.62, 0.86, noise(xz * 6.0) * 0.6 + noise(xz * 14.0) * 0.4)), burn * 0.93);
    grassy *= 1.0 - burn;
    c = mix(c, c * 0.45, pebbles(pl, px) * (1.0 - grassy) * step(0.02, h) * 0.5);

    // wet rim and the dim lake bed; the shallows lap raggedly up the sand, hiding the straight edges of the tiles
    float shore = vWorld.y - (noise(xz * 2.3) * 0.7 + noise(xz * 7.0) * 0.3) * 0.085;
    c *= 1.0 - 0.45 * smoothstep(0.16, 0.02, shore);
    c = mix(c, vec3(0.055, 0.075, 0.070), smoothstep(0.05, 0.9, -vWorld.y));
    float shallow = step(-0.03, vWorld.y), wet = smoothstep(0.004, -0.004, shore) * shallow;
    float waterline = (1.0 - smoothstep(0.5, 1.6, abs(shore) / max(fwidth(shore), 1e-5))) * shallow;
    c = mix(c, vec3(0.13, 0.155, 0.145), wet * 0.75);
    c = mix(c, vec3(0.13, 0.15, 0.12), waterline * 0.3);
    c = mix(c, vec3(0.42, 0.44, 0.42), wet * smoothstep(-0.022, -0.006, shore) * 0.45);

    // shade pooled under trees and around whatever stands: smeared out of its tile grid, then dappled
    vec2 at = (xz + warp * 0.6) / F.screen.z;
    float step_ = 0.75 / F.screen.z;
    float under = paint.b * 0.36 + 0.16 * (texture(AT(paintMap), at + vec2(step_, step_ * 0.3)).b + texture(AT(paintMap), at - vec2(step_, step_ * 0.3)).b
                                           + texture(AT(paintMap), at + vec2(-step_ * 0.3, step_)).b + texture(AT(paintMap), at - vec2(-step_ * 0.3, step_)).b);
    float leaves = noise(xz * 2.6) * 0.6 + noise(xz * 6.5) * 0.4;
    float occlusion = smoothstep(0.27, 0.40, under + (leaves - 0.5) * 0.55) * (0.55 + 0.35 * under);

    occlusion = max(occlusion, 0.55 * smoothstep(0.35, 1.05, -vDug));

    float cover = 1.0 - 0.6 * max(wood, under) - 0.45 * bare;
    // trodden snow is packed, grey and full of footprints; deep snow swallows the tufts
    float lying = smoothstep(0.0, 1.0, paint.a * 6.0 - noise(xz * 2.7) * 0.6 - noise(xz * 9.0) * 0.3), deep = smoothstep(0.10, 0.45, paint.a + (noise(xz * 3.3) - 0.5) * 0.16);
    float slope = smoothstep(0.075, 0.17, 1.0 - level);
    c = snowOn(c, level - rock * 0.1 + slope * 0.05 + deep * 0.08, xz, cover, lying);
    c = mix(c, c * vec3(0.80, 0.79, 0.80), lying * (1.0 - deep));
    c *= 1.0 - 0.22 * footprints(xz) * lying * (1.0 - deep) * step(0.05, h);
    c = mix(c, vec3(0.12, 0.10, 0.07), tufts(pl + vec2(0.13, 0.31), px) * grassy * lying * (1.0 - 0.7 * deep) * 0.75);  // dry stalks stand proud of it

    // the high places keep their snow all year
    c = mix(c, vec3(0.50, 0.545, 0.61), smoothstep(5.6, 7.4, vWorld.y + (noise(xz * 1.4) - 0.5) * 1.6) * smoothstep(0.55, 0.80, level + 0.1) * 0.9);

    vec2 bumpA = noised(xz * 1.1).yz, bumpB = noised(xz * 3.3 + 3.0).yz;
    vec3 n = normalize(flatN - vec3(hummock.y, 0.0, hummock.z) * grassy * 0.17 * (1.0 - 0.8 * deep) - vec3(tuftlet.y, 0.0, tuftlet.z) * grassy * 0.10 * (1.0 - deep)
                       + vec3(bumpA.x + bumpB.x * 0.35, 0.0, bumpA.y + bumpB.y * 0.35) * (0.17 + rock * 0.40));
    c = shade(c, n, vWorld, pl, occlusion, 0.45);
    float known = knowledge(vWorld);
    oColor = vec4(fogOfWar(c, vWorld, known), known > 0.5 ? nearness(vWorld) : NO_AIR);
}
