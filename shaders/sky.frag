#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "sky.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
    vec2 px = (vUv - 0.5) * vec2(2.0, -2.0) * F.lens.x * vec2(F.screen.x / F.screen.y, 1.0);
    oColor = vec4(sky(normalize(F.right.xyz * px.x + F.up.xyz * px.y - toEye()), true), -20000.0);
}
