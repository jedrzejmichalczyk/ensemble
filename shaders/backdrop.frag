#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
// Behind the world: the same cave wall the unexplored parts show, seamlessly.
// center = where the camera looks on the picture plane.
layout(std140, set = 3, binding = 1) uniform Backdrop { vec4 center; } B;
void main() {
    vec2 px = (vUv - 0.5) * F.screen.xy * vec2(1.0, -1.0) / F.right.w;
    oColor = vec4(caveWall(B.center.xy + px), NO_AIR);
}
