// Shared by every world shader. The Frame block mirrors src/game/frame.h.
// Define FRAME_SET before including: 1 in vertex shaders, 3 in fragment shaders (SDL_GPU convention).
#include "noise.glsl"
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
    vec4 focus;      // xyz middle of the picture, w = mist, below 0 none at all
    vec4 air;        // rgb skylight in the mist, w = its level
    vec4 lightPos[MAX_LIGHTS];
    vec4 lightCol[MAX_LIGHTS];
} F;

const vec3 INK = vec3(0.085, 0.055, 0.045);

// Position on the picture plane in world units: fixed to the world while the camera pans.
vec2 plane(vec3 p) { return vec2(dot(p, F.right.xyz), dot(p, F.up.xyz)); }
vec3 toEye() { return cross(F.right.xyz, F.up.xyz); }
// The world pass keeps this in alpha: how near a surface is to the eye, in tiles, counted from the middle of the picture.
// Occlusion and air are worked out from it afterwards. Bare rock wall has neither.
float nearness(vec3 p) { return dot(p - F.focus.xyz, toEye()); }
const float NO_AIR = -500.0;
