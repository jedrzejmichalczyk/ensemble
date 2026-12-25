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

// Who walks behind a tree is still there: a shape rubbed on in the colour of the tribe, as if with chalk.
void main() {
    vec3 n = normalize(vNormal), view = normalize(cross(F.right.xyz, F.up.xyz));
    float edge = 1.0 - abs(dot(n, view)), chalk = noise(gl_FragCoord.xy * 0.9);
    float a = (0.20 + 0.50 * smoothstep(0.35, 0.80, edge)) * (0.70 + 0.45 * chalk) * smoothstep(0.4, 0.8, knowledge(P.origin.xyz)) * 1.25;
    vec3 c = mix(P.dye[6].rgb, vec3(1.0, 0.92, 0.78), 0.30 + 0.25 * edge) * mix(0.55, 0.34, F.sunColor.w);
    oColor = vec4(c * a, a);
    besidesGauze();         // through a tree that has thinned out one sees them as they are
}
