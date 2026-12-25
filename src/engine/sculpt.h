// Sculpting for living bodies. Masses of clay are melted into each other and cut away (a signed distance
// field), then covered with one continuous skin that knows which bones move it and how deep its creases are.
#pragma once
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <vector>

namespace engine {

struct SkinVertex {
    glm::vec3 pos;
    int8_t normal[4];   // w = outline width
    uint8_t color[4];   // a = open to the sky: 0 deep in a crease, 1 out in the open
    uint8_t bone[4];    // two bones, the share of the first (0..255), and what it is made of
    int8_t along[4];    // the way hair runs here (nothing where there is none); w = across the lock, -1 to 1
    uint8_t strand[4];  // of a lock: from root to tip, which one it is; how thin the hair grows here; free
    uint8_t flesh[4];   // which muscle lies under it, and how far that lifts the skin; a third bone, and its share
};
static_assert(sizeof(SkinVertex) == 36);

struct Skin {
    std::vector<SkinVertex> v;
    std::vector<uint32_t> i;
};

struct Paint {                  // what one spot of a skin is like
    glm::vec3 color{1};
    int bone[2] = {0, 0};
    float share = 1;            // of the first bone
    int stuff = 0;
    float ink = 1;
    glm::vec3 comb{0};          // the way its hair lies, if it has any
    float bald = 0;             // how thin that hair grows here: at the hairline single ones stand on the skin
};

class Clay {
public:
    // --- how the next mass is applied. Paired bones are numbered right, left; mirrored masses are given for the left (+x).
    Clay& bone(int b) { bone_ = b; return *this; }
    Clay& melt(float k) { melt_ = k; return *this; }
    Clay& color(glm::vec3 c) { color_ = c; return *this; }
    Clay& pairedFrom(int b) { paired_ = b; return *this; }
    Clay& supple(float k) { supple_ = k; return *this; }                     // how far a joint is felt in the skin around it

    void ball(glm::vec3 c, glm::vec3 r, glm::vec3 turn = {0, 0, 0});        // turn: angles about x, y, z
    void limb(glm::vec3 a, glm::vec3 b, float ra, float rb);
    void cutBall(glm::vec3 c, glm::vec3 r, glm::vec3 turn = {0, 0, 0});
    void cutLimb(glm::vec3 a, glm::vec3 b, float ra, float rb);
    void both(const std::function<void()>& left);                           // the left side as given, and its mirror image

    float dist(glm::vec3 p) const;
    void touch(glm::vec3 p, Paint& out) const;                              // colour and bones from the nearest masses
    Clay near(glm::vec3 c, float radius) const;                             // only the masses that matter within a sphere

private:
    struct Mass {
        glm::vec3 a, b;             // ends of a limb; centre and radii of a ball
        glm::vec3 per{0};           // worked out beforehand: one over the radii, or what takes a point to its share of the limb
        float ra = 0, rb = 0, melt = 0;
        glm::mat3 turn{1};
        glm::vec3 color{1};
        int bone = 0;
        bool isBall = false, cut = false;
        float dist(glm::vec3 p) const;
    };
    void add(Mass m);
    std::vector<Mass> all_;
    int bone_ = 0, paired_ = 1 << 20;
    float melt_ = 0.02f, supple_ = 0.013f;
    glm::vec3 color_{1};
    bool mirror_ = false;
};

// One spot of a skin that is laid by hand. `open` is how much of the sky it sees.
SkinVertex pack(glm::vec3 p, glm::vec3 n, const Paint& a, float open);

// Covers clay with skin. `shape` turns the distance to the clay into another surface, e.g. a garment lying on it;
// `paint` has the last word on every vertex.
using Shape = std::function<float(glm::vec3 p, float clay)>;
using Painter = std::function<void(glm::vec3 p, glm::vec3 n, Paint&)>;
void cover(Skin& out, const Clay& clay, glm::vec3 lo, glm::vec3 hi, float cell, const Shape& shape = {}, const Painter& paint = {});

// A lock of hair, a clump of fur, a feather, a tooth: tapers along a curve. `lie` flattens it against that normal.
struct Lock {
    std::vector<glm::vec3> spine;
    float width = 0.01f, thick = 0.6f;
    glm::vec3 lie{0, 0, 1};
    glm::vec3 root{1}, tip{1};
    float blunt = 0;                // 0 a point, 1 no taper
    int sides = 5;
    uint32_t which = 0;             // tells one lock from the next; 0: by where it grows
    std::vector<float> widths;      // a horn or a tusk: as thick as this at every point, smooth and evenly coloured
};
void addLock(Skin& out, const Lock& l, const Painter& paint, float soft = 0);     // soft: shaded like what it lies on

struct Spot { glm::vec3 p, n; SkinVertex v; };
std::vector<Spot> scatter(const Skin& s, size_t firstIndex, size_t count, uint32_t seed);    // evenly over the area

}  // namespace engine
