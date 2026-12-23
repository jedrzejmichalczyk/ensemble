#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(set = 2, binding = 3) uniform sampler2D paintMap;   // r trails, g forest floor, b contact shade; one texel per tile
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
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
    vec3 paint = texture(paintMap, (xz + warp * 0.9) / F.screen.z).rgb;
    float h = vWorld.y + (noise(xz * 1.7) - 0.5) * 0.22;
    float tuft = noise(pl * vec2(11.0, 4.5)) * 0.65 + noise(pl * vec2(23.0, 10.0)) * 0.35 - 0.5;
    vec3 flatN = normalize(vNormal);

    // brush work: broad patches, dragged diagonally
    float brush = noise(vec2(dot(pl, vec2(0.9, 0.44)) * 0.9, dot(pl, vec2(-0.44, 0.9)) * 3.6)) - 0.5;
    float patch_ = fbm(xz * 0.23 + warp * 0.35) + brush * 0.2;
    vec3 grass = mix(vec3(0.335, 0.345, 0.185), vec3(0.43, 0.40, 0.205), smoothstep(0.39, 0.47, patch_));
    grass = mix(grass, vec3(0.55, 0.45, 0.24), smoothstep(0.55, 0.64, patch_));
    grass *= 1.0 + brush * 0.13;

    float wood = smoothstep(0.40, 0.52, paint.g + tuft * 0.5 + warp.x * 0.25);
    vec3 litter = mix(vec3(0.21, 0.205, 0.12), vec3(0.34, 0.25, 0.13), smoothstep(0.48, 0.56, noise(xz * 2.4) + brush * 0.4));
    litter = mix(litter, vec3(0.50, 0.24, 0.09), smoothstep(0.72, 0.78, noise(pl * vec2(6.0, 9.0))) * 0.7);
    grass = mix(grass, litter, wood);

    vec3 sand = mix(vec3(0.63, 0.51, 0.35), vec3(0.73, 0.62, 0.44), smoothstep(0.42, 0.55, noise(xz * 0.9) + brush * 0.5));
    float turf = h - 0.23 + tuft * 0.16;
    vec3 c = mix(sand, grass, smoothstep(-0.008, 0.008, turf));
    c *= 1.0 - 0.3 * smoothstep(0.035, 0.0, abs(turf - 0.012));                    // the sod's dark lip
    float grassy = step(0.0, turf) * (1.0 - wood);

    float steep = 1.0 - flatN.y + (noise(xz * 2.6) - 0.5) * 0.09 + tuft * 0.06;
    float rock = smoothstep(0.155, 0.175, steep);
    vec3 stone = mix(vec3(0.43, 0.34, 0.26), vec3(0.58, 0.48, 0.34), smoothstep(0.45, 0.52, noise(xz * 1.4 + 8.0) + brush * 0.4));
    c = mix(c, stone, rock);
    grassy *= 1.0 - rock;

    // trodden ways
    float worn = paint.r + (noise(xz * 4.7) - 0.5) * 0.14 + tuft * 0.08;
    float bare = smoothstep(0.09, 0.125, worn) * step(0.0, h);
    c = mix(c, mix(vec3(0.50, 0.39, 0.26), vec3(0.61, 0.49, 0.33), smoothstep(0.2, 0.55, paint.r) + brush * 0.3), bare * 0.92);
    c *= 1.0 - 0.26 * footprints(xz) * smoothstep(0.05, 0.2, worn) * step(0.05, h);
    grassy *= 1.0 - bare;

    c = mix(c, c * vec3(0.36, 0.38, 0.30), tufts(pl, px) * grassy * 0.85);
    c = mix(c, c * 1.4, tufts(pl + vec2(0.4, 0.27), px) * grassy * 0.45);
    c = mix(c, c * 0.45, pebbles(pl, px) * (1.0 - grassy) * step(0.02, h) * 0.8);

    // contour strokes wrap the slopes
    float slope = smoothstep(0.075, 0.17, 1.0 - flatN.y);
    float u = vWorld.y * 3.4 + noise(xz * 2.0) * 0.5;
    float contour = 1.0 - smoothstep(0.4, 1.3, abs(fract(u) - 0.5) / max(fwidth(u), 1e-4));
    float drawn = smoothstep(0.55, 0.65, noise(xz * 3.0 + floor(u) * 3.1));  // short strokes, never whole rings
    c = mix(c, INK, contour * drawn * slope * 0.6);

    // wet rim and the dim lake bed; the shallows lap raggedly up the sand, hiding the straight edges of the tiles
    float shore = vWorld.y - (noise(xz * 2.3) * 0.7 + noise(xz * 7.0) * 0.3) * 0.085;
    c *= 1.0 - 0.2 * smoothstep(0.08, 0.02, shore);
    c = mix(c, vec3(0.19, 0.25, 0.20), smoothstep(0.05, 0.9, -vWorld.y));
    float shallow = step(-0.03, vWorld.y), wet = smoothstep(0.004, -0.004, shore) * shallow;
    float waterline = (1.0 - smoothstep(0.5, 1.6, abs(shore) / max(fwidth(shore), 1e-5))) * shallow;
    c = mix(c, vec3(0.45, 0.52, 0.43), wet * 0.75);
    c = mix(c, vec3(0.13, 0.15, 0.12), waterline * 0.55);
    c = mix(c, vec3(0.80, 0.79, 0.70), wet * smoothstep(-0.022, -0.006, shore) * 0.6);

    // shade pooled under trees and around whatever stands: smeared out of its tile grid, then dappled
    vec2 at = (xz + warp * 0.6) / F.screen.z;
    float step_ = 0.75 / F.screen.z;
    float under = paint.b * 0.36 + 0.16 * (texture(paintMap, at + vec2(step_, step_ * 0.3)).b + texture(paintMap, at - vec2(step_, step_ * 0.3)).b
                                           + texture(paintMap, at + vec2(-step_ * 0.3, step_)).b + texture(paintMap, at - vec2(-step_ * 0.3, step_)).b);
    float leaves = noise(xz * 2.6) * 0.6 + noise(xz * 6.5) * 0.4;
    float occlusion = smoothstep(0.27, 0.40, under + (leaves - 0.5) * 0.55) * (0.55 + 0.35 * under);

    float cover = 1.0 - 0.6 * max(wood, under) - 0.45 * bare;
    c = settleSnow(c, flatN.y - rock * 0.1 + slope * 0.05, xz, cover);
    c = mix(c, vec3(0.25, 0.19, 0.11), tufts(pl + vec2(0.13, 0.31), px) * grassy * F.ambient.w * 0.75);  // dry stalks stand proud of it

    vec2 bumpA = noised(xz * 1.1).yz, bumpB = noised(xz * 3.3 + 3.0).yz;
    vec3 n = normalize(flatN + vec3(bumpA.x + bumpB.x * 0.35, 0.0, bumpA.y + bumpB.y * 0.35) * (0.09 + rock * 0.22));
    c = shade(c, n, vWorld, pl, occlusion);
    oColor = vec4(fogOfWar(c, vWorld), 1.0);
}
