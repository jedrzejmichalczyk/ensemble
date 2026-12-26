// What a camp is made of: stone, bone, poles, cord, and the skins of animals laid over all of it.
#pragma once
#include <functional>
#include "engine/glyphs.h"
#include "engine/mesh.h"
#include "engine/sculpt.h"

namespace game {
using engine::Matter, engine::MeshBuilder;

struct Stone {
    glm::vec3 at, half;             // where, and how large
    float yaw = 0, tip = 0;
    float round = 0.06f;            // how worn its edges are
    int faces = 9;                  // that broke off it besides the six it began with
    float beds = 0;                 // how far the softer layers have weathered back
    float rough = 0.018f;
    uint32_t color = 0x8a847a, seed = 1;
};
class Rock {                        // the shape of one, to be joined with others or hollowed out
public:
    explicit Rock(const Stone& s);
    float operator()(glm::vec3 p) const;
    const Stone& stone() const { return s_; }
private:
    struct Face { glm::vec3 n; float d; };
    Stone s_;
    std::vector<Face> faces_;
    glm::mat3 back_{1};
};
float lumps(glm::vec3 p, uint32_t seed);        // slow waves out of step with each other, about -1..1

// Whatever `dist` describes, covered with small triangles; `shade` darkens or colours every spot of it.
void carve(MeshBuilder& b, const std::function<float(glm::vec3)>& dist, glm::vec3 lo, glm::vec3 hi, float cell, const std::function<glm::vec3(glm::vec3 p, glm::vec3 n)>& shade = {});
void stone(MeshBuilder& b, const Stone& s, float cell = 0.050f);
void rubble(MeshBuilder& b, glm::vec3 at, glm::vec3 r, uint32_t seed, uint32_t rgb = 0x8a8276);     // a smaller one, picked up somewhere
void biface(MeshBuilder& b, const std::vector<glm::vec3>& ridge, glm::vec3 across, const std::vector<float>& wide, float thick, uint32_t seed);      // knapped on both faces: the point of a spear, the head of an axe
void nodule(MeshBuilder& b, glm::vec3 at, float r, glm::vec3 broken, uint32_t seed);                // flint, broken open

// --- wood, cord and bone
void pole(MeshBuilder& b, glm::vec3 from, glm::vec3 to, float r0, float r1, bool peeled = false, int sides = 7);     // never quite straight
void billet(MeshBuilder& b, glm::vec3 from, glm::vec3 to, float r0, float r1, int sides = 9, uint32_t bark = 0x66543f);     // a log cut to length, showing its rings
void cord(MeshBuilder& b, const std::vector<glm::vec3>& along, float r, uint32_t rgb = 0x4a3626);
void lashing(MeshBuilder& b, glm::vec3 at, glm::vec3 axis, float r);        // cord wound round a joint
void longBone(MeshBuilder& b, glm::vec3 from, glm::vec3 to, float r, uint32_t rgb = 0xcfc3a4);
void tusk(MeshBuilder& b, const std::vector<glm::vec3>& along, float r);
void antler(MeshBuilder& b, const glm::mat4& where, float side, float size);
void leaves(MeshBuilder& b, glm::vec3 at, glm::vec3 r, int n, float size, const uint32_t* tones, uint32_t count, uint32_t seed, float hang = 0.4f);     // on their twigs, filling a ball of air: growth.cpp
void jaw(MeshBuilder& b, const glm::mat4& where, uint32_t rgb = 0xc9bc9c);     // of a mammoth, chin at the origin, 0.4 tall, opening along +Y
enum class Head { Reindeer, Bear, Mammoth, Horse };
void skull(MeshBuilder& b, Head whose, const glm::mat4& where);             // looks along +Z

// --- hides. A chart says where each spot of a flat skin comes to lie; crossing its x with its y looks outwards.
using Chart = std::function<glm::vec3(glm::vec2)>;
glm::vec3 outward(const Chart& c, glm::vec2 p);
struct Pelt {
    glm::vec2 at, half;
    float turn = 0, lift = 0.02f;   // how far it stands off what it covers: later ones lie on earlier ones
    uint32_t color = 0x8a7052, seed = 1;
    float dye = 0;                  // of the tribe's pigment
    bool fur = false;               // hair side out
    int cells = 7;
};
void pelt(MeshBuilder& b, const Chart& c, const Pelt& p);
void sheet(MeshBuilder& b, int nu, int nv, const std::function<glm::vec3(float, float)>& at, const std::function<glm::vec4(float, float)>& look, float thick);   // look: colour, and dye
void sewn(MeshBuilder& b, const Chart& c, glm::vec2 from, glm::vec2 to, float lift, float every = 0.07f);
void painted(MeshBuilder& b, const Chart& c, glm::vec2 at, float size, int glyph, float turn = 0, float lift = 0.03f);     // in the colour of the tribe
Chart facing(glm::vec3 at, glm::vec3 n);                                    // a flat spot
Chart lying(glm::vec3 at, float yaw = 0);                                   // on the ground
Chart against(const Chart& flat, glm::vec3 way, const std::function<float(glm::vec3)>& dist);    // pressed that way until it touches
uint32_t hideTone(uint32_t seed);
uint32_t furTone(uint32_t seed);

}  // namespace game
