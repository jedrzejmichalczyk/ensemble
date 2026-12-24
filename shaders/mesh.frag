#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec4 vColor;
layout(location = 3) in vec4 vTint;
layout(location = 4) in vec4 vParams;
layout(location = 5) in vec3 vOrigin;
layout(location = 0) out vec4 oColor;

void main() {
    if (vTint.a < 0.995) {  // thin a thing by covering only some of a pixel's four samples
        int some = int(vTint.a * 4.0 + hash(floor(gl_FragCoord.xy)));
        if (some == 0) discard;
        gl_SampleMask[0] = (((1 << some) - 1) * 17) >> (int(gl_FragCoord.x + gl_FragCoord.y * 2.0) & 3);
    } else gl_SampleMask[0] = ~0;
    if (vWorld.y > vParams.z) discard;
    vec3 albedo = mix(vColor.rgb, vTint.rgb, vColor.a) * vParams.w;
    vec3 matter = pow(albedo, vec3(1.55)) * 0.98;   // weathered: nothing out here is clean or bright
    vec3 n = normalize(vNormal);
    vec2 own = plane(vWorld - vOrigin);
    vec3 base = settleSnow(matter, n.y, (vWorld - vOrigin).xz + vWorld.y, 0.85);
    float foot = 1.0 - smoothstep(0.0, 0.55, vWorld.y - vOrigin.y);  // things are darker where they meet the earth
    float under = 0.5 * smoothstep(0.1, -0.8, n.y);
    vec3 c = shade(base, n, vWorld, own, max(foot * 0.42, under), 1.0);
    if (vParams.y > 0.0) {      // only flames glow: torn by their own draught, white at the root, red where they give out
        float t = F.sunDir.w, lick = fbm(vec2(own.x * 5.5 + vOrigin.x, own.y * 3.2 - t * 2.6));
        float body = clamp(dot(n, toEye()), 0.0, 1.0), up = clamp(own.y * 1.05, 0.0, 1.3);
        float heat = body * 0.75 + lick * 0.95 - up * 0.62;
        if (heat < 0.30) discard;
        gl_SampleMask[0] = heat < 0.38 ? 0x1 : heat < 0.46 ? 0x5 : heat < 0.54 ? 0x7 : ~0;
        vec3 flame = mix(vec3(1.5, 0.16, 0.015), vec3(3.4, 1.05, 0.14), smoothstep(0.42, 0.80, heat));
        flame = mix(flame, vec3(5.0, 3.0, 1.0), smoothstep(0.85, 1.25, heat));
        c = mix(c, flame * (0.55 + 0.45 * vParams.y), smoothstep(0.0, 0.4, vParams.y));
    }
    oColor = vec4(fogOfWar(c, vec3(vOrigin.x, vWorld.y, vOrigin.z), 1.0) * smoothstep(0.1, 0.65, knowledge(vOrigin)), nearness(vWorld));
}
