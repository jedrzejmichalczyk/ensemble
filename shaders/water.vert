#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
layout(location = 0) out vec3 vWorld;
void main() {  // one quad over the whole valley at height 0
    vec2 c = vec2(gl_VertexIndex == 1 || gl_VertexIndex == 2 || gl_VertexIndex == 4, gl_VertexIndex == 2 || gl_VertexIndex == 4 || gl_VertexIndex == 5);
    vWorld = vec3(c.x * F.screen.z, 0.0, c.y * F.screen.z);
    gl_Position = F.viewProj * vec4(vWorld, 1.0);
}
