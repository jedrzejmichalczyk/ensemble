// Animals and their carcasses, drawn after the painted beasts of Lascaux and Chauvet:
// heavy shoulders, tapering hindquarters, small legs under mighty bodies.
#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kTau = glm::two_pi<float>(), kPi = glm::pi<float>();
constexpr uint32_t kCharcoal = 0x241a15, kBone = 0xd6c49c, kTooth = 0xe8dcc0;

// --- sculpting --------------------------------------------------------------------------------

struct Ring3 {
    float z, y, rx, ry;
};

struct Coat {
    uint32_t back, flank, belly;
};

uint32_t shadeRgb(uint32_t c, float k) {
    auto f = [&](int s) { return static_cast<uint32_t>(std::min(255.0f, static_cast<float>((c >> s) & 255) * k)) << s; };
    return f(16) | f(8) | f(0);
}

// A point on the hide between two rings; angle 0 is the right flank, pi/2 the spine.
vec3 hide(const std::vector<Ring3>& r, float z, float a, float swell = 1) {
    size_t i = 0;
    while (i + 2 < r.size() && z > r[i + 1].z) ++i;
    const float t = glm::clamp((z - r[i].z) / (r[i + 1].z - r[i].z), 0.0f, 1.0f);
    return {std::cos(a) * glm::mix(r[i].rx, r[i + 1].rx, t) * swell,
            glm::mix(r[i].y, r[i + 1].y, t) + std::sin(a) * glm::mix(r[i].ry, r[i + 1].ry, t) * swell, z};
}

// A trunk of rings painted in three washes of pigment: dark along the back, pale underneath,
// with ragged borders as if dabbed on with a pad of moss.
void loft(engine::MeshBuilder& b, const std::vector<Ring3>& r, Coat coat, uint32_t seed, int sides = 12) {
    auto at = [&](size_t i, int s) {
        const float a = kTau * static_cast<float>(s % sides) / static_cast<float>(sides);
        return vec3(std::cos(a) * r[i].rx, r[i].y + std::sin(a) * r[i].ry, r[i].z);
    };
    for (size_t i = 0; i + 1 < r.size(); ++i)
        for (int s = 0; s < sides; ++s) {
            const uint32_t h = seed * 193u + static_cast<uint32_t>(i) * 37u + static_cast<uint32_t>(s);
            const float height = std::sin(kTau * (static_cast<float>(s) + 0.5f) / static_cast<float>(sides)) +
                                 (engine::hash01(h) - 0.5f) * 0.45f;
            const uint32_t c = height > 0.72f ? coat.back : height < -0.55f ? coat.belly : coat.flank;
            b.color(shadeRgb(c, 0.93f + 0.14f * engine::hash01(h + 11)));
            b.quad(at(i, s), at(i, s + 1), at(i + 1, s + 1), at(i + 1, s));
        }
}

// Charcoal lines drawn along the hide, the way a painter marks shoulder, haunch and ribs.
void stroke(engine::MeshBuilder& b, const std::vector<Ring3>& r, float z0, float a0, float z1, float a1, float bow, float width) {
    for (float side : {0.0f, 1.0f}) {
        std::vector<vec3> spine;
        for (int i = 0; i <= 4; ++i) {
            const float t = static_cast<float>(i) / 4;
            const float a = glm::mix(a0, a1, t);
            spine.push_back(hide(r, glm::mix(z0, z1, t) + bow * std::sin(t * kPi), side > 0 ? kPi - a : a, 1.01f));
        }
        b.color(kCharcoal).ink(0).tube(spine, {width * 0.3f, width, width * 1.1f, width * 0.8f, width * 0.15f}, 4);
    }
    b.ink(1);
}

void tuft(engine::MeshBuilder& b, vec3 base, vec3 tip, float width, uint32_t color) {
    b.color(color).ink(0.45f).flat(true).leaf(base, tip, width);
    b.ink(1).flat(false);
}

// A fringe of hair along both flanks between z0 and z1, hanging at angle a.
void fringe(engine::MeshBuilder& b, const std::vector<Ring3>& r, float z0, float z1, int n, float a, vec3 fall,
            float width, uint32_t color, uint32_t seed) {
    for (int i = 0; i < n; ++i)
        for (float side : {-1.0f, 1.0f}) {
            const uint32_t h = seed * 71u + static_cast<uint32_t>(i * 2 + (side > 0));
            const float z = glm::mix(z0, z1, (static_cast<float>(i) + engine::hash01(h)) / static_cast<float>(n));
            const float ang = a + (engine::hash01(h + 1) - 0.5f) * 0.45f;
            const vec3 root = hide(r, z, side > 0 ? ang : kPi - ang, 0.96f);
            const float len = 0.7f + 0.6f * engine::hash01(h + 2);
            tuft(b, root, root + vec3(fall.x * side, fall.y, fall.z) * len, width, shadeRgb(color, 0.85f + 0.3f * engine::hash01(h + 3)));
        }
}

void eyes(engine::MeshBuilder& b, vec3 at, float r, uint32_t iris, vec3 brow) {
    for (float s : {-1.0f, 1.0f}) {
        const vec3 p(at.x * s, at.y, at.z);
        b.color(kCharcoal).ink(0).blob(p, vec3(r * 0.95f), 0, 4, 7);   // a dark eye with one glint in it
        b.color(iris).blob(p + vec3(s * r * 0.75f, r * 0.2f, r * 0.45f), vec3(r * 0.34f), 0, 3, 6);
        // the lowering brow is what makes them look like they mean it
        b.color(kCharcoal).tube({p + vec3(-s * r * 0.9f, r * 0.6f, r * 1.0f) + brow, p + vec3(s * r * 0.8f, r * 1.25f, r * 0.2f) + brow},
                                {r * 0.45f, r * 0.3f}, 4);
    }
    b.ink(1);
}

void done(Models& m, M id) { m.range[static_cast<size_t>(id)] = m.builder.finish(); }

void sculptDeer(Models& m) {
    auto& b = m.builder;
    const std::vector<Ring3> body{{-0.37f, 0.03f, 0.02f, 0.03f}, {-0.31f, 0.01f, 0.09f, 0.11f}, {-0.18f, 0.0f, 0.12f, 0.13f},
                                  {0.0f, -0.01f, 0.12f, 0.14f},   {0.15f, 0.02f, 0.16f, 0.21f},  {0.27f, 0.02f, 0.14f, 0.18f},
                                  {0.36f, 0.04f, 0.05f, 0.07f}};
    loft(b, body, {0x5e3420, 0xa8673a, 0xd2b48a}, 3);
    stroke(b, body, 0.13f, 1.35f, 0.08f, -0.75f, 0.08f, 0.012f);
    stroke(b, body, -0.2f, 1.2f, -0.17f, -0.6f, -0.07f, 0.010f);
    stroke(b, body, -0.14f, -0.15f, 0.08f, -0.35f, 0.0f, 0.009f);
    for (int i = 0; i < 5; ++i)  // a short crest over the shoulders
        tuft(b, {0, 0.2f - 0.02f * std::abs(i - 2.0f), 0.06f + 0.05f * static_cast<float>(i)},
             {0.01f, 0.29f - 0.02f * std::abs(i - 2.0f), 0.01f + 0.05f * static_cast<float>(i)}, 0.025f, 0x4a2a1a);
    done(m, M::DeerBody);

    b.color(0x9a5c34).tube({{0, -0.06f, -0.07f}, {0, 0.07f, 0.05f}, {0, 0.19f, 0.11f}, {0, 0.28f, 0.17f}}, {0.11f, 0.075f, 0.058f, 0.06f}, 8);
    for (int i = 0; i < 6; ++i) {
        const float t = static_cast<float>(i) / 6;
        tuft(b, {0, -0.04f + 0.22f * t, 0.03f + 0.11f * t}, {0.015f, -0.14f + 0.23f * t, 0.09f + 0.14f * t}, 0.025f, 0x6a4028);
    }
    b.color(0x8a4f2e).blob({0, 0.3f, 0.21f}, {0.07f, 0.07f, 0.09f}, 0.04f);
    b.color(0xa8704a).tube({{0, 0.3f, 0.23f}, {0, 0.25f, 0.34f}, {0, 0.2f, 0.43f}}, {0.065f, 0.042f, 0.03f}, 8);
    b.color(kCharcoal).blob({0, 0.205f, 0.45f}, {0.03f, 0.026f, 0.024f}, 0, 4, 7);
    eyes(b, {0.062f, 0.325f, 0.25f}, 0.022f, kTooth, {0, 0.004f, 0});
    for (float s : {-1.0f, 1.0f}) {
        tuft(b, {s * 0.06f, 0.33f, 0.17f}, {s * 0.19f, 0.34f, 0.1f}, 0.04f, 0x7a4628);
        // the antlers of the giant deer: a sweeping beam that flattens into a hand of tines
        const std::vector<vec3> beam{{s * 0.04f, 0.35f, 0.2f}, {s * 0.17f, 0.45f, 0.16f}, {s * 0.32f, 0.53f, 0.08f},
                                     {s * 0.46f, 0.64f, 0.03f}, {s * 0.54f, 0.79f, 0.05f}};
        b.color(kBone).ink(0.8f).tube(beam, {0.028f, 0.027f, 0.032f, 0.024f, 0.006f}, 6);
        b.color(0xc2ab80).tube({beam[2], {s * 0.42f, 0.63f, 0.05f}, {s * 0.49f, 0.72f, 0.04f}}, {0.02f, 0.06f, 0.015f}, 4);
        b.color(kBone).tube({beam[1], {s * 0.2f, 0.52f, 0.28f}, {s * 0.21f, 0.62f, 0.33f}}, {0.02f, 0.014f, 0.003f}, 5);
        b.tube({beam[2], {s * 0.3f, 0.68f, 0.13f}, {s * 0.27f, 0.8f, 0.15f}}, {0.022f, 0.015f, 0.003f}, 5);
        b.tube({beam[3], {s * 0.43f, 0.79f, 0.09f}, {s * 0.38f, 0.9f, 0.08f}}, {0.02f, 0.012f, 0.003f}, 5);
        b.tube({beam[3], {s * 0.62f, 0.69f, -0.04f}, {s * 0.7f, 0.77f, -0.06f}}, {0.018f, 0.012f, 0.003f}, 5);
        b.ink(1);
    }
    done(m, M::DeerHead);
}

void sculptWolf(Models& m) {
    auto& b = m.builder;
    const std::vector<Ring3> body{{-0.33f, 0.01f, 0.02f, 0.03f}, {-0.27f, 0.0f, 0.085f, 0.095f}, {-0.15f, 0.015f, 0.065f, 0.07f},
                                  {0.0f, 0.0f, 0.09f, 0.105f},   {0.13f, 0.0f, 0.13f, 0.15f},    {0.23f, 0.02f, 0.11f, 0.13f},
                                  {0.3f, 0.04f, 0.04f, 0.06f}};
    loft(b, body, {0x3a3531, 0x6e665a, 0xa89c86}, 5);
    for (int i = 0; i < 4; ++i)  // ribs
        stroke(b, body, -0.05f + 0.052f * static_cast<float>(i), 0.45f, -0.08f + 0.052f * static_cast<float>(i), -0.7f, 0.025f, 0.006f);
    for (int i = 0; i < 13; ++i) {  // a ragged ridge of hackles
        const float z = -0.27f + 0.043f * static_cast<float>(i);
        const vec3 root = hide(body, z, kPi / 2, 0.9f);
        const float len = 0.045f + 0.05f * engine::hash01(static_cast<uint32_t>(i) + 40) + (i > 7 ? 0.03f : 0);
        tuft(b, root, root + vec3((i % 3 - 1) * 0.02f, len, -0.06f), 0.028f, 0x2c2825);
    }
    fringe(b, body, 0.03f, 0.24f, 5, -0.9f, {0.025f, -0.07f, -0.06f}, 0.025f, 0x7a7062, 6);
    fringe(b, body, -0.3f, -0.2f, 3, -0.5f, {0.02f, -0.06f, -0.07f}, 0.025f, 0x59524a, 7);
    done(m, M::WolfBody);

    b.color(0x625a50).tube({{0, -0.03f, -0.07f}, {0, 0.03f, 0.04f}, {0, 0.08f, 0.12f}}, {0.11f, 0.1f, 0.09f}, 8);
    b.color(0x57504a).blob({0, 0.1f, 0.15f}, {0.115f, 0.1f, 0.11f}, 0.06f);
    b.color(0x6e665a).tube({{0, 0.1f, 0.18f}, {0, 0.07f, 0.31f}, {0, 0.065f, 0.41f}}, {0.075f, 0.046f, 0.034f}, 7);
    b.color(0x8a7f6c).tube({{0, 0.02f, 0.14f}, {0, -0.035f, 0.27f}, {0, -0.045f, 0.36f}}, {0.055f, 0.03f, 0.018f}, 6);
    b.color(0x5a241c).ink(0).blob({0, 0.025f, 0.24f}, {0.035f, 0.02f, 0.09f}, 0, 4, 6);
    b.color(kCharcoal).ink(1).blob({0, 0.08f, 0.425f}, {0.032f, 0.028f, 0.026f}, 0, 4, 7);
    b.color(kTooth).ink(0.3f);
    for (float s : {-1.0f, 1.0f}) {
        b.tube({{s * 0.03f, 0.05f, 0.36f}, {s * 0.032f, -0.005f, 0.372f}}, {0.012f, 0.001f}, 4);
        b.tube({{s * 0.035f, 0.048f, 0.29f}, {s * 0.037f, 0.013f, 0.296f}}, {0.009f, 0.001f}, 4);
        b.tube({{s * 0.022f, -0.03f, 0.335f}, {s * 0.024f, 0.012f, 0.34f}}, {0.008f, 0.001f}, 4);
    }
    b.ink(1);
    eyes(b, {0.067f, 0.14f, 0.235f}, 0.026f, 0xd8b038, {0, 0.004f, 0});
    for (float s : {-1.0f, 1.0f}) {
        b.color(0x3a3531).tube({{s * 0.06f, 0.17f, 0.12f}, {s * 0.095f, 0.25f, 0.08f}, {s * (s > 0 ? 0.14f : 0.11f), s > 0 ? 0.29f : 0.32f, 0.04f}},
                               {0.042f, 0.025f, 0.002f}, 5);  // one ear torn and lop
        for (int i = 0; i < 4; ++i) {
            const float f = static_cast<float>(i);
            tuft(b, {s * 0.09f, 0.1f - 0.028f * f, 0.11f - 0.015f * f}, {s * 0.18f, 0.08f - 0.055f * f, 0.02f - 0.02f * f}, 0.028f, 0x7c7264);
        }
    }
    done(m, M::WolfHead);
}

void sculptLion(Models& m) {
    auto& b = m.builder;
    const std::vector<Ring3> body{{-0.55f, 0.02f, 0.02f, 0.03f}, {-0.47f, 0.0f, 0.11f, 0.12f},  {-0.32f, 0.0f, 0.13f, 0.135f},
                                  {-0.1f, -0.025f, 0.12f, 0.13f}, {0.13f, -0.01f, 0.15f, 0.17f}, {0.29f, 0.01f, 0.17f, 0.2f},
                                  {0.41f, 0.02f, 0.11f, 0.14f},  {0.47f, 0.04f, 0.04f, 0.05f}};
    loft(b, body, {0x9a7440, 0xc49a5c, 0xe0cc9e}, 9);
    stroke(b, body, 0.27f, 1.3f, 0.2f, -0.75f, 0.1f, 0.012f);
    stroke(b, body, -0.34f, 1.15f, -0.3f, -0.6f, -0.09f, 0.011f);
    stroke(b, body, -0.25f, -0.55f, 0.15f, -0.6f, 0.0f, 0.008f);
    for (int i = 0; i < 9; ++i)  // old scars and whisker-like hatching on the shoulder
        stroke(b, body, -0.35f + 0.085f * static_cast<float>(i), 1.45f, -0.38f + 0.085f * static_cast<float>(i), 1.05f, 0.0f, 0.004f);
    done(m, M::LionBody);

    b.color(0xbc9254).tube({{0, -0.03f, -0.09f}, {0, 0.02f, 0.05f}, {0, 0.07f, 0.14f}}, {0.14f, 0.115f, 0.1f}, 9);
    b.color(0xc49a5c).blob({0, 0.09f, 0.18f}, {0.14f, 0.11f, 0.115f}, 0.03f);
    b.color(0xb48a4c).tube({{0, 0.09f, 0.22f}, {0, 0.065f, 0.33f}}, {0.08f, 0.062f}, 8);
    b.color(0xe2d0a4);
    for (float s : {-1.0f, 1.0f}) b.blob({s * 0.035f, 0.042f, 0.34f}, {0.045f, 0.038f, 0.042f}, 0, 4, 7);
    b.blob({0, -0.012f, 0.28f}, {0.05f, 0.032f, 0.07f}, 0, 4, 7);
    b.color(0x5a2a22).ink(0.6f).blob({0, 0.076f, 0.378f}, {0.035f, 0.022f, 0.018f}, 0, 4, 6);
    b.color(kCharcoal).ink(0).tube({{-0.06f, 0.02f, 0.34f}, {0, 0.01f, 0.382f}, {0.06f, 0.02f, 0.34f}}, {0.004f, 0.007f, 0.004f}, 4);
    b.color(kTooth).ink(0.3f);
    for (float s : {-1.0f, 1.0f}) b.tube({{s * 0.035f, 0.02f, 0.365f}, {s * 0.038f, -0.045f, 0.368f}}, {0.012f, 0.001f}, 4);
    b.ink(1);
    eyes(b, {0.07f, 0.13f, 0.275f}, 0.025f, 0xc8a030, {0, 0.004f, 0});
    for (float s : {-1.0f, 1.0f}) {
        b.color(0x7a5a32).blob({s * 0.11f, 0.19f, 0.14f}, {0.042f, 0.048f, 0.022f}, 0, 5, 8);
        b.color(kCharcoal).ink(0).tube({{s * 0.075f, 0.11f, 0.29f}, {s * 0.055f, 0.06f, 0.35f}}, {0.008f, 0.003f}, 4);
        for (int i = 0; i < 3; ++i) {
            const float f = static_cast<float>(i);
            b.tube({{s * 0.06f, 0.045f, 0.36f}, {s * 0.17f, 0.075f - 0.035f * f, 0.32f}}, {0.003f, 0.001f}, 3);
            tuft(b, {s * 0.11f, 0.06f - 0.03f * f, 0.15f}, {s * 0.17f, 0.02f - 0.045f * f, 0.07f}, 0.022f, 0xc9a86c);
        }
        b.ink(1);
    }
    done(m, M::LionHead);
}

void sculptBear(Models& m) {
    auto& b = m.builder;
    const std::vector<Ring3> body{{-0.56f, -0.04f, 0.03f, 0.05f}, {-0.48f, -0.04f, 0.19f, 0.2f}, {-0.3f, -0.02f, 0.25f, 0.25f},
                                  {-0.08f, -0.02f, 0.25f, 0.26f}, {0.14f, 0.03f, 0.31f, 0.35f},  {0.31f, 0.01f, 0.29f, 0.33f},
                                  {0.45f, -0.02f, 0.19f, 0.22f},  {0.52f, -0.02f, 0.05f, 0.07f}};
    loft(b, body, {0x2e1f17, 0x543828, 0x3c281c}, 13, 14);
    stroke(b, body, 0.31f, 1.3f, 0.2f, -0.6f, 0.15f, 0.018f);
    stroke(b, body, -0.3f, 1.1f, -0.28f, -0.6f, -0.12f, 0.015f);
    for (int i = 0; i < 16; ++i) {
        const float z = -0.48f + 0.058f * static_cast<float>(i);
        const vec3 root = hide(body, z, kPi / 2 + (i % 2 ? 0.25f : -0.25f), 0.95f);
        tuft(b, root, root + vec3((i % 2 ? -0.03f : 0.03f), 0.07f, -0.1f), 0.045f, i % 3 ? 0x35241a : 0x6a4a32);
    }
    fringe(b, body, -0.45f, 0.4f, 11, -0.75f, {0.035f, -0.11f, -0.06f}, 0.045f, 0x432c1f, 14);
    done(m, M::BearBody);

    b.color(0x4a3124).tube({{0, -0.02f, -0.1f}, {0, 0.02f, 0.05f}, {0, 0.05f, 0.16f}}, {0.23f, 0.18f, 0.15f}, 10);
    b.color(0x543828).blob({0, 0.08f, 0.21f}, {0.18f, 0.15f, 0.15f}, 0.07f, 7, 10, 3);
    b.color(0x8a6644).tube({{0, 0.06f, 0.29f}, {0, 0.025f, 0.41f}, {0, 0.02f, 0.49f}}, {0.095f, 0.07f, 0.052f}, 8);
    b.color(0x3c281c).tube({{0, -0.04f, 0.23f}, {0, -0.085f, 0.38f}, {0, -0.085f, 0.43f}}, {0.08f, 0.045f, 0.028f}, 7);
    b.color(0x5a241c).ink(0).blob({0, -0.035f, 0.36f}, {0.042f, 0.022f, 0.09f}, 0, 4, 6);
    b.color(kCharcoal).ink(1).blob({0, 0.045f, 0.52f}, {0.05f, 0.042f, 0.035f}, 0, 4, 7);
    b.color(kTooth).ink(0.3f);
    for (float s : {-1.0f, 1.0f}) {
        b.tube({{s * 0.042f, 0.0f, 0.45f}, {s * 0.045f, -0.06f, 0.455f}}, {0.015f, 0.001f}, 4);
        b.tube({{s * 0.032f, -0.07f, 0.41f}, {s * 0.034f, -0.022f, 0.415f}}, {0.011f, 0.001f}, 4);
    }
    b.ink(1);
    eyes(b, {0.085f, 0.13f, 0.33f}, 0.024f, 0xc87a28, {0, 0.006f, 0});
    for (float s : {-1.0f, 1.0f}) {
        b.color(0x2e1f17).blob({s * 0.14f, 0.21f, 0.15f}, {0.058f, 0.062f, 0.032f}, 0.05f, 5, 8);
        for (int i = 0; i < 5; ++i) {
            const float f = static_cast<float>(i);
            tuft(b, {s * 0.14f, 0.1f - 0.045f * f, 0.12f}, {s * 0.25f, 0.06f - 0.07f * f, 0.02f}, 0.04f, 0x4a3124);
        }
    }
    done(m, M::BearHead);
}

void sculptMammoth(Models& m) {
    auto& b = m.builder;
    // the domed shoulder stands far above the rump, the back falls away like a hillside
    const std::vector<Ring3> body{{-0.98f, -0.24f, 0.05f, 0.08f}, {-0.86f, -0.18f, 0.34f, 0.34f}, {-0.62f, -0.12f, 0.46f, 0.45f},
                                  {-0.3f, -0.08f, 0.5f, 0.48f},   {0.05f, 0.03f, 0.57f, 0.6f},     {0.33f, 0.1f, 0.58f, 0.65f},
                                  {0.58f, 0.04f, 0.48f, 0.54f},  {0.78f, -0.02f, 0.26f, 0.3f},    {0.86f, -0.04f, 0.05f, 0.07f}};
    loft(b, body, {0x6e4128, 0x5a3421, 0x3a2418}, 17, 16);
    stroke(b, body, 0.6f, 1.3f, 0.4f, -0.5f, 0.26f, 0.028f);
    stroke(b, body, -0.55f, 1.1f, -0.55f, -0.5f, -0.2f, 0.024f);
    // shaggy coat in ragged courses, longest at the hem
    fringe(b, body, -0.82f, 0.68f, 15, 0.45f, {0.07f, -0.24f, -0.08f}, 0.065f, 0x6a3f27, 18);
    fringe(b, body, -0.88f, 0.72f, 19, -0.15f, {0.07f, -0.34f, -0.05f}, 0.07f, 0x503020, 19);
    b.wind(0.35f, 0);
    fringe(b, body, -0.85f, 0.7f, 26, -0.72f, {0.035f, -0.42f, -0.03f}, 0.06f, 0x3b2417, 20);
    b.wind(0.3f, 0);
    fringe(b, body, -0.8f, 0.66f, 17, -1.05f, {0.02f, -0.3f, 0.0f}, 0.055f, 0x2e1c13, 21);
    b.wind(0, 0);
    for (int i = 0; i < 13; ++i) {  // matted locks along the spine
        const uint32_t h = static_cast<uint32_t>(i) * 5u + 90u;
        const float z = -0.8f + 0.11f * static_cast<float>(i) + 0.08f * engine::hash01(h);
        const vec3 root = hide(body, z, kPi / 2 + (engine::hash01(h + 1) - 0.5f) * 1.1f, 0.95f);
        tuft(b, root, root + vec3((engine::hash01(h + 2) - 0.5f) * 0.2f, 0.04f + 0.08f * engine::hash01(h + 3), -0.2f), 0.075f,
             i % 3 ? 0x5a3421 : 0x452818);
    }
    done(m, M::MammothBody);

    b.color(0x503020).tube({{0, -0.02f, -0.2f}, {0, 0.1f, 0.1f}, {0, 0.18f, 0.32f}}, {0.44f, 0.38f, 0.32f}, 12);
    b.color(0x5a3421).blob({0, 0.3f, 0.36f}, {0.3f, 0.37f, 0.29f}, 0.04f, 8, 12);
    b.color(0x6a3f27).blob({0, 0.62f, 0.32f}, {0.2f, 0.17f, 0.2f}, 0.07f, 6, 10);
    b.color(0x553222).tube({{0, 0.3f, 0.5f}, {0, 0.05f, 0.62f}, {0, -0.14f, 0.66f}}, {0.23f, 0.17f, 0.11f}, 10);
    b.color(0x2e1c13).blob({0, -0.19f, 0.52f}, {0.1f, 0.09f, 0.11f}, 0.1f, 5, 8);
    for (int i = 0; i < 11; ++i) {  // forelock and beard
        const float f = static_cast<float>(i) / 10 - 0.5f;
        tuft(b, {f * 0.3f, 0.72f - std::abs(f) * 0.14f, 0.4f}, {f * 0.5f, 0.86f - std::abs(f) * 0.3f + 0.05f * static_cast<float>(i % 2), 0.36f}, 0.05f, 0x3b2417);
        tuft(b, {f * 0.36f, -0.08f, 0.45f - std::abs(f) * 0.2f}, {f * 0.42f, -0.46f - 0.08f * static_cast<float>(i % 3), 0.42f - std::abs(f) * 0.3f}, 0.05f, 0x3b2417);
    }
    eyes(b, {0.24f, 0.24f, 0.57f}, 0.038f, kTooth, {0, 0.01f, 0});
    for (float s : {-1.0f, 1.0f}) {
        b.color(0x4a2c1c).blob({s * 0.34f, 0.24f, 0.18f}, {0.05f, 0.18f, 0.13f}, 0.08f, 6, 9);
        for (int i = 0; i < 5; ++i) {
            const float f = static_cast<float>(i);
            tuft(b, {s * 0.3f, 0.2f - 0.06f * f, 0.34f - 0.04f * f}, {s * 0.42f, -0.14f - 0.06f * f, 0.26f - 0.06f * f}, 0.055f, 0x4a2c1c);
        }
        const float x = s > 0 ? 1.0f : 0.93f;  // the two are never quite a pair
        b.color(kBone).tube({{s * 0.15f, 0.04f, 0.56f}, {s * 0.29f * x, -0.34f, 0.76f}, {s * 0.42f * x, -0.62f, 1.05f},
                             {s * 0.43f * x, -0.62f * x, 1.4f}, {s * 0.3f * x, -0.4f, 1.62f * x}, {s * 0.12f, -0.14f, 1.62f * x}},
                            {0.08f, 0.074f, 0.064f, 0.05f, 0.033f, 0.006f}, 8);
    }
    done(m, M::MammothHead);
}

// Limbs are tinted by their owner (pigment 1), only hooves, claws and rings keep their own colour.
void sculptLimbs(Models& m) {
    auto& b = m.builder;
    b.team(1).color(0xffffff).tube({{0, 0, 0}, {0, 0.3f, -0.004f}, {0, 0.65f, 0}, {0, 0.92f, 0.006f}}, {0.056f, 0.038f, 0.027f, 0.032f}, 7);
    b.blob({0, 0.02f, 0}, {0.056f, 0.09f, 0.056f}, 0, 4, 7);
    b.team(0).color(0x2c1d14).tube({{0, 0.87f, 0}, {0, 1.0f, 0.022f}}, {0.032f, 0.052f}, 7);
    done(m, M::ThinLeg);

    b.team(1).color(0xffffff).tube({{0, 0, 0}, {0, 0.35f, 0}, {0, 0.7f, 0}, {0, 0.93f, 0.01f}}, {0.074f, 0.064f, 0.048f, 0.056f}, 8);
    b.blob({0, 0.02f, 0}, {0.074f, 0.1f, 0.074f}, 0, 4, 8);
    b.blob({0, 0.91f, 0.032f}, {0.076f, 0.09f, 0.098f}, 0.05f, 5, 8);
    b.team(0).color(0x9c8a66).ink(0.3f);
    for (float x : {-0.036f, 0.0f, 0.036f}) b.tube({{x, 0.94f, 0.11f}, {x * 1.15f, 1.0f, 0.135f}}, {0.009f, 0.001f}, 4);
    b.ink(1);
    done(m, M::ThickLeg);

    b.team(1).color(0xffffff).tube({{0, 0, 0}, {0, 0.45f, 0}, {0, 0.82f, 0}, {0, 0.99f, 0}}, {0.19f, 0.155f, 0.15f, 0.175f}, 10);
    b.blob({0, 0.03f, 0}, {0.19f, 0.12f, 0.19f}, 0, 5, 10);
    for (int i = 0; i < 12; ++i) {
        const float a = kTau * static_cast<float>(i) / 12;
        const vec3 d(std::cos(a), 0, std::sin(a));
        const float y = 0.22f + 0.2f * engine::hash01(static_cast<uint32_t>(i) + 3);
        b.color(0xc8c8c8).ink(0.4f).flat(true).leaf(d * 0.16f + vec3(0, y, 0), d * 0.2f + vec3(0, y + 0.42f, 0), 0.06f);
    }
    b.flat(false).ink(0.6f).team(0).color(0xa8946e);
    for (float a : {0.9f, 1.57f, 2.24f})
        b.blob({std::cos(a) * 0.165f, 0.955f, std::sin(a) * 0.165f}, {0.042f, 0.045f, 0.035f}, 0, 4, 6);
    b.ink(1);
    done(m, M::MammothLeg);

    b.team(1).color(0xffffff).tube({{0, -0.04f, 0}, {0, 0.4f, 0}, {0, 0.82f, 0}}, {0.036f, 0.027f, 0.022f}, 6);
    b.color(0x9a9a9a).blob({0, 0.85f, 0}, {0.045f, 0.13f, 0.045f}, 0.2f, 5, 7);
    b.flat(true).ink(0.4f);
    for (int i = 0; i < 7; ++i) {
        const float a = kTau * static_cast<float>(i) / 7;
        const vec3 d(std::cos(a), 0, std::sin(a));
        b.leaf(d * 0.025f + vec3(0, 0.74f, 0), d * 0.055f + vec3(0, 1.05f + 0.08f * static_cast<float>(i % 3), 0), 0.026f);
    }
    b.flat(false).ink(1).team(0);
    done(m, M::Tail);

    b.team(1).color(0xffffff).tube({{0, -0.08f, 0}, {0, 0.5f, 0}, {0, 1.08f, 0}}, {0.1f, 0.094f, 0.086f}, 9);
    b.color(0xa0a0a0).ink(0);
    for (float y : {0.2f, 0.55f, 0.88f}) b.tube({{0, y, 0}, {0, y + 0.07f, 0}}, {0.1005f, 0.099f}, 9);
    b.ink(1).team(0);
    done(m, M::TrunkSegment);
}

void sculptRibcage(Models& m) {
    auto& b = m.builder;
    b.color(0x8a6a4a).tube({{0.02f, 0.19f, -0.3f}, {0, 0.25f, -0.1f}, {0, 0.26f, 0.1f}, {-0.01f, 0.2f, 0.26f}}, {0.018f, 0.028f, 0.03f, 0.02f}, 6);
    b.color(kBone);
    for (int i = 0; i < 9; ++i) b.blob({0, 0.245f - 0.004f * std::abs(i - 4.5f), -0.24f + 0.06f * static_cast<float>(i)}, {0.028f, 0.038f, 0.022f}, 0.1f, 4, 6);
    for (int i = 0; i < 6; ++i) {
        const float z = -0.16f + 0.078f * static_cast<float>(i), w = 0.2f - 0.012f * std::abs(i - 2.5f);
        for (float s : {-1.0f, 1.0f}) {
            const bool broken = (i * 2 + (s > 0)) % 7 == 3;
            std::vector<vec3> rib{{s * 0.02f, 0.245f, z}, {s * w * 0.75f, 0.23f, z + 0.01f}, {s * w, 0.13f, z + 0.03f},
                                  {s * w * 0.8f, 0.02f, z + 0.045f}};
            if (broken) rib.resize(3);
            b.tube(rib, broken ? std::vector<float>{0.018f, 0.015f, 0.004f} : std::vector<float>{0.018f, 0.016f, 0.014f, 0.006f}, 5);
        }
    }
    b.blob({0.03f, 0.075f, 0.39f}, {0.07f, 0.065f, 0.075f}, 0.08f, 5, 8);  // skull
    b.tube({{0.03f, 0.06f, 0.43f}, {0.06f, 0.035f, 0.53f}}, {0.04f, 0.022f}, 6);
    b.color(kCharcoal).ink(0);
    for (float s : {-1.0f, 1.0f}) b.blob({0.035f + s * 0.042f, 0.105f, 0.43f}, vec3(0.02f), 0, 3, 6);
    b.color(kBone).ink(1);
    for (const vec4& p : {vec4(0.3f, -0.22f, 0.42f, -0.34f), vec4(-0.28f, 0.2f, -0.36f, 0.02f), vec4(-0.14f, -0.38f, 0.1f, -0.42f)}) {
        const vec3 a(p.x, 0.025f, p.y), c(p.z, 0.025f, p.w);
        b.tube({a, c}, {0.018f, 0.018f}, 5);
        b.blob(a, vec3(0.03f), 0.1f, 4, 6);
        b.blob(c, vec3(0.03f), 0.1f, 4, 6);
    }
    b.color(0x6e2c1e).blob({0, 0.21f, -0.02f}, {0.06f, 0.035f, 0.16f}, 0.2f, 4, 8);
    done(m, M::Ribcage);
}
}  // namespace

void sculptBeasts(Models& m) {
    sculptDeer(m);
    sculptWolf(m);
    sculptLion(m);
    sculptBear(m);
    sculptMammoth(m);
    sculptLimbs(m);
    sculptRibcage(m);
}

// --- animation -------------------------------------------------------------------------------

namespace {
struct Species {
    M body, head, leg;
    float bodyY;                          // centre of the barrel above the ground
    vec3 shoulder, hip;                   // leg joints relative to the body centre (x = half spacing)
    float frontStance, hindStance;        // where the feet stand, along z
    float legThick, upperThick;
    vec3 neck, eye, muzzle;               // neck on the body; eye and muzzle on the head
    vec3 tailRoot;
    float tailLen, tailThick, tailDrop;   // drop: angle below the horizontal
    float stride, duty, lift;             // distance per cycle, share of it on the ground
    float graze;                          // head pitch with the nose to the ground
    float halfWidth, bones;               // for lying on the side; scale of the ribcage
    uint32_t legColor, tailColor;
};

const Species& speciesOf(Type t) {
    static const Species deer{M::DeerBody, M::DeerHead, M::ThinLeg, 0.6f, {0.095f, -0.05f, 0.2f}, {0.08f, -0.03f, -0.24f},
        0.22f, -0.27f, 0.95f, 1.55f, {0, 0.07f, 0.3f}, {0.075f, 0.325f, 0.26f}, {0, 0.2f, 0.45f}, {0, 0.06f, -0.34f},
        0.13f, 1.0f, -0.5f, 0.85f, 0.6f, 0.11f, 1.55f, 0.15f, 1.0f, 0x7c4a2c, 0xc8a478};
    static const Species wolf{M::WolfBody, M::WolfHead, M::ThinLeg, 0.38f, {0.095f, -0.04f, 0.14f}, {0.07f, -0.01f, -0.23f},
        0.16f, -0.26f, 1.05f, 1.7f, {0, 0.05f, 0.26f}, {0.08f, 0.14f, 0.25f}, {0, 0.06f, 0.42f}, {0, 0.02f, -0.3f},
        0.28f, 2.1f, 0.75f, 0.75f, 0.55f, 0.08f, 1.15f, 0.12f, 0.8f, 0x4e473f, 0x57504a};
    static const Species lion{M::LionBody, M::LionHead, M::ThickLeg, 0.45f, {0.12f, -0.08f, 0.27f}, {0.095f, -0.03f, -0.38f},
        0.3f, -0.4f, 1.05f, 1.45f, {0, 0.07f, 0.41f}, {0.082f, 0.13f, 0.29f}, {0, 0.05f, 0.37f}, {0, 0.04f, -0.52f},
        0.56f, 0.9f, 0.55f, 1.0f, 0.6f, 0.09f, 1.0f, 0.15f, 1.15f, 0xac844a, 0xb8905a};
    static const Species bear{M::BearBody, M::BearHead, M::ThickLeg, 0.61f, {0.21f, -0.13f, 0.27f}, {0.17f, -0.12f, -0.35f},
        0.3f, -0.36f, 1.9f, 2.6f, {0, 0.05f, 0.47f}, {0.1f, 0.13f, 0.35f}, {0, 0.03f, 0.51f}, {0, 0.0f, -0.52f},
        0.13f, 2.0f, 0.3f, 1.05f, 0.65f, 0.1f, 0.85f, 0.27f, 1.6f, 0x3d291d, 0x35241a};
    static const Species mammoth{M::MammothBody, M::MammothHead, M::MammothLeg, 1.19f, {0.32f, -0.26f, 0.42f}, {0.28f, -0.3f, -0.6f},
        0.44f, -0.6f, 1.0f, 1.35f, {0, 0.14f, 0.66f}, {0.27f, 0.24f, 0.6f}, {0, -0.15f, 0.7f}, {0, -0.02f, -0.92f},
        0.62f, 2.0f, 1.2f, 1.7f, 0.72f, 0.16f, 0.16f, 0.55f, 3.0f, 0x4c2e1f, 0x45291b};
    switch (t) {
        case Type::Wolf: return wolf;
        case Type::Lion: return lion;
        case Type::Bear: return bear;
        case Type::Mammoth: return mammoth;
        default: return deer;
    }
}

vec3 rgb(uint32_t c) { return vec3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0f; }
mat4 shift(vec3 v) { return glm::translate(mat4(1), v); }
mat4 turn(float a, vec3 axis) { return glm::rotate(mat4(1), a, axis); }
mat4 pitch(float a) { return turn(a, {1, 0, 0}); }  // positive: nose down
mat4 yawed(float a) { return turn(a, {0, 1, 0}); }
mat4 roll(float a) { return turn(a, {0, 0, 1}); }
float ramp(float t, float from, float to) { return smooth01((t - from) / (to - from)); }

struct Memory {
    vec2 last{0};
    float phase = 0, moving = 0;
    bool placed = false, lying = false;
    int hitTick = -1000;
    float breath = 0;
    uint32_t frame = 0;
};

// Everything that varies between two pictures of the same animal.
struct Pose {
    vec3 offset{0};                       // of the body, in the animal's own frame
    float pitch = 0, roll = 0, sway = 0;
    float rear = 0;                       // standing up on the hind legs, radians
    float headPitch = 0, headYaw = 0, headRoll = 0;
    float tailWag = 0, tailLift = 0;
    float reach = 0;                      // forepaws thrown forward in a pounce
    float swipe = -1;                     // bear: 0 paw raised .. 1 paw struck down
    float tuck = 0;                       // feet drawn up in mid-leap
    float girth = 1;                      // a butchered body grows thin
};

enum class Gait { Walk, Trot, Gallop };

class Beasts : public Part {
    bool owns(Type t) const override { return isAnimal(t) || t == Type::Carcass; }

    void onEvent(const World& w, const Event& e) override {
        if (e.kind == Event::Hit && isAnimal(e.type)) memory_[e.target.v].hitTick = static_cast<int>(w.now());
    }

    void begin(Ctx&) override {
        if (++frame_ % 256 == 0) std::erase_if(memory_, [&](const auto& m) { return frame_ - m.second.frame > 600; });
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        Memory& mem = memory_[e.id.v];
        mem.frame = frame_;
        if (e.type == Type::Carcass) carcass(c, e, at, yaw, mem);
        else alive(c, e, at, yaw, mem);
    }

    // Seeds differ per animal; `n` picks an independent number.
    static float vary(const Entity& e, uint32_t n) { return engine::hash01(e.seed * 31u + n); }
    static float sizeOf(const Entity& e) { return 0.94f + 0.12f * vary(e, 1); }

    void alive(Ctx& c, const Entity& e, vec3 at, float yaw, Memory& mem) {
        const Species& s = speciesOf(e.type);
        const bool deer = e.type == Type::Deer, mammoth = e.type == Type::Mammoth, wolf = e.type == Type::Wolf;
        const bool predator = wolf || e.type == Type::Lion || e.type == Type::Bear;
        const float size = sizeOf(e) * c.loom;
        const float now = static_cast<float>(c.w.now()) + c.alpha;
        const float t = c.time + vary(e, 2) * 40;

        // the legs are driven by the ground actually covered, so they never skate
        const vec2 here(at.x, at.z);
        const float went = mem.placed ? glm::distance(here, mem.last) : 0;
        mem.last = here;
        mem.placed = true;
        const bool moving = !(e.pos == e.prev);
        const Gait gait = (deer && e.task == Task::Flee) || (predator && (e.task == Task::Attack || e.task == Task::Flee)) ? Gait::Gallop
                          : mammoth || e.type == Type::Bear                                                              ? Gait::Walk
                                                                                                                         : Gait::Trot;
        const bool leaping = deer && gait == Gait::Gallop;
        const float stride = s.stride * size * (gait == Gait::Gallop ? (deer ? 2.0f : 1.55f) : 1.0f);
        const float before = mem.phase;
        if (went < 1.0f) mem.phase = std::fmod(mem.phase + went / stride, 1.0f);
        mem.moving = glm::mix(mem.moving, moving ? 1.0f : 0.0f, std::min(1.0f, c.dt * 9));
        const float walk = mem.moving, p = mem.phase * kTau;

        Pose pose;
        // --- standing about
        const float rest = 1 - walk;
        const float breath = std::sin(t * (mammoth ? 1.4f : 2.6f));
        pose.offset.y = breath * 0.006f * (1 + s.bodyY) * rest;
        pose.tailWag = std::sin(t * (deer ? 1.3f : 1.8f)) * 0.25f + (deer && std::fmod(t, 3.1f) < 0.35f ? std::sin(t * 36) * 0.5f : 0);
        if (e.work == Work::Eat && e.task == Task::Idle) {
            // head down to feed, now and then up to look about
            const float cycle = std::fmod(t, 7.0f + 3 * vary(e, 3));
            const float up = ramp(cycle, 4.2f, 4.8f) * (1 - ramp(cycle, 6.4f, 7.0f));
            const float down = s.graze * (predator ? 0.55f : 1.0f) + (mammoth ? 0 : std::sin(t * 7) * 0.05f);
            pose.headPitch = glm::mix(down, mammoth ? -0.1f : -0.12f, up) * rest;
            pose.headYaw = up * std::sin(t * 1.7f) * 0.6f + (predator ? std::sin(t * 1.1f) * 0.25f * (1 - up) : 0);
            if (!mammoth) pose.pitch = 0.07f * (1 - up) * rest;
        }
        const bool asleep = e.type == Type::Bear && c.w.winter() && e.task == Task::Idle;
        if (asleep) {  // through the winter: down on its belly, breathing slowly
            pose = {};
            pose.offset.y = -0.5f * s.bodyY + std::sin(t * 1.1f) * 0.03f;
            pose.headPitch = 0.45f;
        }
        const float flick = asleep ? 1.0f : std::fmod(t + vary(e, 4) * 9, 4.3f);  // shaking off flies
        if (flick < 0.3f) pose.headRoll = std::sin(flick * 42) * (0.3f - flick) * (mammoth ? 0.3f : 0.9f);

        // wolves sing to the dark
        float howl = 0;
        if (wolf && c.night > 0.6f && e.task == Task::Idle) {
            const float cycle = std::fmod(t * 0.9f + vary(e, 5) * 17, 17.0f);
            howl = ramp(cycle, 0, 0.7f) * (1 - ramp(cycle, 2.6f, 3.4f)) * rest;
            pose.headPitch = glm::mix(pose.headPitch, -1.05f + std::sin(t * 9) * 0.02f, howl);
            pose.headYaw *= 1 - howl;
            pose.pitch = glm::mix(pose.pitch, -0.22f, howl);
            pose.offset.y -= 0.04f * howl;
        }

        // --- on the move
        if (leaping) {
            const float air = std::max(0.0f, std::sin(p));
            pose.offset.y += (air * 0.34f - (1 - air) * 0.02f) * walk;
            pose.pitch += -0.3f * std::cos(p) * walk;
            pose.headPitch += (-0.15f + 0.2f * std::cos(p)) * walk;
            pose.tuck = air * walk;
            pose.tailLift = 1.1f * walk;
        } else if (gait == Gait::Gallop) {
            pose.offset.y += (std::abs(std::sin(p)) * 0.1f - 0.04f) * s.bodyY * walk;
            pose.pitch += std::cos(p) * 0.12f * walk;
            pose.headPitch += -std::cos(p) * 0.08f * walk;
            pose.tailLift = 0.5f * walk;
        } else {
            pose.offset.y += std::abs(std::sin(p * (mammoth ? 1 : 2))) * (mammoth ? 0.05f : 0.025f) * s.bodyY * walk;
            pose.headPitch += std::sin(p * 2) * (mammoth ? 0.04f : 0.07f) * walk;
            pose.tailWag += std::sin(p) * 0.3f * walk;
            if (mammoth) {
                pose.roll = std::sin(p) * 0.055f * walk;
                pose.sway = std::sin(p) * 0.05f * walk;
                pose.headYaw += std::sin(p) * 0.09f * walk;
            }
        }

        // --- the hunt: low body, head down, ears back; then the blow
        float toss = 0;
        if (e.task == Task::Attack) {
            const float low = predator && e.type != Type::Bear ? 1.0f : 0.35f;
            pose.offset.y -= 0.09f * s.bodyY * low;
            pose.headPitch += mammoth ? 0.25f : 0.3f * low + 0.08f;
            pose.tailLift += 0.25f;
            pose.tailWag += std::sin(t * 7) * 0.35f;
        }
        if (e.task == Task::Menace) {
            if (e.type == Type::Bear) {                             // up on its hind legs, swaying, all teeth
                const float up = glm::clamp(1.2f - 0.5f * std::sin(t * 0.9f), 0.0f, 1.0f);
                pose.rear = 0.85f * up;
                pose.headPitch = 0.45f * up + std::sin(t * 5) * 0.06f;
                pose.headYaw = std::sin(t * 1.6f) * 0.35f;
                pose.roll = std::sin(t * 1.6f) * 0.05f;
            } else if (mammoth) {                                   // in a tableau only: up against the light, trunk high
                const float up = 0.80f + 0.20f * std::sin(t * 0.8f);
                pose.rear = 0.50f * up;
                pose.headPitch = -0.30f - 0.12f * std::sin(t * 1.7f);
                pose.headYaw = std::sin(t * 1.1f) * 0.30f;
                pose.roll = std::sin(t * 0.9f) * 0.05f;
            } else {
                pose.offset.y -= (e.type == Type::Lion ? 0.2f : 0.1f) * s.bodyY;
                pose.headPitch += 0.34f;
                pose.tailWag = std::sin(t * 9) * (e.type == Type::Lion ? 0.5f : 0.15f);
            }
        }
        if (e.work == Work::Throw) {
            const float k = static_cast<float>(e.workTick) + c.alpha;  // blow lands on tick 8 of 16
            const float wind = ramp(k, 0, 5.5f) * (1 - ramp(k, 6, 7.8f));
            const float snap = ramp(k, 6, 8) * (1 - ramp(k, 10, 16));
            const float after = k > 8 ? std::sin((k - 8) * 1.3f) * std::exp(-(k - 8) * 0.45f) : 0;
            switch (e.type) {
                case Type::Wolf:
                    pose.offset += vec3(0, -0.09f * wind + 0.17f * snap, -0.16f * wind + 0.4f * snap);
                    pose.pitch += 0.18f * wind - 0.22f * snap;
                    pose.headPitch += 0.25f * wind - 0.75f * snap + after * 0.5f;
                    pose.headRoll += after * 0.9f;  // worrying at it
                    pose.reach = 0.5f * snap;
                    break;
                case Type::Lion:
                    pose.offset += vec3(0, -0.13f * wind + 0.3f * snap, -0.16f * wind + 0.42f * snap);
                    pose.pitch += 0.12f * wind - 0.4f * snap;
                    pose.headPitch += 0.2f * wind - 0.2f * snap + after * 0.4f;
                    pose.tailLift += 0.7f * wind;
                    pose.reach = snap;
                    break;
                case Type::Bear: {
                    const float up = ramp(k, 0, 6) * (1 - ramp(k, 9, 15.5f));
                    pose.rear = 0.95f * up;
                    pose.offset.z += 0.12f * snap;
                    pose.headPitch = 0.55f * up - 0.3f * wind + 0.25f * snap;
                    pose.headYaw = 0.25f * wind - 0.3f * snap;
                    pose.swipe = ramp(k, 5.8f, 8.4f);
                    pose.roll = 0.12f * wind - 0.14f * snap;
                    break;
                }
                default:  // mammoth: the head goes down, then the tusks come up
                    pose.headPitch += 0.42f * wind - 0.95f * snap + after * 0.25f;
                    pose.offset += vec3(0, -0.1f * wind + 0.08f * snap, -0.18f * wind + 0.3f * snap);
                    pose.pitch += 0.09f * wind - 0.16f * snap;
                    toss = snap;
                    break;
            }
        }

        const float hurt = (now - static_cast<float>(mem.hitTick)) / 7;
        float bright = 1;
        if (hurt >= 0 && hurt < 1) {
            const float k = std::sin(hurt * kPi);
            pose.offset += vec3(0, -0.05f, -0.09f) * (k * (mammoth ? 1.4f : 1.0f));
            pose.roll += 0.14f * k;
            pose.headPitch -= 0.35f * k;
            bright = 1 + 0.35f * (1 - hurt);
        }

        const mat4 root = place(at, yaw, size);
        const mat4 head = figure(c, e, s, pose, root, mem.phase, walk, stride / size, gait, bright, 1);
        if (mammoth) trunk(c, head, root, t, p, walk, toss, pose, e, bright, 1);

        if (mammoth && moving && c.dt > 0) {  // the ground shakes under every footfall
            for (int leg = 0; leg < 4; ++leg) {
                const float off = static_cast<float>(leg) * 0.25f;
                if (std::fmod(before + off, 1.0f) <= std::fmod(mem.phase + off, 1.0f)) continue;
                const bool front = leg == 1 || leg == 3;
                const vec3 foot = apply(root, {leg < 2 ? -s.shoulder.x : s.shoulder.x, 0.04f, front ? s.frontStance + 0.3f : s.hindStance + 0.3f});
                dust(c, foot, 0.14f, 4);
            }
        }
        if (predator && c.night > 0.45f) glints(c, head, s, c.night);
        if (c.w.temperature() < 0) {
            mem.breath -= c.dt;
            if (c.dt > 0 && mem.breath <= 0) {
                mem.breath = (moving ? 0.7f : 2.2f) * (0.8f + 0.4f * Effects::random());
                const vec3 nose = apply(head, s.muzzle);
                const vec3 ahead = glm::normalize(vec3(head[2]));
                for (int i = 0; i < 3; ++i)
                    c.fx.spawn({.look = {nose, (mammoth ? 0.09f : 0.04f), {0.9f, 0.92f, 0.95f, 0.45f}, Puff, 0, Effects::random(), 0},
                                .velocity = ahead * (0.35f - 0.08f * static_cast<float>(i)) + vec3(0, 0.08f, 0), .drag = 1.2f,
                                .life = 0.9f + 0.2f * static_cast<float>(i), .grow = mammoth ? 0.14f : 0.07f});
            }
        }
    }

    // Body, legs, head and tail. `root` puts the animal in the world; returns the head's matrix.
    mat4 figure(Ctx& c, const Entity& e, const Species& s, const Pose& q, const mat4& root, float phase, float walk,
                float stride, Gait gait, float bright, float alpha, bool limp = false) {
        const vec4 params(0, 0, 1e6f, bright);
        auto put = [&](M m, const mat4& x, uint32_t color) { c.out.add(m, instance(x, vec4(rgb(color), alpha), params)); };

        mat4 body = shift(vec3(q.sway, s.bodyY, 0) + q.offset) * pitch(q.pitch) * roll(q.roll);
        if (q.rear > 0) {  // pivot about the hips so the hind feet stay planted
            const vec3 hips(0, s.bodyY + s.hip.y, s.hip.z);
            body = shift(hips) * pitch(-q.rear) * shift(-hips) * body;
        }
        put(s.body, root * body * glm::scale(mat4(1), {q.girth, q.girth, 1}), 0xffffff);

        const vec3 forward = glm::normalize(vec3(root[2]));
        const float scale = glm::length(vec3(root[0]));
        for (int i = 0; i < 4; ++i) {
            const bool front = i & 1;
            const float side = i < 2 ? -1.0f : 1.0f;
            // order of footfalls: walk LH LF RH RF, trot by diagonals, gallop hind pair then fore pair
            static constexpr float kOffset[3][4] = {{0.0f, 0.25f, 0.5f, 0.75f}, {0.5f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.5f, 0.1f, 0.62f}};
            const float duty = gait == Gait::Gallop ? 0.38f : gait == Gait::Trot ? s.duty * 0.85f : s.duty;
            const float u = std::fmod(phase + kOffset[static_cast<int>(gait)][i], 1.0f);
            float z = 0, lift = 0;
            if (u < duty) z = 0.5f - u / duty;
            else {
                const float k = (u - duty) / (1 - duty);
                z = -0.5f + smooth01(k);
                lift = std::sin(k * kPi);
            }
            const float travel = std::min(stride * duty, s.bodyY * 0.85f);
            const vec3 joint = front ? s.shoulder : s.hip;
            const vec3 hipAt = apply(body, {joint.x * side, joint.y, joint.z});
            const float drop = s.bodyY + joint.y;          // joint height when standing square
            const float upper = drop * 0.55f, lower = drop * 0.56f;
            vec3 foot((joint.x + 0.015f) * side + q.sway * 0.3f, lift * s.lift * walk + q.tuck * 0.3f,
                      (front ? s.frontStance : s.hindStance) + z * travel * walk);
            if (q.tuck > 0) foot.z += q.tuck * (front ? 0.16f : -0.2f);
            vec3 pole(0, 0, front && s.leg == M::ThinLeg ? 1.0f : -1.0f);
            if (front && q.reach > 0)
                foot = glm::mix(foot, hipAt + vec3(side * 0.05f, -drop * 0.45f, drop * 0.85f), q.reach);
            if (front && q.rear > 0) {
                const float up = q.rear / 0.95f;
                vec3 paw = hipAt + vec3(side * 0.08f, -0.22f, 0.3f);
                if (side > 0 && q.swipe >= 0)  // the right paw goes back and high, then raking down across
                    paw = hipAt + glm::mix(vec3(0.44f, 0.34f, 0.0f), vec3(-0.26f, -0.34f, 0.44f), q.swipe);
                foot = glm::mix(foot, paw, up);
            }
            if (limp) {
                foot = apply(body, {joint.x * side, joint.y - drop * (0.93f - 0.05f * static_cast<float>(i)), joint.z + (front ? 0.14f : -0.12f) * drop});
                pole = vec3(0, 0, front ? 1.0f : -1.0f);
            }
            const vec3 knee = bend(hipAt, foot, upper, lower, pole);
            const vec3 end = knee + glm::normalize(foot - knee) * lower;
            // the upper segment is laid from the knee up, so its paw end hides inside the body
            put(s.leg, segment(apply(root, knee), apply(root, hipAt), s.upperThick * scale, forward), s.legColor);
            put(s.leg, segment(apply(root, knee), apply(root, end), s.legThick * scale, forward), s.legColor);
        }

        const mat4 head = root * body * shift(s.neck) * yawed(q.headYaw) * pitch(q.headPitch) * roll(q.headRoll);
        put(s.head, head, 0xffffff);

        const float droop = s.tailDrop - q.tailLift;
        const vec3 a = apply(body, s.tailRoot);
        const vec3 mid = a + vec3(std::sin(q.tailWag) * 0.5f, -std::sin(droop), -std::cos(droop)) * (s.tailLen * 0.55f);
        const float droop2 = droop + (e.type == Type::Lion ? -1.1f : 0.25f);
        const vec3 tip = mid + vec3(std::sin(q.tailWag * 1.7f) * 0.6f, -std::sin(droop2), -std::cos(droop2)) * (s.tailLen * 0.5f);
        put(M::TrunkSegment, segment(apply(root, a), apply(root, mid), s.tailThick * 0.34f * scale, forward), s.tailColor);
        put(M::Tail, segment(apply(root, mid), apply(root, tip), s.tailThick * scale, forward), s.tailColor);
        return head;
    }

    // Five segments hung from the face, each bending a little further than the last.
    void trunk(Ctx& c, const mat4& head, const mat4& root, float t, float p, float walk, float toss, const Pose& q,
               const Entity& e, float bright, float alpha, bool limp = false) {
        const bool feeding = e.task == Task::Idle && e.type == Type::Mammoth;
        // now and then a mouthful is curled up to the mouth
        const float cycle = std::fmod(t, 6.0f);
        const float mouthful = feeding ? ramp(cycle, 2.6f, 3.6f) * (1 - ramp(cycle, 4.4f, 5.4f)) : 0;
        vec3 at = apply(head, {0, -0.1f, 0.66f});
        const float scale = glm::length(vec3(root[0]));
        const vec3 ahead = glm::normalize(vec3(root[2])), side = glm::normalize(vec3(root[0]));
        const float floor = root[3].y + 0.07f;
        for (int i = 0; i < 5; ++i) {
            const float f = static_cast<float>(i);
            // angle from straight down, positive swings forward
            float a = 0.3f - 0.13f * f + 0.16f * std::max(0.0f, f - 2.5f) * 2.2f - q.headPitch * 0.35f;
            a = glm::mix(a, 0.15f - 0.55f * f, mouthful);
            a = glm::mix(a, 1.1f + 0.45f * f, toss);
            a += std::sin(t * 1.6f - f * 0.8f) * 0.11f * f * 0.5f * (1 - toss) + std::sin(p * 2 - f * 0.9f) * 0.1f * walk;
            const float wag = std::sin(t * 0.9f - f * 0.6f) * 0.07f * f + std::sin(p - f * 0.7f) * 0.12f * walk;
            vec3 dir = glm::normalize(-vec3(0, std::cos(a), 0) + ahead * std::sin(a) + side * wag);
            if (limp) dir = glm::normalize(ahead * 0.5f + side * (0.2f * f) + vec3(0, -1.0f + 0.2f * f, 0));
            const float len = 0.25f * scale;
            vec3 next = at + dir * len;
            if (next.y < floor) next = at + glm::normalize(vec3(dir.x, std::min(0.0f, floor - at.y), dir.z) + ahead * 0.3f) * len;
            c.out.add(M::TrunkSegment, instance(segment(at, next, (1.65f - 0.21f * f) * scale, ahead), vec4(rgb(0x74482e), alpha), vec4(0, 0, 1e6f, bright)));
            at = next;
        }
    }

    static void dust(Ctx& c, vec3 at, float size, int n) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random(0, kTau);
            const vec3 d(std::cos(a), 0, std::sin(a));
            const vec4 color = c.snow > 0.5f ? vec4(0.86f, 0.88f, 0.92f, 0.7f) : vec4(0.55f, 0.43f, 0.28f, 0.65f);
            c.fx.spawn({.look = {at + d * size, size * Effects::random(0.5f, 0.9f), color, Puff, a, Effects::random(), 0},
                        .velocity = d * 0.5f + vec3(0, Effects::random(0.15f, 0.4f), 0), .drag = 2.5f, .life = Effects::random(0.6f, 1.0f),
                        .grow = size * 0.8f});
        }
    }

    // Eyes catching the light in the dark: shown only when the face is turned our way.
    static void glints(Ctx& c, const mat4& head, const Species& s, float night) {
        const vec3 toEye = -Camera::forward();
        if (glm::dot(glm::normalize(vec3(head[2])), toEye) < 0.05f) return;
        for (float side : {-1.0f, 1.0f}) {
            const vec3 at = apply(head, {s.eye.x * side, s.eye.y, s.eye.z}) + toEye * 0.07f;
            c.out.particles.push_back({at, 0.02f, {0.75f, 0.7f, 0.2f, smooth01((night - 0.45f) * 3)}, Spark, 0, 0.5f, 0});
        }
    }

    void carcass(Ctx& c, const Entity& e, vec3 at, float yaw, Memory& mem) {
        const Species& s = speciesOf(e.was);
        const float size = sizeOf(e);
        const float age = static_cast<float>(c.w.now() - e.born) + c.alpha;
        const float k = glm::clamp(age / 14, 0.0f, 1.0f);
        // topples slowly, then faster, and bounces once
        const float bounce = age > 14 && age < 22 ? std::sin((age - 14) / 8 * kPi) * 0.1f : 0;
        const float fall = k * k * 1.5f - bounce;
        const float flop = vary(e, 6) < 0.5f ? 1.0f : -1.0f;
        const float left = static_cast<float>(e.amount) / static_cast<float>(std::max(1, def(e.was).amount));
        const float flesh = smooth01((left - 0.53f) / 0.04f);  // a brief change, dithering looks poor held still

        // the hide goes over about the feet; slide back so the beast still lies where it died
        const mat4 root = place(at, yaw, size) * shift({-flop * s.bodyY * 0.8f * std::sin(fall), s.halfWidth * std::sin(fall) * 0.8f, 0}) *
                          roll(-flop * fall);
        const vec2 spot(at.x, at.z);
        const float scale = s.bones * size;

        const float stain = smooth01((age - 10) / 60);
        for (int i = 0; i < 3; ++i) {
            const vec2 o(vary(e, 10 + i) - 0.5f, vary(e, 20 + i) - 0.5f);
            const vec2 p = spot + o * 0.45f * scale;
            c.out.decals.push_back({{p.x, c.ground(p) + 0.02f, p.y}, (0.24f + 0.1f * vary(e, 30 + i)) * scale * (0.5f + 0.5f * stain),
                                    {0.17f, 0.045f, 0.025f, 0.6f * stain}, Puff, vary(e, 40 + i) * kTau, vary(e, 50 + i), 1});
        }

        if (flesh > 0.01f) {
            Pose q;
            q.headPitch = e.was == Type::Mammoth ? -0.15f * k : 0.25f * k;
            q.headYaw = flop * 0.3f * k;
            q.tailLift = 0.3f;
            // a shrinking body, darker as it is cut up
            const float bright = 1 - 0.3f * (1 - left);
            q.girth = 0.75f + 0.25f * smooth01((left - 0.55f) / 0.45f);
            const mat4 head = figure(c, e, s, q, root, 0, 0, s.stride, Gait::Walk, bright, flesh, k > 0.4f);
            if (e.was == Type::Mammoth) trunk(c, head, place(at, yaw, size), 0, 0, 0, 0, q, e, bright, flesh, k > 0.5f);
        }
        if (flesh < 0.99f)
            c.out.add(M::Ribcage, instance(place(at, yaw, scale), {1, 1, 1, 1 - flesh}));

        const bool down = age >= 14;
        if (down && !mem.lying && age < 24) dust(c, at + vec3(0, 0.05f, 0), 0.14f * std::sqrt(scale), 8);
        mem.lying = down;

        if (age > 200 && c.snow < 0.5f)
            for (int i = 0; i < 5; ++i) {
                const float f = static_cast<float>(i);
                const float a = c.time * (2.1f + 0.5f * f) * (i % 2 ? 1.0f : -1.0f) + f * 1.3f;
                const float r = (0.16f + 0.05f * f) * std::sqrt(scale);
                const vec3 fly = at + vec3(std::cos(a) * r, 0.28f * std::sqrt(scale) + 0.1f * std::sin(a * 2.3f + f), std::sin(a) * r);
                c.out.particles.push_back({fly, 0.016f, {0.03f, 0.025f, 0.02f, 0.9f}, Puff, a, 0.2f * f, 0});
            }
    }

    std::unordered_map<uint32_t, Memory> memory_;
    uint32_t frame_ = 0;
};
}  // namespace
std::unique_ptr<Part> makeBeasts() { return std::make_unique<Beasts>(); }
}  // namespace game
