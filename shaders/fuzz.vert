#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
#include "person.glsl"
layout(location = 0) out vec2 vAt;                      // in standard deviations from the middle
layout(location = 1) out vec3 vWorld;
layout(location = 2) flat out vec4 vTone;               // colour; how solid
layout(location = 3) flat out vec3 vNormal;
layout(location = 4) flat out vec3 vAlong;
layout(location = 5) flat out ivec2 vStuff;             // and how open to the sky, of 255

// One hair as a Gaussian: a long thin ellipsoid. Its shadow on the picture is an ellipse, and what the eye blurs is added to that, so
// however small it gets it never flickers: it only grows faint. See fuzz.h.
void main() {
    float len = aNormal.w * 0.060, thick = aStrand.x * 0.0080, share = clamp(F.right.w * 0.0031, 0.07, 1.0), blur = 0.42 / F.right.w;
    vec3 mid = placeVertex(), way = follow(vec4(aAlong.xyz, 0.0));
    float scale = length(way), l = len * scale, w = thick * scale;
    way /= max(scale, 1e-5);
    float t = F.sunDir.w;
    way = normalize(way + (F.right.xyz * sin(t * 2.3 + mid.x * 5.0 + aAlong.w * 2.0) + F.up.xyz * 0.5 * sin(t * 3.1 + mid.z * 6.0 + aAlong.w * 3.0)) * 0.10);      // a breath of wind
    vec2 seen = vec2(dot(way, F.right.xyz), dot(way, F.up.xyz));
    float flat_ = length(seen);
    vec2 u = flat_ > 1e-3 ? seen / flat_ : vec2(1.0, 0.0);
    float longest = w * w + (l * l - w * w) * flat_ * flat_, a = sqrt(longest + blur * blur), b = sqrt(w * w + blur * blur);
    float solid = aStrand.z * sqrt(longest) * w / (a * b) / share;          // the same paint, spread wider, and that of the hairs which are left out
    vec2 corner = vec2(gl_VertexIndex == 1 || gl_VertexIndex >= 4 ? 1.0 : -1.0, gl_VertexIndex == 2 || gl_VertexIndex == 3 || gl_VertexIndex == 5 ? 1.0 : -1.0) * 2.3;
    vAt = corner;
    vec2 off = u * corner.x * a + vec2(-u.y, u.x) * corner.y * b;
    vWorld = mid + F.right.xyz * off.x + F.up.xyz * off.y;
    vTone = vec4(aColor.rgb, min(solid, 0.85));
    vNormal = turnNormal(aNormal.xyz);
    vAlong = way;
    vStuff = ivec2(int(aBone.w), int(aColor.a * 255.0));
    gl_Position = F.viewProj * vec4(vWorld, 1.0);
}
