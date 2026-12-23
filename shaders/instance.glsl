// Vertex shaders of instanced meshes: model to world, with wind.
vec3 placeVertex() {
    vec4 v = vec4(aPos, 1.0);
    vec3 p = vec3(dot(iRow0, v), dot(iRow1, v), dot(iRow2, v));
    float w = aNormal.w * length(iRow1.xyz);
    float t = F.sunDir.w;
    float gust = sin(t * 1.3 + p.x * 0.35 + p.z * 0.25 + iParams.x) * 0.6 + sin(t * 3.1 + iParams.x * 5.0) * 0.25;
    p.xz += vec2(0.09, -0.05) * gust * w;
    return p;
}
vec3 rotateNormal(vec3 n) {  // correct for non-uniform scale up to length
    vec3 c0 = vec3(iRow0.x, iRow1.x, iRow2.x), c1 = vec3(iRow0.y, iRow1.y, iRow2.y), c2 = vec3(iRow0.z, iRow1.z, iRow2.z);
    return c0 * (n.x / max(dot(c0, c0), 1e-8)) + c1 * (n.y / max(dot(c1, c1), 1e-8)) + c2 * (n.z / max(dot(c2, c2), 1e-8));
}
