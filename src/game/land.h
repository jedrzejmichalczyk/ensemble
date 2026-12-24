// The land of a tableau: mountains worn by ice, a valley, water, and perhaps the mouth of a cave to look out of.
// Everything here is measured from the eye: x to its right, y straight ahead, in tiles.
#pragma once
#include <vector>
#include "game/scene.h"

namespace game {

struct Land {
    uint32_t seed = 1;
    glm::vec2 eye{100, 100};        // where on the map the eye stands; it looks towards the corner (0, 0)
    float floor = 0.6f;             // how high the ground is there; water lies at 0
    float drop = 0, dropFrom = 12, dropTo = 60;     // the ground falls by this much between those distances
    float roll = 1;                 // how uneven the plain is
    // the mountains
    float range = 420, deep = 420;  // where they begin and how far it is to the full height
    float high = 230, broad = 330;  // how high, and how broad one of them is
    float pass = 0, passWide = 0, passLow = 0.8f;   // a way through: where (aside / ahead), how wide, how much lower
    float dusk = -100;              // what lies lower than this has lost the sun already
    struct Horn { float aside, ahead, high, wide; };
    std::vector<Horn> horns;        // peaks that are meant to stand where they stand
    // water: a river that winds towards the horizon, or a lake
    float river = 0, riverAt = 0, riverRun = 0;     // width, where it passes (aside at no distance), and how it slants (aside per ahead)
    glm::vec4 lake{0};              // aside, ahead, half width, half depth
    // a cave round the eye
    struct Mouth { float left = 0, right = 0, top = 0, ahead = 0; } cave;     // none if top is 0
    struct Path { glm::vec2 from, to; float wide; };
    std::vector<Path> trodden;

    float height(glm::vec2 at) const;               // of the ground
    glm::vec3 place(glm::vec2 at) const;            // that spot in the world, on the ground
    glm::vec2 from(glm::vec2 world) const;          // and back
    static glm::vec3 ahead() { return {-0.70710678f, 0, -0.70710678f}; }
    static glm::vec3 aside() { return {0.70710678f, 0, -0.70710678f}; }
    // The skin of all that, with the light of a sun standing there.
    void build(Stage& out, glm::vec3 sun) const;

private:
    float mountains(glm::vec2 at, int octaves) const;
    float plain(glm::vec2 at) const;
    float solid(glm::vec2 at, int octaves) const;
    void rock(Stage& out) const;
};

}  // namespace game
