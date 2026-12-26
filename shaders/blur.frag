#version 450
#extension GL_GOOGLE_include_directive : require
#include "pictures.glsl"
PICTURE(0, source);
layout(std140, set = 3, binding = 0) uniform Blur { vec4 step; } B;  // xy = texel step, z = brightness threshold
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 oColor;
void main() {
    const float w[5] = float[](0.227, 0.194, 0.121, 0.054, 0.016);
    vec3 c = vec3(0.0);
    for (int i = -4; i <= 4; ++i) c += clamp(sound3(texture(AT(source), vUv + B.step.xy * float(i)).rgb) - B.step.z, 0.0, 24.0) * w[abs(i)];
    oColor = vec4(c, 1.0);
}
