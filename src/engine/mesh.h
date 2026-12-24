// Procedural modelling. Everything in the game is sculpted from a few primitives in code,
// the way one would build with clay: tubes, blobs and lathed skins, then a hand-made wobble.
#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace engine {

// What a thing is made of. The shader knows how each of them is grown, split or worn: see matter.glsl.
enum class Matter : uint8_t { Plain, Rock, Bark, Birch, Wood, Hide, Pelt, Bone, Flint, Earth, Reed, Cord, Flesh,
                              Berry, Leaf, Spray /* a twig with a dozen leaves */, Needle, Grass, Petal,
                              Paint };                               // a picture from the glyphs, rubbed or blown onto whatever lies behind      // from here on light comes through

struct Vertex {
    glm::vec3 pos;
    int8_t normal[4];   // xyz shading normal, w = how much the wind moves it
    uint8_t grain[4];   // x round it or across it, y along it (a quarter of a tile is 16; on a leaf 0 the stalk, 255 the tip), z Matter, w how thick it is, half a tile is 255
    uint8_t color[4];   // rgb albedo, a = how much of the tribe's pigment it takes
};
static_assert(sizeof(Vertex) == 24);

struct MeshRange {
    uint32_t first = 0, count = 0;
};

class MeshBuilder {
public:
    // --- brush state, applied to whatever is added next
    MeshBuilder& color(uint32_t rgb) { rgb_ = rgb; return *this; }
    MeshBuilder& team(float t) { team_ = t; return *this; }
    MeshBuilder& wind(float bottom, float top) { windLo_ = bottom; windHi_ = top; return *this; }
    MeshBuilder& flat(bool f) { flat_ = f; return *this; }
    MeshBuilder& ink(float) { return *this; }           // how strong its outline is; nothing but people has one now
    MeshBuilder& of(Matter m) { matter_ = m; return *this; }
    MeshBuilder& glyph(int which) { matter_ = Matter::Paint; thick_ = static_cast<float>(which) / 510; return *this; }
    // Leaves are lit as the crown they make up, not one by one: their normals lean away from `centre` by `how`, and it is darker near it.
    MeshBuilder& around(glm::vec3 centre, float radius, float how) { heart_ = {centre, radius}, round_ = how; return *this; }
    MeshBuilder& transform(const glm::mat4& m) { xf_ = m; return *this; }

    // --- primitives
    void tri(glm::vec3 a, glm::vec3 b, glm::vec3 c);
    void quad(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d) { tri(a, b, c); tri(a, c, d); }
    void tube(const std::vector<glm::vec3>& spine, const std::vector<float>& radii, int sides = 7);
    void bough(const std::vector<glm::vec3>& spine, const std::vector<float>& radii, int sides = 9, int steps = 4);  // the same, bent smoothly through its points
    MeshBuilder& blob(glm::vec3 center, glm::vec3 radii, float lump = 0, int rings = 6, int sides = 9, uint32_t seed = 1);
    // Rotational skin around +Y from (radius, height) pairs; `jag` tears the last edge into points.
    void lathe(const std::vector<glm::vec2>& profile, int sides, float jag = 0, uint32_t seed = 1, bool twoSided = false);
    void leaf(glm::vec3 base, glm::vec3 tip, float width);  // flat two-sided blade
    void blade(glm::vec3 base, glm::vec3 tip, float width, float bend, int steps = 2);      // of grass: narrow, bowing over by `bend`
    void card(glm::vec3 base, glm::vec3 tip, glm::vec3 side, float fold = 0, float bow = 0);     // room for a leaf or a needled twig: the shader cuts out its shape
    void leaflet(glm::vec3 base, glm::vec3 tip, glm::vec3 side);      // the same, flat and cheap
    void corner(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec4 u, glm::vec2 w);              // a triangle whose corners lie at (u.x,u.y) (u.z,u.w) (w.x,w.y) of the grain, 0..1
    void skin(const std::vector<glm::vec3>& points, const std::vector<uint32_t>& triangles, const std::vector<glm::vec3>& colors, const std::vector<float>& team = {});     // something sculpted elsewhere

    MeshRange finish();  // closes the current mesh and returns where it lives
    uint32_t append(const MeshBuilder& other);          // all it has finished; returns how far its ranges have moved
    const std::vector<Vertex>& vertices() const { return out_; }

private:
    struct Corner { glm::vec3 p; glm::vec3 color; float team; bool flat; int part; Matter matter; glm::vec2 at; float thick; glm::vec3 out; };       // out: which way the crown faces here
    void begin() { ++part_; partStart_ = soup_.size(); }
    void put(glm::vec3 p, glm::vec2 at);
    void end();
    std::vector<Corner> soup_;
    std::vector<float> wind_;
    std::vector<Vertex> out_;
    glm::mat4 xf_{1};
    uint32_t rgb_ = 0xffffff;
    float team_ = 0, windLo_ = 0, windHi_ = 0, thick_ = 0;
    Matter matter_ = Matter::Plain;
    glm::vec4 heart_{0};
    float round_ = 0;
    bool flat_ = false;
    int part_ = 0;
    size_t partStart_ = 0;
};

float hash01(uint32_t n);

}  // namespace engine
