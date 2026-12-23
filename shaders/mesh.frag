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
    if (vWorld.y > vParams.z || hash(floor(gl_FragCoord.xy)) >= vTint.a) discard;
    vec3 albedo = mix(vColor.rgb, vTint.rgb, vColor.a) * vParams.w;
    vec3 n = normalize(vNormal);
    vec2 own = plane(vWorld - vOrigin);
    vec3 base = settleSnow(albedo, n.y, (vWorld - vOrigin).xz + vWorld.y, 0.85);
    vec3 c = shade(base, n, vWorld, own, 0.0);
    c = mix(c, albedo * 2.2, vParams.y);
    oColor = vec4(fogOfWar(c, vWorld), 1.0);
}
