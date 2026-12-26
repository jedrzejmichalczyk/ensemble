#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec2 vAt;
layout(location = 1) in vec3 vWorld;
layout(location = 2) flat in vec4 vTone;
layout(location = 3) flat in vec3 vNormal;
layout(location = 4) flat in vec3 vAlong;
layout(location = 5) flat in ivec2 vStuff;
layout(std140, set = 3, binding = 1) uniform Person {
    vec4 dye[8];
    vec4 look, origin, params, face;    // see person.frag
} P;
layout(location = 0) out vec4 oColor;   // premultiplied

// A single hair, lit as person.frag lights a lock of them, and besides by what shines through it from behind.
void main() {
    float d = dot(vAt, vAt);
    if (d > 5.3) discard;
    float solid = vTone.a * exp(-0.5 * d) * P.params.y, open = float(vStuff.y) / 255.0, night = F.sunColor.w, close = smoothstep(120.0, 420.0, F.right.w);
    if (solid < 0.004) discard;
    vec3 n = vNormal, view = normalize(cross(F.right.xyz, F.up.xyz)), along = vAlong, sunDir = F.sunDir.xyz, sun = F.sunColor.rgb;
    bool hair = vStuff.x == 1;
    vec3 matter = pow(max(vTone.rgb, vec3(0.0)) * P.dye[hair ? 1 : 2].rgb * mix(0.55, 1.08, open), vec3(1.40)) * P.look.w * mix(hair ? 0.95 : 1.45, 1.0, close);
    matter = settleSnow(matter, n.y, vWorld.xz * 2.0, 0.35);
    float shade_ = shadow(vWorld + n * 0.02), ndl = dot(n, sunDir), facing = abs(dot(n, view));
    float lit = smoothstep(-0.25, 0.85, ndl) * shade_;
    vec3 h = normalize(sunDir + view), lamps = pointLights(vWorld, n);
    float up = dot(along, h), gleam = pow(max(1.0 - up * up, 0.0), 24.0) * smoothstep(-0.3, 0.3, ndl);
    vec3 c = matter * (skyAndEarth(n) * mix(0.35, 1.0, open) * (1.0 + (1.0 - close) * (0.25 + 1.1 * night)) + sun * lit * 1.42 + lamps * 1.1);
    c += matter * sun * shade_ * gleam * (hair ? mix(0.3, 0.9, close) : 0.9);
    // at the edge of a fur there is nothing behind a hair but light
    float edge = pow(1.0 - facing, 2.0), through = edge * (0.35 + 0.65 * smoothstep(0.35, -0.55, dot(view, sunDir)) + 0.5 * smoothstep(-0.05, 0.75, dot(n, normalize(F.up.xyz * 0.75 + F.right.xyz * 0.70 - view * 0.30))));
    c += (F.ambient.rgb * 1.1 + sun * 0.75 + lamps * 0.8) * (matter * 1.9 + (hair ? mix(0.008, 0.035, close) : 0.035)) * through;
    c = fogOfWar(c, vec3(P.origin.x, vWorld.y, P.origin.z), 1.0) * smoothstep(0.1, 0.65, knowledge(P.origin.xyz));
    oColor = vec4(c * solid, solid);
}
