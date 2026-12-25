// Lighting, fog of war and the cave wall. Fragment shaders of the world pass only.
#include "pictures.glsl"
#ifdef BROWSER
PICTURE(0, shadowMap);
float lightAt(vec3 c) {     // SDL has no comparison samplers there, so the four depths are compared and blended here
    vec2 at = c.xy * 2048.0 - 0.5, f = fract(at);
    ivec2 i = ivec2(floor(at)), top = ivec2(2047);
    vec4 d = vec4(texelFetch(AT(shadowMap), clamp(i, ivec2(0), top), 0).r, texelFetch(AT(shadowMap), clamp(i + ivec2(1, 0), ivec2(0), top), 0).r,
                  texelFetch(AT(shadowMap), clamp(i + ivec2(0, 1), ivec2(0), top), 0).r, texelFetch(AT(shadowMap), clamp(i + 1, ivec2(0), top), 0).r);
    vec4 l = step(vec4(c.z), d);
    return mix(mix(l.x, l.y, f.x), mix(l.z, l.w, f.x), f.y);
}
#else
layout(set = 2, binding = 0) uniform sampler2DShadow shadowMap;
float lightAt(vec3 c) { return texture(shadowMap, c); }
#endif
PICTURE(1, sightMap);    // r visible, g explored, b ashes; one texel per tile
PICTURE(2, glyphMap);    // 8x8 cave paintings

float shadow(vec3 p) {
    if (staged() && p.y < F.reel.w) return 0.0;
    vec4 c = F.shadowProj * vec4(p, 1.0);
    vec2 uv = c.xy * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
    float s = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) s += lightAt(vec3(uv + vec2(x, y) * 1.4 / 2048.0, c.z - 0.0010));
    return s / 9.0;
}

// What reaches a surface from everywhere but the sun: the sky above it, and the light that comes back up from sunlit grass or snow.
vec3 skyAndEarth(vec3 n) {
    vec3 sky = F.ambient.rgb * mix(vec3(0.62, 0.52, 0.42), vec3(0.94, 1.02, 1.16), 0.5 + 0.5 * n.y);
    vec3 earth = mix(vec3(0.225, 0.170, 0.098), vec3(0.330, 0.350, 0.400), F.ambient.w);
    return sky + F.sunColor.rgb * earth * (0.30 + 1.1 * max(F.sunDir.y, 0.0)) * (0.62 - 0.38 * n.y);
}

vec3 pointLights(vec3 p, vec3 n) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(F.screen.w); ++i) {
        vec3 d = F.lightPos[i].xyz - p;
        float k = clamp(1.0 - length(d) / F.lightPos[i].w, 0.0, 1.0);
        sum += F.lightCol[i].rgb * k * k * (0.45 + 0.55 * max(dot(n, normalize(d)), 0.0));
    }
    return sum;
}

// --- the cave wall ----------------------------------------------------------------------------

// Ochre and manganese animals and hands, one to a patch of rock at most.
vec3 paintings(vec2 p, vec3 rock, float grain) {
    const float CELL = 4.6;
    vec2 id = floor(p / CELL);
    float pick = hash(id + 5.3);
    if (pick > 0.34) return rock;
    vec2 centre = (id + 0.5 + (hash2(id + 11.0) - 0.5) * 0.3) * CELL;
    float size = 2.1 + 1.0 * hash(id + 2.9), turn = (hash(id + 8.1) - 0.5) * 0.55;
    vec2 q = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * (p - centre) / size;
    q += (vec2(noise(p * 3.1), noise(p * 3.1 + 9.0)) - 0.5) * 0.035;  // an unsteady finger
    if (any(greaterThan(abs(q), vec2(0.49)))) return rock;
    int glyph = 47 + int(hash(id + 31.7) * 10.99);
    vec2 uv = (vec2(glyph % 8, glyph / 8) + vec2(0.5 + q.x, 0.5 - q.y)) / 8.0;
    float a = textureLod(AT(glyphMap), uv, 0.0).r;
    a *= smoothstep(0.18, 0.62, noise(p * 2.3) * 0.65 + noise(p * 9.0) * 0.35) * 0.65 + 0.3;  // flaked away
    vec3 pigment = hash(id + 47.0) < 0.62 ? vec3(0.30, 0.070, 0.030) : vec3(0.030, 0.024, 0.024);
    return mix(rock, pigment * (0.85 + grain), a * 0.88);
}

// A fracture: one jagged, tapering stroke inside some patches of rock.
float cracks(vec2 p) {
    const float CELL = 3.4;
    vec2 id = floor(p / CELL);
    if (hash(id + 61.0) > 0.45) return 0.0;
    vec2 q = p - (id + 0.5) * CELL;
    q += (vec2(noise(p * 2.1), noise(p * 2.1 + 5.0)) - 0.5) * 0.3 + (vec2(noise(p * 8.0), noise(p * 8.0 + 3.0)) - 0.5) * 0.11;
    float turn = hash(id + 67.0) * 3.14159, len = CELL * (0.22 + 0.16 * hash(id + 71.0));
    vec2 along = vec2(cos(turn), sin(turn)), knee = vec2(-along.y, along.x) * (hash(id + 73.0) - 0.5) * 0.7;
    float d = min(segment(q, -along * len, knee), segment(q, knee, along * len));
    d = min(d, segment(q, knee, knee + vec2(-along.y, along.x) * len * 0.25) + 0.008);
    float px = 1.0 / F.right.w, width = max(0.024 * (1.0 - length(q) / (len * 1.3)), px * 0.35);
    return (1.0 - smoothstep(width - px * 0.6, width + px * 0.6, d)) * step(length(q), len * 1.25);
}

// Rough limestone by torchlight. p is on the picture plane, so the wall holds still while panning.
vec3 caveWall(vec2 p) {
    vec2 warp = vec2(noise(p * 0.9), noise(p * 0.9 + 4.7)) - 0.5;
    vec2 bed = p * vec2(0.75, 1.3);  // limestone breaks in flat ledges
    vec3 big = noised(bed * 0.38 + warp * 0.5), mid = noised(bed * 1.15 + 31.0 + warp), fine = noised(p * 3.6 + 7.0);
    // light from the upper left, cut into a few flat tones like a painted rock face
    float relief = dot(big.yz * 0.55 + mid.yz * 0.34 + fine.yz * 0.13, vec2(0.6, -0.8));
    float tone = clamp(relief * 0.75, -0.42, 0.55);
    vec3 c = mix(vec3(0.115, 0.095, 0.080), vec3(0.235, 0.190, 0.150), smoothstep(0.2, 0.8, big.x * 0.65 + mid.x * 0.35));
    c = mix(c, vec3(0.20, 0.095, 0.050), smoothstep(0.58, 0.85, noise(p * 0.21 + 13.0 + warp * 0.3)) * 0.5);  // iron stain
    c = mix(c, vec3(0.045, 0.038, 0.036), smoothstep(0.55, 0.9, noise(p * 0.16 + 41.0)) * 0.55);              // old soot
    float grain = (noise(p * 17.0) - 0.5) * 0.16 + (fine.x - 0.5) * 0.12;
    c *= 0.86 + tone + grain;
    // faint strata, and the ink of a ledge's underside here and there
    float layer = p.y * 0.8 + noise(p * vec2(0.3, 0.6) + 57.0) * 2.2 + warp.y * 0.25 + (noise(p * 4.0) - 0.5) * 0.13;
    float seam = abs(fract(layer) - 0.5), here = smoothstep(0.52, 0.75, noise(p * vec2(0.55, 0.3) + floor(layer) * 7.0)) * smoothstep(0.25, 0.7, noise(p * 6.0));
    c = mix(c, vec3(0.31, 0.26, 0.20), (1.0 - smoothstep(0.02, 0.14, seam)) * here * 0.22);
    c = mix(c, vec3(0.035, 0.027, 0.024), (1.0 - smoothstep(0.012, 0.035, abs(fract(layer) - 0.39))) * here * 0.55);
    c = paintings(p, c, grain);
    c = mix(c, vec3(0.025, 0.02, 0.018), cracks(p) * 0.85);
    c *= 0.55 + 0.75 * smoothstep(0.2, 0.85, noise(p * 0.13 + vec2(0.0, sin(F.sunDir.w * 2.3) * 0.02)));  // torch pools
    return c * mix(vec3(1.0), vec3(0.60, 0.52, 0.55), F.sunColor.w);
}

// --- what the tribe knows ---------------------------------------------------------------------

// How far the world has been painted onto the wall here: ragged like a brush edge, crosses 0.5.
float knowledge(vec3 world) {
    if (staged()) return 1.0;
    vec2 xz = world.xz, pl = plane(world);
    vec2 warp = vec2(noise(xz * 0.8), noise(xz * 0.8 + 7.7)) - 0.5;
    float g = texture(AT(sightMap), (xz + warp * 1.6) / F.screen.z).g;
    float bristle = noise(vec2(pl.x + pl.y, (pl.y - pl.x) * 6.0) * 1.3) - 0.5;
    g += bristle * 0.22 + (noise(xz * 3.3) - 0.5) * 0.2;
    float margin = min(min(xz.x, xz.y), min(F.screen.z - xz.x, F.screen.z - xz.y));  // the valley ends in rock too
    return min(g, (margin + (warp.x + bristle) * 1.2) * 0.45);
}

// The further away, the more air lies before a thing, and the air is brightest round the sun.
vec3 throughAir(vec3 color, vec3 world) {
    vec3 ray = world - eyeAt();
    float far = length(ray);
    ray /= far;
    float thick = F.lens.z * (0.35 + 0.65 * exp(-max(world.y, 0.0) / 90.0));
    float towards = max(dot(ray, F.sunDir.xyz), 0.0);
    vec3 air = F.air.rgb + F.sunColor.rgb * F.lens.w * (0.10 * towards + 0.9 * pow(towards, 14.0));
    return mix(air, color, exp(-far * thick));
}

// What the player does not know yet is still bare rock; what they remember is a faded drawing.
vec3 fogOfWar(vec3 color, vec3 world, float known) {
    if (staged()) return throughAir(color, world);
    vec2 xz = world.xz;
    float visible = texture(AT(sightMap), xz / F.screen.z).r;
    visible = smoothstep(0.2, 0.8, visible + (noise(xz * 2.1) - 0.5) * 0.4 * (1.0 - visible));
    if (visible < 1.0) {
        float grey = dot(color, vec3(0.3, 0.6, 0.1));
        vec3 sepia = mix(vec3(0.030, 0.028, 0.028), vec3(0.34, 0.31, 0.27), smoothstep(0.0, 0.75, grey)) * (1.0 - 0.35 * F.sunColor.w);
        color = mix(mix(sepia, color * 0.6, 0.35), color, visible);
    }
    if (known > 0.68) return color;
    vec3 wall = caveWall(plane(world));
    wall = mix(wall, color, smoothstep(0.26, 0.34, known) * 0.4);  // the first thin wash ahead of the brush
    vec3 c = mix(wall, color, smoothstep(0.47, 0.52, known));
    float line = 1.0 - smoothstep(0.02, 0.055, abs(known - 0.485));
    return mix(c, INK * 0.4, line * (0.2 + 0.3 * noise(xz * 5.0)));
}
vec3 fogOfWar(vec3 color, vec3 world) { return fogOfWar(color, world, knowledge(world)); }

// --- surfaces ---------------------------------------------------------------------------------

// Snow lies on whatever faces the sky.
vec3 snowOn(vec3 albedo, float up, vec2 where, float cover, float lying) {
    float n = noise(where * 2.7) * 0.7 + noise(where * 9.0) * 0.3;
    float k = smoothstep(0.66, 0.74, up + (n - 0.5) * 0.45) * lying;
    return mix(albedo, vec3(0.42, 0.470, 0.55) * (0.86 + 0.28 * noise(where * 0.6 + 9.0)), k * cover);
}

vec3 settleSnow(vec3 albedo, float up, vec2 where, float cover) {
    if (F.ambient.w <= 0.0) return albedo;
    float n = noise(where * 2.7) * 0.7 + noise(where * 9.0) * 0.3;
    return snowOn(albedo, up, where, cover, smoothstep(0.0, 1.0, F.ambient.w * 1.9 - n * 0.9));
}

// The shade of clouds sailing over the valley, 0..1.
float clouds(vec3 p) {
    if (F.focus.w < 0.0) return 0.0;        // none pass over somebody who sits for their portrait
    vec2 q = p.xz * 0.055 + F.sunDir.w * vec2(0.012, 0.007);
    return smoothstep(0.42, 0.66, fbm(q));
}

// Light on rough matter. `where` is anchored to the thing drawn and carries its grain; occlusion is
// shade that no lamp explains: corners, undergrowth, the foot of a wall.
vec3 shade(vec3 albedo, vec3 n, vec3 p, vec2 where, float occlusion, float rough) {
    vec3 view = normalize(cross(F.right.xyz, F.up.xyz));
    // carved, not moulded: the grain tilts the surface
    vec3 coarse = noised(where * 5.0), fine = noised(where * 17.0 + 9.0);
    vec2 g = coarse.yz * 0.13 + fine.yz * 0.10;
    n = normalize(n + (F.right.xyz * g.x + F.up.xyz * g.y) * rough);
    albedo *= 0.80 + 0.26 * coarse.x + 0.16 * fine.x;

    float ndl = dot(n, F.sunDir.xyz), day = 1.0 - F.sunColor.w;
    float open = shadow(p + n * 0.05) * (1.0 - 0.72 * clouds(p) * (0.35 + 0.65 * day));
    float lit = smoothstep(-0.05, 0.85, ndl) * open;
    vec3 sky = skyAndEarth(n);
    float edge = pow(1.0 - clamp(dot(n, view), 0.0, 1.0), 3.0);
    vec3 half_ = normalize(F.sunDir.xyz + view);
    float gloss = pow(max(dot(n, half_), 0.0), 22.0) * 0.16 * open;
    vec3 lamps = pointLights(p, n);

    vec3 c = albedo * (sky * (1.0 - 0.72 * occlusion) + F.sunColor.rgb * lit * 1.12 * (1.0 - 0.35 * occlusion) + lamps * (1.0 - 0.3 * occlusion));
    c += (F.sunColor.rgb * (0.10 + 0.24 * open) + F.ambient.rgb * 0.16) * edge * (0.25 + albedo) * rough;  // light creeping round the edge
    c += F.sunColor.rgb * gloss * rough;
    return c;
}

// The same for things whose material is known, see matter.glsl. through: how much of the sun behind it a leaf lets pass.
vec3 shadeMatter(vec3 albedo, vec3 n, vec3 p, float occlusion, float gloss, float power, float through) {
    vec3 view = staged() ? normalize(eyeAt() - p) : toEye(), sun = F.sunDir.xyz;
    float ndl = dot(n, sun), day = 1.0 - F.sunColor.w;
    float open = shadow(p + n * 0.04) * (1.0 - 0.72 * clouds(p) * (0.35 + 0.65 * day));
    float lit = smoothstep(-0.05, 0.92, ndl) * open;
    vec3 sky = skyAndEarth(n) * (1.0 - 0.70 * occlusion), lamps = pointLights(p, n);
    vec3 c = albedo * (sky + F.sunColor.rgb * lit * 1.18 * (1.0 - 0.30 * occlusion) + lamps * (1.0 - 0.3 * occlusion));
    float behind = max(-ndl, 0.0) * 0.65 + 0.35 * pow(max(dot(-view, sun), 0.0), 3.0);
    c += albedo * vec3(1.18, 1.10, 0.62) * F.sunColor.rgb * behind * through * open;
    float edge = pow(1.0 - clamp(dot(n, view), 0.0, 1.0), 3.5);
    c += (F.sunColor.rgb * (0.05 + 0.20 * open) + F.ambient.rgb * 0.14) * edge * (0.12 + albedo) * (1.0 - occlusion * 0.5);       // light creeping round the edge
    vec3 half_ = normalize(sun + view);
    c += (F.sunColor.rgb * open * step(0.0, ndl) + lamps * 0.25) * pow(max(dot(n, half_), 0.0), power) * gloss * (0.35 + 0.65 * albedo);
    return c;
}
