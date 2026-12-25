#version 450
#extension GL_GOOGLE_include_directive : require
#define FRAME_SET 3
#include "common.glsl"
#include "surface.glsl"
#include "cover.glsl"
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(std140, set = 3, binding = 1) uniform Person {
    vec4 dye[8];
    vec4 look, origin, params, face;
} P;
layout(location = 0) out vec4 oColor;   // premultiplied

// Who walks behind a tree is still there: a shape rubbed on in the colour of the tribe, as if with chalk. The strokes lie where they lie on the
// picture, so that the tree is seen between them however many hides somebody wears one over the other.
void main() {
    vec3 n = normalize(vNormal), view = normalize(cross(F.right.xyz, F.up.xyz));
    vec2 at = gl_FragCoord.xy / max(F.screen.y / 1080.0, 1.0);
    float edge = 1.0 - abs(dot(n, view)), chalk = noise(at * 0.9);
    float stroke = smoothstep(0.0, 0.6, sin((at.x + at.y * 0.8) * 1.15 + 1.5 * noise(at * 0.11)) + 1.1 * (chalk - 0.45));
    float a = mix(0.60 * stroke, 0.55 + 0.40 * chalk, smoothstep(0.62, 0.88, edge)) * smoothstep(0.4, 0.8, knowledge(P.origin.xyz));
    vec3 c = mix(P.dye[6].rgb, vec3(1.0, 0.92, 0.78), 0.30 + 0.25 * edge) * mix(0.62, 0.22, F.sunColor.w);
    oColor = vec4(c * a, a);
    besidesGauze();         // through a tree that has thinned out one sees them as they are
}
