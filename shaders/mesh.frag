#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "cover.glsl"
#include "matter.glsl"
#include "spring.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColor;
layout(location = 3) in vec4 vTint;
layout(location = 4) in vec4 vParams;
layout(location = 5) in vec3 vOrigin;
layout(location = 6) in vec3 vOwn;
layout(location = 8) in vec4 vGrain;
layout(location = 9) flat in int vKind;
layout(location = 0) out vec4 oColor;

void main() {
    vec4 dyed = clamp(vColor, 0.0, 2.0);      // see person.frag
    float dye = min(dyed.a, 1.0);
    if (vKind == HIDE || vKind == PELT) dye *= clamp(0.10 + 1.15 * noise3(vOwn * 4.0) + 0.5 * (noise3(vOwn * 17.0) - 0.5), 0.0, 1.0);        // ochre rubbed in by hand, and worn off again
    vec3 n = dot(vNormal, vNormal) > 1e-6 ? normalize(vNormal) : vec3(0.0, 1.0, 0.0), albedo = mix(dyed.rgb, vTint.rgb, dye) * vParams.w;
    vec3 matter = pow(max(albedo, vec3(0.0)), vec3(1.55)) * 0.98;   // weathered: nothing out here is clean or bright
    float px = length(fwidth(vOwn)) * 0.7, odd = hash(floor(vOrigin.xz * 8.0));
    Stuff s = vKind == WATER ? waterOf(vOwn, vGrain, n) : stuffOf(vKind, matter, vOwn, vGrain, n, px, odd);
    if (vKind == SPRAY && vColor.a == 0.0) s.cover *= step(bare(), s.leaf);
    if (vKind == PAINT) {
        int glyph = int(vGrain.w * 255.0 + 0.5);
        float a = textureLod(AT(glyphMap), onSheet(glyph, mix(vec2(0.02), vec2(0.98), vec2(vGrain.x, 1.0 - vGrain.y))), 0.0).r;
        float flakes = noise3(vOwn * 13.0 + odd) * 0.6 + noise3(vOwn * 41.0) * 0.4;
        s.cover = smoothstep(0.25, 0.75, a) * mix(smoothstep(0.20, 0.42, flakes), 1.0, 0.25) * 0.94;
        s.albedo *= 0.75 + 0.6 * flakes;
        if (s.cover < 0.02) discard;
    }
    vec3 carved = embossed(n, vWorld, s.height);
    n = normalize(mix(mix(n, carved, vKind == PLAIN ? 0.0 : 0.85), vec3(0.0, 1.0, 0.0), s.upright));
    thin(vTint.a * s.cover);
    if (vWorld.y > vParams.z) discard;
    vec2 own = plane(vWorld - vOrigin);
    vec3 base = settleSnow(s.albedo, n.y, (vWorld - vOrigin).xz + vWorld.y, vParams.y < 0.0 ? 0.20 : vKind == GRASS ? 0.35 : 0.85);     // where somebody warm lies under it, most of it melts
    float foot = 1.0 - smoothstep(0.0, 0.55, vWorld.y - vOrigin.y);  // things are darker where they meet the earth
    float under = 0.5 * smoothstep(0.1, -0.8, n.y), shaded = max(foot * (vKind == GRASS ? 0.0 : 0.42), under);
    vec3 c = vKind == PLAIN ? shade(base, n, vWorld, own, shaded, 1.0) : shadeMatter(base, n, vWorld, shaded, s.gloss, s.power, s.through);
    if (vKind == WATER) {        // the sky lies on it, as on the lakes
        vec3 eye = toEye(), r = reflect(-eye, n);
        vec3 above = F.ambient.rgb * mix(vec3(1.60, 1.62, 1.66), vec3(0.42, 0.56, 0.78), smoothstep(0.20, 0.80, r.y)) + F.sunColor.rgb * 0.05;
        c = mix(c, above * 1.4, (0.06 + 0.94 * pow(1.0 - clamp(dot(n, eye), 0.0, 1.0), 4.6)) * (1.0 - 0.85 * s.leaf));
    }
    if (vParams.y > 0.0) {      // only flames glow: torn by their own draught, white at the root, red where they give out
        float t = F.sunDir.w, lick = fbm(vec2(own.x * 5.5 + vOrigin.x, own.y * 3.2 - t * 2.6));
        float body = clamp(dot(n, toEye()), 0.0, 1.0), up = clamp(own.y * 1.05, 0.0, 1.3);
        float heat = body * 0.75 + lick * 0.95 - up * 0.62;
        if (heat < 0.30) discard;
        COVER(heat < 0.38 ? 0x1 : heat < 0.46 ? 0x5 : heat < 0.54 ? 0x7 : ~0);
        vec3 flame = mix(vec3(1.5, 0.16, 0.015), vec3(3.4, 1.05, 0.14), smoothstep(0.42, 0.80, heat));
        flame = mix(flame, vec3(5.0, 3.0, 1.0), smoothstep(0.85, 1.25, heat));
        c = mix(c, flame * (0.55 + 0.45 * vParams.y), smoothstep(0.0, 0.4, vParams.y));
    }
    oColor = vec4(fogOfWar(c, vec3(vOrigin.x, vWorld.y, vOrigin.z), 1.0) * smoothstep(0.1, 0.65, knowledge(vOrigin)), nearness(vWorld));
}
