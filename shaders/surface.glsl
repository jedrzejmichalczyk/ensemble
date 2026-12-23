// Lighting, hatching, fog of war and the cave wall. Fragment shaders of the world pass only.
layout(set = 2, binding = 0) uniform sampler2DShadow shadowMap;
layout(set = 2, binding = 1) uniform sampler2D sightMap;    // r visible, g explored; one texel per tile
layout(set = 2, binding = 2) uniform sampler2D glyphMap;    // 8x8 cave paintings

float shadow(vec3 p) {
    vec4 c = F.shadowProj * vec4(p, 1.0);
    vec2 uv = c.xy * vec2(0.5, -0.5) + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
    float s = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) s += texture(shadowMap, vec3(uv + vec2(x, y) * 1.2 / 2048.0, c.z - 0.0015));
    return s / 9.0;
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

// --- hatching ---------------------------------------------------------------------------------

// One family of broken pen strokes, `gap` world units apart, running across `dir`.
float strokes(vec2 p, vec2 dir, float gap) {
    float u = dot(p, dir) / gap, v = dot(p, vec2(-dir.y, dir.x)) / gap;
    u += (noise(vec2(u, v) * 0.45) - 0.5) * 0.55;
    float weight = 0.21 * smoothstep(0.2, 0.6, noise(vec2(floor(u) * 7.31, v * 0.22)));
    float aa = 0.7 / (F.right.w * gap);
    return (1.0 - smoothstep(weight - aa, weight + aa, abs(fract(u) - 0.5))) * step(0.02, weight);
}
// Strokes stay a few pixels apart at any zoom: blend between two power-of-two spacings.
float hatch(vec2 p, vec2 dir) {
    float level = log2(5.0 / F.right.w), gap = exp2(floor(level));
    return mix(strokes(p, dir, gap), strokes(p, dir, gap * 2.0), fract(level));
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
    int glyph = 32 + int(hash(id + 31.7) * 10.99);
    vec2 uv = (vec2(glyph % 8, glyph / 8) + vec2(0.5 + q.x, 0.5 - q.y)) / 8.0;
    float a = textureLod(glyphMap, uv, 0.0).r;
    a *= smoothstep(0.18, 0.62, noise(p * 2.3) * 0.65 + noise(p * 9.0) * 0.35) * 0.65 + 0.3;  // flaked away
    vec3 pigment = hash(id + 47.0) < 0.62 ? vec3(0.42, 0.11, 0.045) : vec3(0.085, 0.06, 0.055);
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
    float tone = smoothstep(-0.34, -0.28, relief) * 0.16 + smoothstep(0.22, 0.28, relief) * 0.14 + relief * 0.07;
    vec3 c = mix(vec3(0.32, 0.225, 0.15), vec3(0.56, 0.43, 0.29), smoothstep(0.2, 0.8, big.x * 0.65 + mid.x * 0.35));
    c = mix(c, vec3(0.45, 0.21, 0.095), smoothstep(0.58, 0.85, noise(p * 0.21 + 13.0 + warp * 0.3)) * 0.5);  // iron stain
    c = mix(c, vec3(0.14, 0.105, 0.085), smoothstep(0.55, 0.9, noise(p * 0.16 + 41.0)) * 0.55);              // old soot
    float grain = (noise(p * 17.0) - 0.5) * 0.16 + (fine.x - 0.5) * 0.12;
    c *= 0.86 + tone + grain;
    // faint strata, and the ink of a ledge's underside here and there
    float layer = p.y * 0.8 + noise(p * vec2(0.3, 0.6) + 57.0) * 2.2 + warp.y * 0.25 + (noise(p * 4.0) - 0.5) * 0.13;
    float seam = abs(fract(layer) - 0.5), here = smoothstep(0.52, 0.75, noise(p * vec2(0.55, 0.3) + floor(layer) * 7.0)) * smoothstep(0.25, 0.7, noise(p * 6.0));
    c = mix(c, vec3(0.68, 0.58, 0.43), (1.0 - smoothstep(0.02, 0.14, seam)) * here * 0.22);
    c = mix(c, vec3(0.12, 0.08, 0.06), (1.0 - smoothstep(0.012, 0.035, abs(fract(layer) - 0.39))) * here * 0.55);
    c = paintings(p, c, grain);
    c = mix(c, vec3(0.09, 0.06, 0.045), cracks(p) * 0.85);
    c *= 0.80 + 0.38 * smoothstep(0.2, 0.85, noise(p * 0.13 + vec2(0.0, sin(F.sunDir.w * 2.3) * 0.02)));  // torch pools
    return c * mix(vec3(1.0), vec3(0.60, 0.52, 0.55), F.sunColor.w);
}

// --- what the tribe knows ---------------------------------------------------------------------

// How far the world has been painted onto the wall here: ragged like a brush edge, crosses 0.5.
float knowledge(vec3 world) {
    vec2 xz = world.xz, pl = plane(world);
    vec2 warp = vec2(noise(xz * 0.8), noise(xz * 0.8 + 7.7)) - 0.5;
    float g = texture(sightMap, (xz + warp * 1.6) / F.screen.z).g;
    float bristle = noise(vec2(pl.x + pl.y, (pl.y - pl.x) * 6.0) * 1.3) - 0.5;
    g += bristle * 0.22 + (noise(xz * 3.3) - 0.5) * 0.2;
    float margin = min(min(xz.x, xz.y), min(F.screen.z - xz.x, F.screen.z - xz.y));  // the valley ends in rock too
    return min(g, (margin + (warp.x + bristle) * 1.2) * 0.45);
}

// What the player does not know yet is still bare rock; what they remember is a faded drawing.
vec3 fogOfWar(vec3 color, vec3 world, float known) {
    vec2 xz = world.xz;
    float visible = texture(sightMap, xz / F.screen.z).r;
    visible = smoothstep(0.2, 0.8, visible + (noise(xz * 2.1) - 0.5) * 0.4 * (1.0 - visible));
    if (visible < 1.0) {
        float grey = dot(color, vec3(0.3, 0.6, 0.1));
        vec3 sepia = mix(vec3(0.14, 0.10, 0.078), vec3(0.70, 0.58, 0.41), smoothstep(0.0, 0.75, grey)) * (1.0 - 0.45 * F.sunColor.w);
        color = mix(mix(sepia, color * 0.8, 0.12), color, visible);
    }
    if (known > 0.68) return color;
    vec3 wall = caveWall(plane(world));
    wall = mix(wall, color, smoothstep(0.26, 0.34, known) * 0.4);  // the first thin wash ahead of the brush
    vec3 c = mix(wall, color, smoothstep(0.47, 0.52, known));
    float line = 1.0 - smoothstep(0.02, 0.055, abs(known - 0.485));
    return mix(c, INK, line * (0.35 + 0.5 * noise(xz * 5.0)));
}
vec3 fogOfWar(vec3 color, vec3 world) { return fogOfWar(color, world, knowledge(world)); }

// --- surfaces ---------------------------------------------------------------------------------

// Snow lies on whatever faces the sky.
vec3 settleSnow(vec3 albedo, float up, vec2 where, float cover) {
    float n = noise(where * 2.7) * 0.7 + noise(where * 9.0) * 0.3;
    float k = smoothstep(0.66, 0.74, up + (n - 0.5) * 0.45) * smoothstep(0.0, 1.0, F.ambient.w * 1.9 - n * 0.9);
    return mix(albedo, vec3(0.60, 0.64, 0.72) * (0.92 + 0.16 * noise(where * 0.6 + 9.0)), k * cover);
}

// Flat tones and pen work. hatchPos is anchored to the thing drawn; occlusion is painted-in shade 0..1.
vec3 shade(vec3 albedo, vec3 n, vec3 p, vec2 hatchPos, float occlusion) {
    float ndl = dot(n, F.sunDir.xyz) + (noise(hatchPos * 7.0) - 0.5) * 0.16;
    float half_ = smoothstep(0.07, 0.12, ndl), full = smoothstep(0.45, 0.50, ndl);
    float open = smoothstep(0.3, 0.7, shadow(p));
    float lit = half_ * open;
    vec3 lamps = pointLights(p, n);
    vec3 cool = mix(vec3(0.84, 0.81, 0.98), vec3(1.0), lit);  // shade is washed in thin blue-violet ink
    vec3 c = albedo * (F.ambient.rgb * cool + F.sunColor.rgb * lit * (0.54 + 0.24 * full) + lamps);
    float wash = noise(vec2(hatchPos.x + hatchPos.y * 0.6, hatchPos.y * 4.5) * 2.2) - 0.5;
    c *= 1.0 + wash * 0.11 + (noise(hatchPos * 1.9) - 0.5) * 0.10;
    c *= 1.0 - occlusion * vec3(0.34, 0.36, 0.28);
    float dark = max(1.0 - lit, occlusion * 0.6) * (1.0 - clamp(lamps.r * 1.3, 0.0, 0.85));
    if (dark > 0.02) {
        float pen = hatch(hatchPos, vec2(0.80, -0.60));
        float cast_ = half_ * (1.0 - open);
        if (cast_ > 0.02) pen = max(pen, hatch(hatchPos, vec2(0.26, 0.97)) * cast_ * 0.8);
        c = mix(c, INK * 0.7, pen * dark * 0.46);
    }
    return c;
}
