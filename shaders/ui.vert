#version 450
layout(std140, set = 1, binding = 0) uniform Screen { vec4 size; } S;  // xy pixels, z = UI scale, w = time
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aShape;
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;
layout(location = 2) flat out vec4 vShape;
layout(location = 3) out vec2 vPos;
void main() {
    vUv = aUv;
    vColor = aColor;
    vShape = aShape;
    vPos = aPos;
    gl_Position = vec4(aPos / S.size.xy * vec2(2.0, -2.0) + vec2(-1.0, 1.0), 0.0, 1.0);
}
