// Procedural modelling. Everything in the game is sculpted from a few primitives in code,
// the way one would build with clay: tubes, blobs and lathed skins, then a hand-made wobble.
#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace engine {

struct Vertex {
    glm::vec3 pos;
    int8_t normal[4];   // xyz shading normal, w = how much the wind moves it
    int8_t smooth[4];   // xyz averaged normal, w = outline width; at present only people are outlined, so nothing reads it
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
    MeshBuilder& ink(float w) { ink_ = w; return *this; }
    MeshBuilder& transform(const glm::mat4& m) { xf_ = m; return *this; }

    // --- primitives
    void tri(glm::vec3 a, glm::vec3 b, glm::vec3 c);
    void quad(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d) { tri(a, b, c); tri(a, c, d); }
    void tube(const std::vector<glm::vec3>& spine, const std::vector<float>& radii, int sides = 7);
    void blob(glm::vec3 center, glm::vec3 radii, float lump = 0, int rings = 6, int sides = 9, uint32_t seed = 1);
    // Rotational skin around +Y from (radius, height) pairs; `jag` tears the last edge into points.
    void lathe(const std::vector<glm::vec2>& profile, int sides, float jag = 0, uint32_t seed = 1, bool twoSided = false);
    void leaf(glm::vec3 base, glm::vec3 tip, float width);  // flat two-sided blade

    MeshRange finish();  // closes the current mesh and returns where it lives
    const std::vector<Vertex>& vertices() const { return out_; }

private:
    struct Corner { glm::vec3 p; glm::vec3 color; float team, ink; bool flat; int part; };
    void begin() { ++part_; partStart_ = soup_.size(); }
    void end();
    std::vector<Corner> soup_;
    std::vector<float> wind_;
    std::vector<Vertex> out_;
    glm::mat4 xf_{1};
    uint32_t rgb_ = 0xffffff;
    float team_ = 0, windLo_ = 0, windHi_ = 0, ink_ = 1;
    bool flat_ = false;
    int part_ = 0;
    size_t partStart_ = 0;
};

float hash01(uint32_t n);

}  // namespace engine
