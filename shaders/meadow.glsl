// The mammoth steppe: what grows on open ground. The ground and the grass standing on it both ask here, so they are always of one colour.
// There is no such country left: grass like a prairie's, heath and lichen like a tundra's, over earth that never thaws and has cracked
// into great polygons. In play F.lens carries the year: z how fresh the green is, w how far autumn has got.
struct Meadow {
    vec3 color;
    float shrub, lichen, trough;    // 0..1 how much of it is heath, reindeer moss, or lies in a frost crack
};

// Distance to the nearest crack between frost polygons, in tiles.
float frostCrack(vec2 p) {
    vec2 id = floor(p), f = fract(p), nearest = vec2(0.0);
    float best = 9.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 r = vec2(x, y) + 0.15 + 0.7 * hash2(id + vec2(x, y)) - f;
            float d = dot(r, r);
            if (d < best) { best = d; nearest = r; }
        }
    float edge = 9.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) {
            vec2 r = vec2(x, y) + 0.15 + 0.7 * hash2(id + vec2(x, y)) - f, d = r - nearest;
            if (dot(d, d) > 1e-4) edge = min(edge, dot(0.5 * (nearest + r), normalize(d)));
        }
    return edge;
}

Meadow meadowAt(vec2 xz) {
    Meadow m;
    vec2 warp = vec2(noise(xz * 1.3), noise(xz * 1.3 + 5.2)) - 0.5;
    float fresh = F.lens.z, fall = F.lens.w;
    float broad = fbm(xz * 0.23 + warp * 0.35), small = noise(xz * 2.1 + warp) * 0.6 + noise(xz * 5.3) * 0.4;
    vec3 sedge = mix(vec3(0.122, 0.124, 0.070), vec3(0.108, 0.142, 0.058), fresh), herb = mix(vec3(0.190, 0.176, 0.100), vec3(0.160, 0.186, 0.082), fresh), straw = vec3(0.290, 0.232, 0.138);
    sedge = mix(sedge, vec3(0.165, 0.122, 0.060), fall * 0.8), herb = mix(herb, vec3(0.270, 0.186, 0.086), fall * 0.85), straw = mix(straw, vec3(0.350, 0.250, 0.125), fall);
    float dry = broad + (small - 0.5) * 0.22;
    m.color = mix(sedge, herb, smoothstep(0.32, 0.52, dry));
    m.color = mix(m.color, straw, smoothstep(0.50, 0.70, dry));

    // frost polygons, only where the land is flat and wet: greener down in the cracks, stonier on the rims
    float polygons = smoothstep(0.50, 0.66, fbm(xz * 0.055 + 23.0));
    float d = polygons > 0.0 ? frostCrack(xz * 0.40 + warp * 0.28) / 0.40 : 9.0;
    m.trough = polygons * smoothstep(0.30, 0.04, d + (small - 0.5) * 0.16);
    m.color = mix(m.color, sedge * vec3(0.74, 0.86, 0.72), m.trough * 0.85);
    m.color = mix(m.color, m.color * vec3(1.16, 1.09, 1.0), polygons * smoothstep(0.30, 0.42, d) * smoothstep(0.75, 0.45, d) * 0.7);

    // dwarf birch, crowberry and bilberry in low mats: brown all year, but in autumn they burn
    float mats = fbm(xz * 0.31 + 57.0) * 0.72 + small * 0.28;
    m.shrub = smoothstep(0.565, 0.630, mats) * (1.0 - m.trough);
    vec3 heath = mix(mix(vec3(0.100, 0.076, 0.046), vec3(0.088, 0.098, 0.046), fresh * 0.7), mix(vec3(0.235, 0.060, 0.034), vec3(0.260, 0.130, 0.040), smoothstep(0.35, 0.7, noise(xz * 0.9 + 3.0))), fall);
    m.color = mix(m.color, heath * (0.60 + 0.85 * noise(xz * 9.0 + 3.0)), m.shrub * 0.80);

    // reindeer moss: pale cushions on the driest ground
    m.lichen = smoothstep(0.60, 0.68, noise(xz * 1.9 + 90.0) * 0.55 + noise(xz * 6.1 + 9.0) * 0.45) * smoothstep(0.50, 0.62, broad) * (1.0 - m.shrub) * (1.0 - m.trough);
    m.color = mix(m.color, vec3(0.330, 0.335, 0.265) * (0.80 + 0.35 * noise(xz * 21.0)), m.lichen * 0.62);
    m.color = mix(m.color, vec3(0.235, 0.195, 0.140) * (0.75 + 0.5 * small), F.ambient.w * 0.60);       // under the snow it is all last year's
    return m;
}
