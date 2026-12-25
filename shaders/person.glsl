// Vertex shaders of people: one skin, bent by up to three bones at every point and lifted by the muscle under it.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal;   // w = outline width
layout(location = 2) in vec4 aColor;    // a = how open to the sky
layout(location = 3) in uvec4 aBone;    // two bones, share of the first, stuff
layout(location = 4) in vec4 aAlong;    // the way hair runs, w = across the lock
layout(location = 5) in vec4 aStrand;   // x from root to tip, y which lock, z how thin the hair grows
layout(location = 6) in uvec4 aFlesh;   // which muscle lies under it, how far that lifts the skin; a third bone, and its share
layout(std140, set = 1, binding = 1) uniform Person {
    vec4 bone[123];                     // three rows each: see Bone in skeleton.h
    vec4 flex[7];                       // how thick each muscle stands, about -1..1
    vec4 params;                        // x wind phase, y opacity
} P;

vec3 bend(int b, vec4 v) { return vec3(dot(P.bone[b * 3], v), dot(P.bone[b * 3 + 1], v), dot(P.bone[b * 3 + 2], v)); }
vec3 follow(vec4 v) {                   // bent by three bones
    float a = float(aBone.z) / 255.0, c = float(aFlesh.w) / 255.0;
    vec3 p = bend(int(aBone.x), v) * a + bend(int(aBone.y), v) * (1.0 - a - c);
    return c > 0.0 ? p + bend(int(aFlesh.z), v) * c : p;
}
vec3 placeVertex() {
    vec3 at = aPos;
    if (aFlesh.y > 0u) at += aNormal.xyz * (P.flex[aFlesh.x >> 2u][aFlesh.x & 3u] * float(aFlesh.y) / 255.0 * 0.02);     // a muscle grows thick as it grows short
    vec3 p = follow(vec4(at, 1.0));
    if (aBone.w == 1u || aBone.w == 2u || aBone.w == 9u) {   // hair and fur stir in the wind
        float t = F.sunDir.w, k = aBone.w == 1u ? smoothstep(0.98, 0.80, aPos.y) : aBone.w == 9u ? 0.30 + 0.5 * smoothstep(0.55, 0.25, aPos.y) : 0.35;
        p.xz += vec2(0.010, -0.006) * k * (sin(t * 1.7 + P.params.x + aPos.y * 9.0 + aPos.x * 14.0) + 0.5 * sin(t * 4.3 + aPos.x * 40.0));
    }
    return p;
}
vec3 turnNormal(vec3 n) { return normalize(follow(vec4(n, 0.0))); }
