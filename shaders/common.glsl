// Shared by every world shader. The Frame block mirrors src/game/frame.h.
// Define FRAME_SET before including: 1 in vertex shaders, 3 in fragment shaders (SDL_GPU convention).
const int MAX_LIGHTS = 16;
layout(std140, set = FRAME_SET, binding = 0) uniform Frame {
    mat4 viewProj;
    mat4 shadowProj;
    vec4 sunDir;     // xyz to the light, w = time
    vec4 sunColor;   // w = night
    vec4 ambient;    // w = snow
    vec4 right;      // w = pixels per unit
    vec4 up;         // w = boil frame
    vec4 screen;     // w, h, map size, light count
    vec4 lightPos[MAX_LIGHTS];
    vec4 lightCol[MAX_LIGHTS];
} F;

const vec3 INK = vec3(0.085, 0.055, 0.045);

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 71.7)); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { s += a * noise(p); p = p * 2.03 + 17.1; a *= 0.5; }
    return s / 0.9375;
}
// Position on the picture plane in world units: fixed to the world while the camera pans.
vec2 plane(vec3 p) { return vec2(dot(p, F.right.xyz), dot(p, F.up.xyz)); }
