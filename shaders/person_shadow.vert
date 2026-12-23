#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 1
#include "common.glsl"
#include "person.glsl"
void main() { gl_Position = F.shadowProj * vec4(placeVertex(), 1.0); }
