#version 450
#extension GL_GOOGLE_include_directive : require
#include "noise.glsl"
#include "matter.glsl"
layout(location = 0) in vec2 vGrain;
layout(location = 1) flat in int vKind;
layout(location = 2) flat in float vBare;
void main() {       // leaves let the sun through between them
    if (vKind < LEAF) return;
    if (vKind == PAINT || vKind == WATER) discard;
    vec2 p = vec2(vGrain.x * 2.0 - 1.0, vGrain.y);
    float edge = vKind == NEEDLE ? twigEdge(p, 0.2) : vKind == SPRAY ? max(sprayEdge(p).x, 0.03 - abs(p.x)) : vKind == GRASS ? 1.0 : leafEdge(p, 0.0);
    if (edge < 0.0 || (vKind == SPRAY && vBare > 0.0 && hash(vec2(sprayEdge(p).y, floor(gl_FragCoord.x * 0.25))) < vBare)) discard;
}
