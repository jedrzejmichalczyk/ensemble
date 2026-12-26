// What things are made of. Each is grown, split or worn in its own way and drawn from noise: there is not one photograph in the game.
// The numbers mirror engine::Matter. `q` is a spot on the thing itself, in tiles, so its grain stays with it.
const int PLAIN = 0, ROCK = 1, BARK = 2, BIRCH = 3, WOOD = 4, HIDE = 5, PELT = 6, BONE = 7, FLINT = 8, EARTH = 9, REED = 10, CORD = 11, FLESH = 12,
          BERRY = 13, LEAF = 14, SPRAY = 15, NEEDLE = 16, GRASS = 17, PETAL = 18, PAINT = 19, WATER = 20;

struct Stuff {
    vec3 albedo;
    float height;       // how far it stands out, in tiles: what the light is thrown by
    float gloss, power;
    float through;      // how much light comes through from behind
    float cover;        // how much of the pixel it fills: leaves have edges
    float upright;      // grass is lit as the meadow it belongs to
    float leaf;         // which of many leaves, 0..1: the lowest fall first, stalks stay
};

float noise3(vec3 p) {
    float i = floor(p.z), f = fract(p.z);
    return mix(noise(p.xy + i * 37.17), noise(p.xy + (i + 1.0) * 37.17), f * f * (3.0 - 2.0 * f));
}
// Fades out what is finer than a pixel. px: how much of the thing one pixel spans.
float seenAt(float freq, float px) { return smoothstep(0.42, 0.13, freq * px); }
float rib(float x, float wide) { return smoothstep(wide, 0.0, abs(x)); }
float hairline(float x, float wide, float px) { float w = max(wide, px * 2.2); return rib(x, w) * wide / w; }      // drawn wider and fainter once it is finer than a pixel

// The outline of a leaf on its card: x across -1..1, y from the stalk to the tip.
float leafEdge(vec2 p, float teeth) {
    float wide = sin(3.14159 * pow(clamp(p.y, 0.0, 1.0), 0.72)) * 0.94;
    wide *= 1.0 - teeth * 0.16 * fract(p.y * 9.0 + abs(p.x) * 1.5);
    return max(wide, 0.0) - abs(p.x);
}
// A twig with leaves at both sides, each its own: returns the edge, and which leaf it was.
vec2 sprayEdge(vec2 p) {
    const float kPairs = 7.0;
    vec2 best = vec2(-1.0, 0.0);
    float side = p.x < 0.0 ? 0.5 : 0.0, x = abs(p.x);
    for (int k = -2; k <= 0; ++k) {
        float i = floor(p.y * kPairs / 0.80 + side) + float(k), id = i * 2.0 + side * 2.0;
        if (i - side < -0.6 || i > kPairs - 0.4) continue;
        float at = (i - side + 0.35) / kPairs * 0.80, turn = 0.30 + 0.55 * hash(vec2(id, 3.0)) + 0.35 * p.y;
        vec2 d = vec2(x - 0.10 * hash(vec2(id, 5.0)), (p.y - at) * 2.2), dir = vec2(cos(turn), sin(turn));
        float len = 0.50 + 0.34 * hash(vec2(id, 9.0)), wide = 0.21 + 0.05 * hash(vec2(id, 11.0));
        vec2 on = vec2(dot(d, vec2(-dir.y, dir.x)) / wide, dot(d, dir) / len);
        if (on.y < 0.0 || on.y > 1.0) continue;
        float e = leafEdge(on, 0.8) * wide;
        if (e > best.x) best = vec2(e, id + 1.0);
    }
    return best;
}
// A twig of a spruce: side shoots leaning forward, every one of them bearded with needles.
float twigEdge(vec2 p, float px) {
    float x = abs(p.x), side = p.x < 0.0 ? 0.37 : 0.0;
    float reach = (1.0 - pow(max(p.y, 0.0), 2.2)) * (0.55 + 0.45 * smoothstep(0.0, 0.18, p.y)) * 0.96;
    float shoot = p.y * 6.5 - x * 1.9 + side, d = abs(fract(shoot) - 0.5) * 2.0;           // 0 in the middle of a shoot
    float len = reach * (0.80 + 0.20 * hash(vec2(floor(shoot), side)));
    float comb = abs(fract((x * 1.0 + p.y * 2.3) * 15.0) - 0.5) * 2.0;
    float needles = 1.0 - d * 1.05 + (comb - 0.5) * 0.62 * smoothstep(0.10, 0.03, px);
    return min(needles * 0.35, (len - x) * 1.2 + (comb - 0.5) * 0.10);
}

Stuff stuffOf(int kind, vec3 albedo, vec3 q, vec4 grain, vec3 n, float px, float odd) {
    if (kind >= BERRY && kind < PAINT) albedo = mix(albedo, vec3(dot(albedo, vec3(0.35, 0.50, 0.15))), 0.30);       // nothing that grows is as gaudy as paint
    Stuff s = Stuff(albedo, 0.0, 0.10, 20.0, 0.0, 1.0, 0.0, 1.0);
    float round_ = abs(grain.x * 2.0 - 1.0) * 3.14159 * grain.w * 0.5, along = grain.y * 4.0 + odd * 7.0;
    if (kind == ROCK) {
        float big = noise3(q * 1.9 + odd * 9.0), mid = noise3(q * 5.3 + 3.0), fine = noise3(q * 17.0 + 7.0), dust = noise3(q * 53.0), sees = seenAt(53.0, px);
        float bed = abs(fract(q.y * 4.3 + big * 1.5 + mid * 0.35 + odd) - 0.5), split = noise3(q * vec3(2.3, 1.1, 2.3) + big * 1.2 + fine * 0.10 + 11.0 + odd * 5.0) - 0.5;
        float layer = smoothstep(0.09, 0.0, bed + (fine - 0.5) * 0.10) * smoothstep(0.75, 0.35, abs(n.y)) * smoothstep(0.35, 0.6, mid + 0.1);
        float crack = rib(split, 0.016 + px * 0.6) * smoothstep(0.40, 0.62, noise3(q * 1.7 + 31.0)) * seenAt(12.0, px);
        s.height = big * 0.050 + mid * 0.028 + fine * 0.012 * seenAt(17.0, px) + dust * 0.0032 * sees - crack * 0.014 - layer * 0.012;
        s.albedo *= 0.66 + 0.30 * mid + 0.30 * fine + 0.24 * (dust - 0.5) * sees;
        s.albedo *= mix(vec3(0.88, 0.94, 1.03), vec3(1.10, 1.00, 0.87), smoothstep(0.35, 0.7, big));
        s.albedo *= (1.0 - 0.62 * crack) * (1.0 - 0.30 * layer);
        float wet = noise3(vec3(q.xz * 4.0, q.y * 0.7) + 5.0);
        s.albedo *= mix(vec3(1.0), vec3(0.55, 0.52, 0.51), smoothstep(0.50, 0.78, wet) * smoothstep(0.75, 0.2, abs(n.y)) * 0.75);      // where water runs down
        float up = smoothstep(-0.3, 0.7, n.y), crust = noise3(q * 5.5 + 40.0) * 0.50 + noise3(q * 15.0 + 9.0) * 0.28 + noise3(q * 41.0) * 0.22;
        s.albedo = mix(s.albedo, vec3(0.215, 0.225, 0.175) * (0.55 + 0.9 * dust), smoothstep(0.55, 0.64, crust + 0.05 * up) * 0.62);                              // grey lichen
        s.albedo = mix(s.albedo, vec3(0.255, 0.130, 0.036) * (0.55 + 0.9 * dust), smoothstep(0.655, 0.70, noise3(q * 6.5 + 71.0) * 0.52 + noise3(q * 23.0) * 0.30 + noise3(q * 57.0) * 0.18 + 0.04 * up) * 0.62);     // and the orange one
        s.gloss = 0.08;
    } else if (kind == BARK) {
        vec2 b = vec2(round_ * 30.0, along * 4.6);
        b.x += (noise(b * vec2(0.4, 1.1)) - 0.5) * 1.5;
        float plate = abs(noise(b) - 0.5) * 2.0, flake = noise(vec2(round_ * 42.0, along * 26.0)), deep = smoothstep(0.30, 0.02, plate) * seenAt(28.0, px);
        s.height = plate * 0.020 + flake * 0.006 * seenAt(40.0, px);
        s.albedo *= (0.78 + 0.45 * plate + 0.24 * (flake - 0.5)) * (1.0 - 0.62 * deep);
        s.albedo = mix(s.albedo, s.albedo.ggg * vec3(1.10, 1.06, 1.0) * 1.1, smoothstep(0.35, 0.8, plate) * 0.45);                                                         // weathered grey on the plates
        s.albedo = mix(s.albedo, vec3(0.085, 0.105, 0.040), smoothstep(0.55, 0.75, noise3(q * 4.0 + 3.0) + 0.35 * smoothstep(0.5, 0.0, q.y) - 0.10) * 0.65);                   // moss creeps up from the foot
        s.gloss = 0.05;
    } else if (kind == BIRCH) {
        float ring = along * 1.0, row = floor(ring * 30.0), here = hash(vec2(row, odd * 91.0));
        float dash = smoothstep(0.60, 0.72, noise(vec2(round_ * 26.0 + here * 40.0, row * 3.7))) * step(0.35, here) * rib(fract(ring * 30.0) - 0.5, 0.42) * seenAt(26.0, px);
        float curl = noise(vec2(round_ * 7.0, ring * 13.0)), scar = smoothstep(0.735, 0.775, noise(vec2(round_ * 7.0 + 3.0, ring * 5.0)) * 0.72 + noise(vec2(round_ * 30.0, ring * 40.0)) * 0.28);
        float foot = smoothstep(0.42, 0.05, q.y + (noise(vec2(round_ * 14.0, ring * 6.0)) - 0.5) * 0.5);
        float plate = abs(noise(vec2(round_ * 26.0, along * 5.0)) - 0.5) * 2.0;
        s.albedo *= mix(vec3(0.94, 0.92, 0.90), vec3(1.06, 0.99, 0.92), smoothstep(0.35, 0.65, curl)) * (0.90 + 0.18 * noise(vec2(round_ * 5.0, ring * 60.0)));
        s.albedo = mix(s.albedo, vec3(0.050, 0.043, 0.040), max(dash * 0.80, scar * 0.92));
        s.albedo = mix(s.albedo, vec3(0.110, 0.092, 0.078) * (0.55 + 0.9 * plate), foot * 0.92);
        s.height = curl * 0.004 - dash * 0.003 - scar * 0.008 + foot * plate * 0.020;
        s.gloss = 0.14;
    } else if (kind == WOOD) {
        float streak = noise(vec2(round_ * 85.0, along * 2.6)), wave = noise(vec2(round_ * 24.0 + noise(vec2(along * 2.0, 3.0)), along * 1.1));
        float check = hairline(noise(vec2(round_ * 36.0, along * 0.8) + 7.0) - 0.5, 0.045, 36.0 * px) * smoothstep(0.45, 0.6, noise(vec2(round_ * 9.0, along * 1.7)));
        vec2 k = vec2(fract(along * 1.3 + odd) - 0.5, (round_ - grain.w * 0.6) * 1.6);
        float knot = smoothstep(0.10, 0.04, length(k)) * step(0.4, hash(vec2(floor(along * 1.3 + odd), 5.0)));
        s.albedo *= (0.70 + 0.34 * streak + 0.28 * wave) * (1.0 - 0.55 * check * seenAt(30.0, px)) * (1.0 - 0.5 * knot);
        s.height = streak * 0.004 * seenAt(80.0, px) + wave * 0.004 - check * 0.008 - knot * 0.004;
        s.gloss = 0.12;
    } else if (kind == HIDE) {
        float big = noise3(q * 2.6 + odd * 5.0), mid = noise3(q * 9.0), fine = noise3(q * 38.0), fold = noise3(q * vec3(6.0, 1.2, 6.0) + 9.0);
        s.albedo *= 0.70 + 0.38 * big + 0.20 * mid + 0.12 * (fine - 0.5) * seenAt(38.0, px);
        s.albedo = mix(s.albedo, s.albedo * vec3(0.48, 0.42, 0.38), smoothstep(0.56, 0.80, mid * 0.5 + noise3(q * 1.4 + 20.0) * 0.5) * 0.65);                                 // grease and smoke
        s.albedo = mix(s.albedo, s.albedo * 1.35 + 0.02, smoothstep(0.62, 0.80, noise3(q * vec3(8.0, 2.0, 8.0) + 50.0)) * 0.35);                                            // where the scraper went deeper
        s.height = fold * 0.030 + mid * 0.010 + fine * 0.0030 * seenAt(38.0, px);
        s.gloss = 0.10, s.power = 14.0;
        s.through = 0.10;
    } else if (kind == PELT) {
        // hair lies down the wall, or along the ground; it parts and clumps where it has been slept on
        vec3 bent = q + (vec3(noise3(q * 7.0), noise3(q * 7.0 + 9.0), noise3(q * 7.0 + 17.0)) - 0.5) * 0.045;
        float flat_ = smoothstep(0.55, 0.85, abs(n.y)), across = mix(bent.x * 0.8 + bent.z * 0.6, bent.x * 0.95 - bent.z * 0.3, flat_), down = mix(bent.y, bent.z * 0.95 + bent.x * 0.3, flat_);
        // tufts in overlapping rows, each hair by itself where one is close enough
        float row = down * 11.0 + noise(vec2(across * 26.0, down * 4.0)) * 1.3 + noise(vec2(across * 70.0, down * 9.0)) * 0.7, tuft = fract(row), id = floor(row);
        float streak = noise(vec2(across * 110.0 + id * 5.0, down * 22.0)), clump = noise(vec2(across * 34.0 + id * 11.0, id * 3.0 + down * 2.0));
        float hair = seenAt(70.0, px), sees = seenAt(22.0, px), full = sin(3.14159 * pow(tuft, 0.6));
        streak = mix(0.5, streak, full), clump = mix(0.5, clump, full);         // or the rows would show as lines
        s.albedo *= mix(1.0, 0.70 + 0.60 * clump, 0.35 + 0.65 * sees) * mix(1.0, 0.62 + 0.76 * streak, hair) * mix(1.0, 0.74 + 0.52 * full, 0.8 * sees) * 0.95;
        s.height = streak * 0.006 * hair + clump * 0.014 * sees;
        s.gloss = 0.06, s.power = 10.0;
    } else if (kind == BONE) {
        float streak = noise(vec2(round_ * 60.0, along * 3.0) + q.xy * 3.0), stain = noise3(q * 3.7 + 4.0), pore = noise3(q * 46.0);
        float check = hairline(noise(vec2(round_ * 28.0, along * 1.1) + q.zx) - 0.5, 0.040, 28.0 * px), soil = noise3(q * 11.0 + 8.0);
        s.albedo *= mix(vec3(0.90, 0.90, 0.87), vec3(0.60, 0.46, 0.30), smoothstep(0.38, 0.80, stain * 0.65 + soil * 0.35)) * (0.70 + 0.26 * streak + 0.16 * pore) * (1.0 - 0.6 * check);
        s.albedo = mix(s.albedo, vec3(0.105, 0.080, 0.055), smoothstep(0.56, 0.78, soil * 0.6 + noise3(q * 29.0) * 0.4 - 0.22 * n.y) * 0.55);       // earth in every hollow
        s.height = streak * 0.003 - check * 0.005 + pore * 0.002 * seenAt(46.0, px);
        s.gloss = 0.16, s.power = 26.0;
    } else if (kind == FLINT) {      // glass inside a chalky rind; it breaks in shells
        float shell = noise3(q * 5.0 + 3.0), wave = sin(shell * 60.0 + q.x * 14.0) * 0.5 + 0.5, cloud = noise3(q * 13.0), glass = smoothstep(0.26, 0.10, dot(albedo, vec3(0.333)));
        s.albedo *= mix(0.66 + 0.45 * cloud + 0.25 * noise3(q * 50.0), 0.62 + 0.75 * cloud + 0.18 * wave, glass);
        s.height = shell * 0.030 * glass + wave * 0.0026 * glass * seenAt(24.0, px) + cloud * 0.012 * (1.0 - glass);
        s.gloss = mix(0.08, 1.3, glass), s.power = 34.0;
    } else if (kind == EARTH) {
        float clod = noise3(q * 8.0), crumb = noise3(q * 30.0);
        s.albedo *= 0.62 + 0.45 * clod + 0.32 * crumb;
        s.height = clod * 0.030 + crumb * 0.010 * seenAt(30.0, px);
        s.gloss = 0.02;
    } else if (kind == REED || kind == CORD) {
        float twist = kind == CORD ? sin(along * 160.0 + grain.x * 6.283) * 0.5 + 0.5 : noise(vec2(round_ * 120.0 + grain.x * 9.0, along * 5.0));
        s.albedo *= 0.66 + 0.55 * mix(0.6, twist, seenAt(26.0, px));
        s.height = twist * 0.004 * seenAt(26.0, px);
    } else if (kind == FLESH) {
        float fat = noise3(q * vec3(16.0, 5.0, 16.0)), wet = noise3(q * 30.0);
        s.albedo = mix(s.albedo * (0.7 + 0.5 * wet), vec3(0.62, 0.46, 0.36), smoothstep(0.62, 0.74, fat) * 0.7);
        s.height = fat * 0.010;
        s.gloss = 0.45, s.power = 40.0;
    } else if (kind == LEAF || kind == PETAL) {
        vec2 p = vec2(grain.x * 2.0 - 1.0, grain.y);
        float edge = leafEdge(p, kind == LEAF ? 1.0 : 0.0);
        s.cover = clamp(edge / max(fwidth(edge), 1e-4) + 0.5, 0.0, 1.0);
        float vein = kind == LEAF ? max(rib(p.x, 0.07), rib(fract(p.y * 6.0 - abs(p.x) * 1.6) - 0.5, 0.10) * 0.5) * smoothstep(0.35, 0.10, fwidth(p.x)) : 0.0;
        float blotch = noise(p * vec2(2.5, 4.0) + q.xz * 9.0);
        s.albedo *= (0.78 + 0.42 * blotch) * (1.0 + 0.25 * vein);
        s.height = -vein * 0.004;
        s.through = 0.45, s.gloss = 0.16, s.power = 16.0;
    } else if (kind == SPRAY) {
        vec2 p = vec2(grain.x * 2.0 - 1.0, grain.y), e = sprayEdge(p);
        float wide = max(fwidth(p.x), fwidth(p.y)), stalk = 0.03 - abs(p.x);
        float edge = max(e.x, stalk * step(p.y, 0.86));
        s.cover = clamp(edge / max(wide, 1e-4) + 0.5, 0.0, 1.0);
        float own = hash(vec2(e.y, odd * 31.0 + floor(q.x * 7.0)));
        s.albedo *= (0.60 + 0.70 * own) * (0.62 + 0.38 * smoothstep(0.0, 0.07, e.x));
        s.albedo = mix(s.albedo, s.albedo * vec3(1.35, 1.0, 0.6), step(0.8, own) * 0.6);
        s.leaf = e.x < stalk ? 1.0 : hash(vec2(e.y * 3.1, floor(q.x * 5.0) + 7.0 * floor(q.y * 5.0)));
        if (e.x < stalk) s.albedo = vec3(0.10, 0.065, 0.04);
        s.height = own * 0.004;
        s.through = 0.42, s.gloss = 0.14, s.power = 14.0;
    } else if (kind == BERRY) {
        s.albedo *= 0.85 + 0.3 * noise3(q * 20.0);
        s.gloss = 0.75, s.power = 38.0, s.through = 0.25;
    } else if (kind == NEEDLE) {
        vec2 p = vec2(grain.x * 2.0 - 1.0, grain.y);
        float wide = max(fwidth(p.x), fwidth(p.y)), edge = twigEdge(p, wide);
        s.cover = clamp(edge / max(fwidth(edge), 1e-4) + 0.5, 0.0, 1.0);
        float comb = abs(fract((abs(p.x) + p.y * 2.3) * 15.0) - 0.5) * 2.0;
        s.albedo *= mix(0.78, 0.45 + 0.75 * comb, smoothstep(0.10, 0.03, wide)) * (0.70 + 0.55 * p.y) * (0.75 + 0.5 * noise3(q * 3.0));
        s.albedo = mix(s.albedo, vec3(0.115, 0.075, 0.048), rib(p.x, 0.05) * 0.8);
        s.through = 0.30, s.gloss = 0.10;
    } else if (kind == GRASS) {
        s.albedo *= mix(0.40, 1.22, smoothstep(0.0, 0.75, grain.y)) * (0.92 + 0.16 * smoothstep(0.35, 0.0, abs(grain.x - 0.5)));
        s.through = 0.35, s.gloss = 0.05, s.upright = 0.72;
    }
    return s;
}

// Tilts a normal by the height of the surface around it, whatever that height was made from.
vec3 embossed(vec3 n, vec3 p, float h) {
    vec3 px = dFdx(p), py = dFdy(p), r1 = cross(py, n), r2 = cross(n, px);
    float det = dot(px, r1);
    vec3 grad = (dFdx(h) * r1 + dFdy(h) * r2) * (det < 0.0 ? -1.0 : 1.0);
    vec3 t = abs(det) * n - grad;
    return dot(t, t) > 1e-20 ? normalize(t) : n;
}
