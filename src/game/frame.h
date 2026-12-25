// What the CPU and the shaders agree on. Mirrors shaders/common.glsl; keep both in step.
#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "engine/mesh.h"

namespace game {

constexpr int kMaxLights = 16;

struct FrameUniforms {              // std140
    glm::mat4 viewProj;
    glm::mat4 shadowProj;
    glm::vec4 sunDir;               // xyz towards the sun or moon, w = seconds since start
    glm::vec4 sunColor;             // rgb, w = night 0..1
    glm::vec4 ambient;              // rgb, w = snow cover 0..1
    glm::vec4 right;                // xyz camera right, w = pixels per world unit
    glm::vec4 up;                   // xyz camera up, w = "boil" frame (integer, ~5 per second)
    glm::vec4 screen;               // width, height, map size in tiles, number of lights
    glm::vec4 focus;                // xyz the point in the middle of the picture, w = how thick the mist is, below 0 no air at all
    glm::vec4 air;                  // rgb what the mist scatters of the sky, w = the level it lies on
    glm::vec4 lens;                 // x tangent of half the angle of view, 0 for the camera of the game; y from the eye to the focus; z haze per tile; w glow of the haze round the sun. In the game itself, with x = 0: y how hard it storms, z how green the year is, w how far autumn has got
    glm::vec4 low;                  // grading: rgb what shade is tinted with, w = how much colour cold things keep
    glm::vec4 high;                 // ... rgb the same for light, w = contrast
    glm::vec4 reel;                 // tableaux: x how far the painting on the rock has come alive (1 = wholly), y black bars above and below (share of the height), z light in the house, w what lies lower than this has lost the sun already
    glm::vec4 lightPos[kMaxLights]; // xyz, w = radius
    glm::vec4 lightCol[kMaxLights]; // rgb (already flickering)
};

struct SkyUniforms {                // std140, mirrors shaders/sky.glsl. Only for tableaux: the game itself never sees the sky
    glm::vec4 zenith, middle;       // rgb
    glm::vec4 horizon;              // rgb, w = how high the middle colour stands, as a sine
    glm::vec4 sun;                  // xyz towards it, w = the cosine of its radius; above 1 for none
    glm::vec4 glow;                 // rgb of the sky round it, w = how narrow
    glm::vec4 cloud;                // rgb of their lit side, w = how much of the sky they take
    glm::vec4 night;                // x stars, y northern lights, z streaks in the clouds, w = snow and grass blowing over the ground
    glm::vec4 land;                 // x where the snow of the mountains begins, y forest at their feet, z snow on the plain, w autumn
    glm::vec4 grass;                // rgb of the plain, w = how wet the ground is
};

struct StageVertex {                // the ground of a tableau
    glm::vec3 pos, normal;
    float lit;                      // 0..1 sun that reaches it past the mountains; below 0 it is water
};

struct Instance {                   // one drawn copy of a mesh
    glm::vec4 row0, row1, row2;     // world = (dot(row0, p), dot(row1, p), dot(row2, p))
    glm::vec4 tint;                 // rgb tribe pigment (used where vertex alpha > 0), a = opacity (dithered)
    glm::vec4 params;               // x wind phase, y glow 0..1, z hide everything above this world height, w brightness
};

struct Particle {                   // camera-facing ink shape, or a decal lying on the ground
    glm::vec3 pos;
    float size;                     // half width in tiles
    glm::vec4 color;                // straight alpha
    float shape;                    // see Shape
    float rotation;
    float seed;                     // 0..1, varies the hand-drawn wobble
    float flat;                     // 1 = lies on the ground; below 0: drawn out that many times longer, along its rotation
};
enum Shape { Puff = 0, Leaf, Chip, Spark, Ripple, Drop, Ring, Shadow, Flame, Skull, Heart, Snow, Blaze /* a whole fire, for tableaux */, Point /* of an arrow, along its rotation */ };

inline Instance instance(const glm::mat4& m, glm::vec4 tint = {1, 1, 1, 1}, glm::vec4 params = {0, 0, 1e6f, 1}) {
    const glm::mat4 t = glm::transpose(m);
    return {t[0], t[1], t[2], tint, params};
}

}  // namespace game
