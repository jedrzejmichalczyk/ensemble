#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "cover.glsl"
#include "matter.glsl"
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
    vec3 n = normalize(vNormal), albedo = mix(vColor.rgb, vTint.rgb, vColor.a) * vParams.w;
    vec3 matter = pow(albedo, vec3(1.55)) * 0.98;   // weathered: nothing out here is clean or bright
    float px = length(fwidth(vOwn)) * 0.7, odd = hash(floor(vOrigin.xz * 8.0));
    Stuff s = stuffOf(vKind, matter, vOwn, vGrain, n, px, odd);
    vec3 carved = embossed(n, vWorld, s.height);
    n = normalize(mix(mix(n, carved, vKind == PLAIN ? 0.0 : 0.85), vec3(0.0, 1.0, 0.0), s.upright));
    thin(vTint.a * s.cover);
    if (vWorld.y > vParams.z) discard;
    vec2 own = plane(vWorld - vOrigin);
    vec3 base = settleSnow(s.albedo, n.y, (vWorld - vOrigin).xz + vWorld.y, vKind == GRASS ? 0.35 : 0.85);
    float foot = 1.0 - smoothstep(0.0, 0.55, vWorld.y - vOrigin.y);  // things are darker where they meet the earth
    float under = 0.5 * smoothstep(0.1, -0.8, n.y), shaded = max(foot * (vKind == GRASS ? 0.0 : 0.42), under);
    vec3 c = vKind == PLAIN ? shade(base, n, vWorld, own, shaded, 1.0) : shadeMatter(base, n, vWorld, shaded, s.gloss, s.power, s.through);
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
