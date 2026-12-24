#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(set = 2, binding = 3) uniform sampler2D heightMap;   // r = ground height at tile corners, (N+1)^2 texels
layout(location = 0) in vec3 vWorld;
layout(location = 0) out vec4 oColor;                       // premultiplied

// Coverage of a pen line of roughly `width` pixels where f crosses zero.
float pen(float f, float width, float slope) { return 1.0 - smoothstep(width * 0.5, width * 0.5 + 1.0, abs(f) / max(slope, 1e-5)); }
float pen(float f, float width) { return pen(f, width, fwidth(f)); }

void main() {
    vec2 xz = vWorld.xz, pl = plane(vWorld);
    vec2 uv = (xz + 0.5) / (F.screen.z + 1.0);
    float depth = -texture(heightMap, uv).r;
    if (depth < 0.0) discard;
    float t = F.sunDir.w, px = 1.0 / F.right.w;
    float d = depth + (noise(xz * 1.1) - 0.5) * 0.16 + (noise(xz * 3.7 + t * 0.07) - 0.5) * 0.05;

    vec3 c = mix(vec3(0.115, 0.165, 0.160), vec3(0.060, 0.110, 0.125), smoothstep(0.10, 0.42, d));
    c = mix(c, vec3(0.022, 0.050, 0.070), smoothstep(0.40, 0.95, d));
    c *= 0.75;
    float a = mix(0.45, 0.93, smoothstep(0.0, 0.7, depth));

    // the sky lies on it, broken by the wind
    vec3 wa = noised(mat2(0.80, 0.60, -0.60, 0.80) * vec2(pl.x * 1.1 + t * 0.10, pl.y * 2.6 - t * 0.16) + noise(pl * 0.7) * 1.5);
    vec3 wb = noised(mat2(0.70, -0.71, 0.71, 0.70) * vec2(pl.x * 3.1 - t * 0.14, pl.y * 6.2 + t * 0.30) + noise(pl * 1.9) * 1.2);
    float swell = wa.z * 0.5 + wb.z * 0.5;
    c += mix(vec3(0.020, 0.030, 0.040), vec3(0.095, 0.120, 0.140), smoothstep(-0.5, 0.9, swell)) * smoothstep(0.05, 0.5, depth);

    // ripples drawn along the shore, creeping in
    float u = d * 6.5 + t * 0.22 + noise(xz * 1.4) * 0.7;
    float ripple = pen(fract(u) - 0.5, 1.2, fwidth(u)) * smoothstep(0.42, 0.62, noise(xz * 2.1 + vec2(t * 0.09, floor(u) * 5.0)))
                   * smoothstep(0.75, 0.2, depth);
    // and little wind strokes out on open water
    vec2 cell = vec2(1.5, 0.8), slide = pl + vec2(t * 0.12, 0.0), id = floor(slide / cell);
    vec2 q = slide - (id + 0.3 + hash2(id) * 0.4) * cell;
    float life = sin(t * (0.6 + hash(id + 5.0)) + hash(id + 2.0) * 6.28);
    float arc = abs(q.y - 0.05 + q.x * q.x * 1.3);
    float wavelet = (1.0 - smoothstep(px * 0.4, px * 1.4, arc)) * step(abs(q.x), 0.24 * life) * smoothstep(0.3, 0.6, depth);
    float lines = max(ripple, wavelet * 0.7);
    c = mix(c, vec3(0.30, 0.36, 0.36), lines * 0.22);
    a = mix(a, 0.9, lines * 0.2);

    // foam scallops lapping at the edge, inked on the outside
    float lap = 0.012 * sin(t * 1.6 + noise(xz * 0.7) * 9.0);
    float bulge = abs(noise(xz * 4.6 + vec2(t * 0.13, -t * 0.09)) - 0.5) * 0.2;
    float edge = depth - 0.035 - lap - bulge * 0.8;
    float foam = 1.0 - smoothstep(-fwidth(edge), fwidth(edge), edge);
    c = mix(c, vec3(0.50, 0.53, 0.51), foam * (0.35 + 0.3 * noise(xz * 12.0)));
    a = mix(a, 0.6, foam);
    float inked = pen(edge - 0.008, 1.0);
    c = mix(c, vec3(0.05, 0.13, 0.15), inked * 0.2);
    a = mix(a, 0.85, inked * 0.2);

    vec3 lamps = pointLights(vWorld, vec3(0, 1, 0));
    float sun = shadow(vWorld) * (1.0 - 0.6 * clouds(vWorld));
    c *= F.ambient.rgb + F.sunColor.rgb * 0.7 * sun + lamps;

    // the sun itself, thrown back by the swell
    vec3 facing = normalize(vec3(wa.y * 0.10 + wb.y * 0.16, 1.0, wa.z * 0.10 + wb.z * 0.16));
    float glint = pow(max(dot(reflect(-F.sunDir.xyz, facing), toEye()), 0.0), 70.0) * sun * smoothstep(0.03, 0.3, depth);
    c += F.sunColor.rgb * glint * 0.55;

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

    // a crust of ice creeps out from the banks
    float frozen = d + (noise(xz * 2.3) - 0.5) * 0.3 - 0.34 * F.ambient.w;
    float ice = step(0.01, F.ambient.w) * (1.0 - smoothstep(-0.01, 0.01, frozen));
    float fracture = pen(noise(xz * 2.8) - 0.5, 0.8), iceEdge = pen(frozen, 1.2);
    if (ice > 0.0) {
        float crack = fracture * smoothstep(0.45, 0.65, noise(xz * 1.2 + 4.0));
        vec3 sheet = mix(vec3(0.36, 0.43, 0.48), vec3(0.09, 0.14, 0.19), crack * 0.7) * (F.ambient.rgb + F.sunColor.rgb * 0.6 * sun + lamps);
        c = mix(c, sheet, ice);
        a = mix(a, 0.9, ice);
    }
    c = mix(c, vec3(0.10, 0.17, 0.20), step(0.01, F.ambient.w) * iceEdge * 0.7);

    float known = knowledge(vWorld);
    a = mix(1.0, a, smoothstep(0.47, 0.52, known));
    oColor = vec4(fogOfWar(c, vWorld, known) * a, a);
}
