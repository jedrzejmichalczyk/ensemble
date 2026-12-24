// Vertex shaders of people: one skin, bent by two bones at every point.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;   // w = outline width
layout(location = 2) in vec4 aColor;    // a = how open to the sky
layout(location = 3) in uvec4 aBone;    // two bones, share of the first, stuff
layout(location = 4) in vec4 aAlong;    // the way hair runs, w = across the lock
layout(location = 5) in vec4 aStrand;   // x from root to tip, y which lock, z how thin the hair grows
layout(std140, set = 1, binding = 1) uniform Person {
    vec4 bone[69];                      // three rows each
    vec4 params;                        // x wind phase, y opacity
} P;

vec3 bend(int b, vec4 v) { return vec3(dot(P.bone[b * 3], v), dot(P.bone[b * 3 + 1], v), dot(P.bone[b * 3 + 2], v)); }
vec3 placeVertex() {
    vec4 v = vec4(aPos, 1.0);
    vec3 p = mix(bend(int(aBone.y), v), bend(int(aBone.x), v), float(aBone.z) / 255.0);
    if (aBone.w == 1u || aBone.w == 2u || aBone.w == 9u) {   // hair and fur stir in the wind
        float t = F.sunDir.w, k = aBone.w == 1u ? smoothstep(0.98, 0.80, aPos.y) : aBone.w == 9u ? 0.30 + 0.5 * smoothstep(0.55, 0.25, aPos.y) : 0.35;
        p.xz += vec2(0.010, -0.006) * k * (sin(t * 1.7 + P.params.x + aPos.y * 9.0 + aPos.x * 14.0) + 0.5 * sin(t * 4.3 + aPos.x * 40.0));
    }
    return p;
}
vec3 turnNormal(vec3 n) { return normalize(mix(bend(int(aBone.y), vec4(n, 0.0)), bend(int(aBone.x), vec4(n, 0.0)), float(aBone.z) / 255.0)); }
