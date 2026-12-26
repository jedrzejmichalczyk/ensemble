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
    vec4 lens;       // x tangent of half the angle of view or 0, y eye to focus, z haze per tile, w glow of the haze round the sun; in the game y how hard it storms, z and w the year, see meadow.glsl
    vec4 low;        // grading of shade, w = colour of cold things
    vec4 high;       // grading of light, w = contrast
    vec4 reel;       // x how far the painting has come alive, y bars above and below, z light in the house, w what lies lower has lost the sun
    vec4 lightPos[MAX_LIGHTS];
    vec4 lightCol[MAX_LIGHTS];
} F;

const vec3 INK = vec3(0.085, 0.055, 0.045);

// Which way a surface looks. Between corners that look opposite ways there is a point that looks nowhere, and that would be no number.
vec3 upright(vec3 n) { return dot(n, n) > 1e-6 ? normalize(n) : vec3(0.0, 1.0, 0.0); }
// Position on the picture plane in world units: fixed to the world while the camera pans.
vec2 plane(vec3 p) { return vec2(dot(p, F.right.xyz), dot(p, F.up.xyz)); }
vec3 toEye() { return cross(F.right.xyz, F.up.xyz); }
// Tableaux are seen through a lens, from an eye that stands in the land. The game itself is not.
bool staged() { return F.lens.x > 0.0; }
// How many leaves the winter has taken, in play. Tableaux choose their own.
float bare() { return staged() ? 0.0 : 0.86 * smoothstep(0.35, 0.05, F.lens.z) * (1.0 - smoothstep(0.58, 0.95, F.lens.w)); }
vec3 eyeAt() { return F.focus.xyz + toEye() * F.lens.y; }
// The world pass keeps this in alpha: how near a surface is to the eye, in tiles, counted from the middle of the picture.
// Occlusion and air are worked out from it afterwards. Bare rock wall has neither.
float nearness(vec3 p) { return dot(p - F.focus.xyz, toEye()); }
const float NO_AIR = -500.0;
