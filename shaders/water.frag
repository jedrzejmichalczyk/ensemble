#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
PICTURE(3, heightMap);   // r = ground height at tile corners, (N+1)^2 texels
layout(location = 0) in vec3 vWorld;
layout(location = 0) out vec4 oColor;                       // premultiplied

// Coverage of a pen line of roughly `width` pixels where f crosses zero.
float pen(float f, float width, float slope) { return 1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, abs(f) / max(slope, 1e-5)); }
float pen(float f, float width) { return pen(f, width, fwidth(f)); }

void main() {
    vec2 xz = vWorld.xz, pl = plane(vWorld);
    vec2 uv = (xz + 0.5) / (F.screen.z + 1.0);
    float depth = -texture(AT(heightMap), uv).r;
    if (depth < 0.0) discard;
    float t = F.sunDir.w, px = 1.0 / F.right.w;
    float d = depth + (noise(xz * 1.1) - 0.5) * 0.16 + (noise(xz * 3.7 + t * 0.07) - 0.5) * 0.05;
    vec3 eye = toEye(), away = -normalize(vec3(eye.x, 0.0, eye.z));

    // Gusts run over it and ruffle it; between them lie calm lanes, dark and smooth.
    float gust = smoothstep(0.34, 0.72, noise(xz * 0.21 + vec2(-t * 0.055, t * 0.030)) * 0.68 + noise(pl * vec2(0.55, 1.5) + vec2(-t * 0.10, t * 0.04)) * 0.32);
    gust *= smoothstep(0.0, 0.45, depth);
    vec2 w = pl + (vec2(noise(pl * 0.45), noise(pl * 0.45 + 31.0)) - 0.5) * 0.9 + (vec2(noise(pl * 2.7), noise(pl * 2.7 + 31.0)) - 0.5) * 0.10;
    vec3 wa = noised(mat2(0.96, 0.28, -0.28, 0.96) * w * vec2(1.7, 4.2) + vec2(t * 0.20, -t * 0.42));
    vec3 wb = noised(mat2(0.94, -0.34, 0.34, 0.94) * w * vec2(4.1, 10.5) + vec2(-t * 0.36, -t * 0.80));
    vec3 wc = noised(mat2(0.98, 0.17, -0.17, 0.98) * w * vec2(9.5, 24.0) + vec2(t * 0.7, -t * 1.5));
    vec2 tilt = wa.yz * 0.055 + wb.yz * (0.035 + 0.130 * gust) + wc.yz * (0.02 + 0.150 * gust) * smoothstep(0.55, 0.15, 24.0 * px);
    vec3 facing = normalize(vec3(0.0, 1.0, 0.0) + F.right.xyz * tilt.x * 0.7 + away * tilt.y);

    float sun = shadow(vWorld) * (1.0 - 0.6 * clouds(vWorld));
    vec3 lamps = pointLights(vWorld, vec3(0.0, 1.0, 0.0)), day = F.ambient.rgb + F.sunColor.rgb * 0.7 * sun + lamps;

    // Down into it: clear at the edge, green over the shallows, and soon nothing but dark.
    float clear = exp(-depth * 3.6);
    vec3 body = mix(vec3(0.013, 0.043, 0.050), vec3(0.058, 0.110, 0.084), smoothstep(0.70, 0.06, d)) * day;

    // What lies on it: the sky, or the bank behind if that is high enough.
    vec3 r = reflect(-eye, facing);
    vec3 sky = F.ambient.rgb * mix(vec3(1.60, 1.62, 1.66), vec3(0.42, 0.56, 0.78), smoothstep(0.20, 0.80, r.y)) + F.sunColor.rgb * 0.05;
    float bank = 0.0, reach = 0.25;
    for (int i = 0; i < 7; ++i) {
        vec3 q = vWorld + r * reach;
        bank = max(bank, smoothstep(0.0, 0.35, texture(AT(heightMap), (q.xz + 0.5) / (F.screen.z + 1.0)).r - q.y));
        reach *= 1.62;
    }
    sky = mix(sky, vec3(0.070, 0.062, 0.042) * day, bank * 0.9);
    float mirror = 0.02 + 0.98 * pow(1.0 - clamp(dot(facing, eye), 0.0, 1.0), 4.6);
    mirror *= smoothstep(0.0, 0.12, depth);

    float a = 1.0 - clear * (1.0 - mirror);
    vec3 c = body * (1.0 - clear) * (1.0 - mirror) + sky * mirror * 1.5;

    // Light gathered by the ripples wanders over the bed of the shallows.
    vec2 k = xz * 3.1 + (vec2(noise(xz * 2.0 + t * 0.21), noise(xz * 2.0 - t * 0.17 + 9.0)) - 0.5) * 1.5;
    float web = 1.0 - abs(noise(k + t * 0.13) - 0.5) * 2.0, web2 = 1.0 - abs(noise(k * 1.27 - t * 0.17 + 5.0) - 0.5) * 2.0;
    c += F.sunColor.rgb * vec3(0.90, 1.0, 0.72) * pow(web * web2, 7.0) * 0.16 * sun * clear * smoothstep(0.02, 0.14, depth);

    // rings creeping in towards the shore, no more than a breath
    float u = d * 7.5 + t * 0.24 + noise(xz * 1.4) * 0.8, ring = smoothstep(0.62, 1.0, sin(u * 6.283) * 0.5 + 0.5) * smoothstep(0.42, 0.30, depth) * smoothstep(0.03, 0.10, depth);
    c += sky * ring * 0.10 * smoothstep(0.40, 0.70, noise(xz * 1.7 + vec2(t * 0.07, 0.0)));

    // a thin hem of foam and what it carries, lapping at the edge
    float lap = 0.010 * sin(t * 1.3 + noise(xz * 0.7) * 9.0), bulge = abs(noise(xz * 4.6 + vec2(t * 0.10, -t * 0.07)) - 0.5) * 0.11;
    float edge = depth - 0.018 - lap - bulge, foam = 1.0 - smoothstep(0.0, max(fwidth(edge) * 1.5, 0.012), edge);
    foam *= 0.25 + 0.6 * smoothstep(0.35, 0.65, noise(xz * 13.0));
    c = mix(c, vec3(0.34, 0.35, 0.31) * day, foam * 0.55);
    a = mix(a, 0.75, foam * 0.55);

    // the sun itself, thrown back by the ripples
    float glint = pow(max(dot(r, F.sunDir.xyz), 0.0), 90.0) * sun * smoothstep(0.03, 0.3, depth);
    c += F.sunColor.rgb * glint * (0.35 + 0.9 * gust);
    a = max(a, min(glint, 1.0));
    c /= max(a, 0.05);

    // glitter: short bright dashes that wink, a broad moon path by night
    vec2 g = vec2(pl.x * 3.2, pl.y * 8.0), gid = floor(g);
    float beat = t * 1.7 + hash(gid) * 9.0;
    float path = smoothstep(0.5, 0.75, noise(pl * vec2(0.35, 0.22) + 3.0));
    if (hash(gid + floor(beat) * 13.0) < 0.006 + path * (0.07 + 0.07 * F.sunColor.w)) {
        vec2 f = fract(g) - 0.5;
        float taper = 1.0 - abs(f.x) / max(0.48 * sin(fract(beat) * 3.14159), 1e-3);
        float dash = smoothstep(0.0, 0.3, 0.2 * taper - abs(f.y + f.x * f.x * 0.4)) * smoothstep(0.2, 0.45, depth) * sun;
        c += dash * (F.sunColor.rgb * mix(0.75, 1.1, F.sunColor.w) + lamps) * (0.5 + 0.5 * path);
        a = mix(a, 0.95, dash);
    }

    // a crust of ice creeps out from the banks; far north (reel.w, in the game) it closes everything
    float frozen = d + (noise(xz * 2.3) - 0.5) * 0.3 - (0.34 + 3.0 * F.reel.w * F.reel.w) * F.ambient.w;
    float ice = step(0.01, F.ambient.w) * (1.0 - smoothstep(-0.01, 0.01, frozen));
    float fracture = pen(noise(xz * 2.8) - 0.5, 0.8), iceEdge = pen(frozen, 1.2);
    if (ice > 0.0) {
        float crack = fracture * smoothstep(0.45, 0.65, noise(xz * 1.2 + 4.0));
        vec3 sheet = mix(vec3(0.36, 0.43, 0.48), vec3(0.09, 0.14, 0.19), crack * 0.7) * (F.ambient.rgb + F.sunColor.rgb * 0.6 * sun + lamps);
        vec3 drift = vec3(0.62, 0.68, 0.76) * (F.ambient.rgb + F.sunColor.rgb * 0.6 * sun + lamps);       // the wind lays snow on it
        sheet = mix(sheet, drift, smoothstep(0.38, 0.58, noise(xz * 0.33 + 7.0) * 0.7 + noise(xz * vec2(1.1, 0.5)) * 0.3) * smoothstep(0.4, 0.9, F.reel.w) * 0.9);
        c = mix(c, sheet, ice);
        a = mix(a, 0.9, ice);
    }
    c = mix(c, vec3(0.10, 0.17, 0.20), step(0.01, F.ambient.w) * iceEdge * 0.7);

    float known = knowledge(vWorld);
    a = mix(1.0, a, smoothstep(0.47, 0.52, known));
    oColor = vec4(fogOfWar(c, vWorld, known) * a, a);
}
