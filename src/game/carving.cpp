#include "game/carving.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace game {
using engine::hash01, engine::Clay, engine::Skin;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>(), kGolden = 2.39996f;
float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 stray(uint32_t n) { return {hash01(n) * 2 - 1, hash01(n + 1) * 2 - 1, hash01(n + 2) * 2 - 1}; }
vec3 spot(const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); }
}  // namespace

// --- stone ---------------------------------------------------------------------------------------

float lumps(vec3 p, uint32_t seed) {
    const float a = hash01(seed) * 6, b = hash01(seed + 1) * 6, c = hash01(seed + 2) * 6;
    return (std::sin(p.x * 5.1f + a + std::sin(p.y * 3.7f + b) * 1.3f) + std::sin(p.y * 6.3f + c + std::sin(p.z * 4.3f + a)) + std::sin(p.z * 5.7f + b + std::sin(p.x * 4.9f + c) * 1.2f)) / 3;
}

// A block broken out of the living rock, its corners split off and its edges worn by frost and wind.
Rock::Rock(const Stone& s) : s_(s) {
    for (int k = 0; k < 3; ++k)
        for (float way : {-1.0f, 1.0f}) {
            const uint32_t h = s.seed * 131 + static_cast<uint32_t>(k * 2 + (way > 0));
            vec3 n = stray(h) * 0.16f;
            n[k] = way;
            faces_.push_back({glm::normalize(n), s.half[k] * (0.92f + 0.14f * hash01(h + 9))});
        }
    for (int i = 0; i < s.faces; ++i) {
        const uint32_t h = s.seed * 977 + static_cast<uint32_t>(i) * 11;
        const float y = 1 - 1.8f * (static_cast<float>(i) + 0.5f) / static_cast<float>(s.faces), a = static_cast<float>(i) * kGolden + hash01(h) * 1.5f;
        const vec3 n = glm::normalize(vec3(std::cos(a) * std::sqrt(1 - y * y), y, std::sin(a) * std::sqrt(1 - y * y)) + stray(h + 1) * 0.3f);
        faces_.push_back({n, glm::length(n * s.half) * (0.90f + 0.26f * hash01(h + 5))});       // that far out lies the ellipsoid inside; the corners lie further
    }
    back_ = glm::transpose(glm::mat3(glm::rotate(glm::rotate(mat4(1), s.yaw, vec3(0, 1, 0)), s.tip, vec3(1, 0, 0.3f))));
}

float Rock::operator()(vec3 w) const {
    const vec3 p = back_ * (w - s_.at);
    float hard = -1e3f, soft = 0;
    const float k = 1 / std::max(s_.round, 0.01f);
    for (const Face& f : faces_) hard = std::max(hard, glm::dot(p, f.n) - f.d);
    for (const Face& f : faces_) soft += std::exp((glm::dot(p, f.n) - f.d - hard) * k);
    float d = hard + std::log(soft) / k + lumps(p * 1.3f, s_.seed) * s_.rough + lumps(vec3(p.z, p.x, p.y) * 3.1f, s_.seed + 5) * s_.rough * 0.45f;
    if (s_.beds > 0) {
        const float layer = (p.y + lumps(p, s_.seed + 9) * 0.03f) * 11 + s_.at.y * 3;
        d += s_.beds * (0.5f + 0.5f * std::sin(layer)) * (0.4f + 0.6f * hash01(static_cast<uint32_t>(std::floor(layer / kTau + 40)) + s_.seed));
    }
    return d;
}

void carve(MeshBuilder& b, const std::function<float(vec3)>& dist, vec3 lo, vec3 hi, float cell, const std::function<vec3(vec3, vec3)>& shade) {
    Skin skin;
    engine::cover(skin, {}, lo, hi, cell, [&](vec3 p, float) { return dist(p); });
    std::vector<vec3> points, colors;
    for (const auto& v : skin.v) {
        points.push_back(v.pos);
        vec3 c(0.62f + 0.38f * static_cast<float>(v.color[3]) / 255);
        if (shade) c *= shade(v.pos, glm::normalize(vec3(v.normal[0], v.normal[1], v.normal[2])));
        colors.push_back(c);
    }
    b.skin(points, skin.i, colors);
}

void stone(MeshBuilder& b, const Stone& s, float cell) {
    const Rock rock(s);
    const vec3 size(glm::length(s.half) * 1.12f + 0.05f);
    b.of(Matter::Rock).color(s.color);
    carve(b, rock, s.at - size, s.at + size, cell);
}

void rubble(MeshBuilder& b, vec3 at, vec3 r, uint32_t seed, uint32_t rgb) {
    const float least = std::min({r.x, r.y, r.z});
    stone(b, {at, r, hash01(seed) * kTau, jitter(seed + 1, 0.2f), least * 0.16f, 9, 0, least * 0.07f, rgb, seed * 3 + 1}, std::max(glm::length(r) * 0.17f, 0.012f));
}

// Flint as it lies in chalk: a knobbly nodule with a pale rind, broken open to the black glass inside.
void nodule(MeshBuilder& b, vec3 at, float r, vec3 broken, uint32_t seed) {
    const vec3 cut = glm::normalize(broken);
    auto dist = [&](vec3 w) {
        const vec3 p = w - at;
        const float body = glm::length(p * vec3(0.86f, 1.18f, 1.0f)) - r * (1 + 0.20f * lumps(p * (0.55f / r), seed));
        const float face = glm::dot(p, cut) - r * 0.30f + 0.10f * r * std::sin(glm::length(p - cut * r * 0.3f - vec3(r * 0.5f, r * 0.4f, 0)) * 22 / (r * 8));       // the shell-like break
        return std::max(body, face);
    };
    b.of(Matter::Flint).color(0xc9c2b2);
    carve(b, dist, at - vec3(r * 1.5f), at + vec3(r * 1.5f), r * 0.16f, [&](vec3, vec3 n) { return glm::dot(n, cut) > 0.72f ? vec3(0.335f, 0.355f, 0.400f) : vec3(0.92f, 0.90f, 0.84f); });
}

// Flake after flake struck off along both edges, until what is left is all edge.
void biface(MeshBuilder& b, const std::vector<vec3>& ridge, vec3 across, const std::vector<float>& wide, float thick, uint32_t seed) {
    across = glm::normalize(across);
    const int rows = static_cast<int>(ridge.size() - 1) * 4;
    const float most = *std::max_element(wide.begin(), wide.end());
    struct Row { vec3 at, out; float w; };
    auto row = [&](int i) {
        const float t = static_cast<float>(i) / 4;
        const auto k = std::min(static_cast<size_t>(t), ridge.size() - 2);
        const float f = t - static_cast<float>(k);
        const vec3 way = glm::normalize(ridge[k + 1] - ridge[k]);
        return Row{glm::mix(ridge[k], ridge[k + 1], f), glm::normalize(glm::cross(across, way)), glm::mix(wide[k], wide[k + 1], f)};
    };
    auto at = [&](int i, int j, float face) {        // j: -2..2 from edge to edge
        const Row r = row(i);
        const uint32_t h = seed * 97 + static_cast<uint32_t>(i * 11 + j + 2) + (face > 0 ? 500u : 0u);
        const bool edge = std::abs(j) == 2;
        const float x = static_cast<float>(j) * 0.5f * r.w * (edge ? 1.0f - 0.10f * static_cast<float>(i % 2) - 0.05f * hash01(seed * 97 + static_cast<uint32_t>(i * 11 + j + 2)) : 1 + jitter(h, 0.22f));
        const float high = edge ? 0 : (j ? 0.62f : 1.0f) * (1 + jitter(h + 3, 0.30f)) * thick * std::sqrt(r.w / most);
        return r.at + across * x + r.out * (face * high);
    };
    b.of(Matter::Flint).color(0x3f4148).flat(true);
    for (int i = 0; i < rows; ++i)
        for (int j = -2; j < 2; ++j)
            for (const float face : {1.0f, -1.0f}) {
                const vec3 p = at(i, j, face), q = at(i, j + 1, face), r = at(i + 1, j + 1, face), s = at(i + 1, j, face);
                if (face > 0) b.quad(p, q, r, s);
                else b.quad(p, s, r, q);
            }
    b.flat(false);
}

// --- wood, cord and bone -------------------------------------------------------------------------

void pole(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, bool peeled, int sides) {
    const auto h = static_cast<uint32_t>(std::abs(from.x * 913 + from.z * 571 + to.y * 337 + to.x * 131)) + 1;
    const float bend = glm::distance(from, to) * 0.022f;
    const vec3 a = glm::mix(from, to, 0.35f) + stray(h) * bend, c = glm::mix(from, to, 0.7f) + stray(h + 3) * bend;
    b.of(peeled ? Matter::Wood : Matter::Bark).color(peeled ? (h % 2 ? 0x9a7f5e : 0x8b7253) : (h % 2 ? 0x6b5848 : 0x7a6552)).bough({from, a, c, to}, {r0, glm::mix(r0, r1, 0.3f) * 1.02f, glm::mix(r0, r1, 0.7f), r1}, sides, 2);
}

void billet(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, int sides, uint32_t bark) {
    b.of(Matter::Bark).color(bark).bough({from, glm::mix(from, to, 0.4f) + vec3(0, 0.006f, 0.004f), to}, {r0, (r0 + r1) * 0.5f, r1}, sides, 2);
    const vec3 way = glm::normalize(to - from);
    for (const auto& [at, out, r] : {std::tuple{from, -way, r0}, std::tuple{to, way, r1}}) {
        b.of(Matter::Wood).color(0xb8946a).tube({at - out * 0.01f, at + out * 0.004f}, {r * 0.86f, r * 0.84f}, sides);
        b.color(0x8a6844).tube({at, at + out * 0.007f}, {r * 0.34f, r * 0.32f}, 7);
    }
}

void cord(MeshBuilder& b, const std::vector<vec3>& along, float r, uint32_t rgb) {
    b.of(Matter::Cord).color(rgb).bough(along, std::vector<float>(along.size(), r), 4, 2);
}

void lashing(MeshBuilder& b, vec3 at, vec3 axis, float r) {
    axis = glm::normalize(axis);
    const vec3 side = glm::normalize(glm::cross(axis, std::abs(axis.y) > 0.8f ? vec3(1, 0, 0) : vec3(0, 1, 0)));
    b.of(Matter::Cord).color(0x4e3a29).tube({at - axis * r * 0.75f, at - axis * r * 0.5f, at + axis * r * 0.5f, at + axis * r * 0.75f}, {r * 0.86f, r * 1.06f, r * 1.04f, r * 0.84f}, 9);
    b.color(0x5c4632).tube({at - side * r * 1.0f - axis * r * 0.7f, at + axis * r * 0.05f, at + side * r * 1.0f + axis * r * 0.7f}, {r * 0.55f, r * 1.12f, r * 0.55f}, 8);
    cord(b, {at + side * r * 0.9f, at + side * r * 1.4f - vec3(0, r * 0.9f, 0), at + side * r * 1.35f - vec3(0, r * 2.4f, 0)}, r * 0.11f);         // the loose end
}

void longBone(MeshBuilder& b, vec3 from, vec3 to, float r, uint32_t rgb) {
    const vec3 way = glm::normalize(to - from), side = glm::normalize(glm::cross(way, std::abs(way.y) > 0.8f ? vec3(1, 0, 0) : vec3(0, 1, 0)));
    b.of(Matter::Bone).color(rgb).bough({from, glm::mix(from, to, 0.12f), glm::mix(from, to, 0.45f) + side * r * 0.25f, glm::mix(from, to, 0.86f), to}, {r * 1.25f, r * 0.92f, r * 0.62f, r * 0.86f, r * 1.2f}, 8, 2);
    b.blob(from + side * r * 0.62f, vec3(r * 0.92f), 0.08f, 5, 8, 3).blob(from - side * r * 0.62f, vec3(r * 0.86f), 0.08f, 5, 8, 4);
    b.blob(to + side * r * 0.55f, vec3(r * 0.98f), 0.10f, 5, 8, 5).blob(to - side * r * 0.70f, vec3(r * 0.74f), 0.08f, 5, 8, 6);
}

void tusk(MeshBuilder& b, const std::vector<vec3>& along, float r) {
    std::vector<float> radii;
    for (size_t i = 0; i < along.size(); ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(along.size() - 1);
        radii.push_back(r * std::max(std::sqrt(1 - t * t * 0.995f) * (0.94f + 0.10f * std::sin(t * 4)), 0.05f));
    }
    b.of(Matter::Bone).color(0xc4b28c).bough(along, radii, 12, 5);
}

void antler(MeshBuilder& b, const mat4& m, float side, float size) {      // of a reindeer: a long beam back and up, a shovel over the brow
    auto at = [&](float x, float y, float z) { return spot(m, vec3(x * side, y, z) * size); };
    b.of(Matter::Bone).color(0xa89272);
    b.bough({at(0, 0, 0), at(0.10f, 0.14f, -0.16f), at(0.22f, 0.36f, -0.26f), at(0.30f, 0.62f, -0.16f), at(0.27f, 0.84f, 0.04f)}, {0.040f * size, 0.034f * size, 0.028f * size, 0.022f * size, 0.007f * size}, 7, 3);
    b.bough({at(0.02f, 0.03f, -0.02f), at(0.03f, 0.08f, 0.14f), at(0.02f, 0.17f, 0.27f)}, {0.024f * size, 0.022f * size, 0.007f * size}, 6, 3);
    b.bough({at(0.02f, 0.10f, 0.17f), at(-0.02f, 0.18f, 0.20f), at(-0.05f, 0.25f, 0.19f)}, {0.016f * size, 0.013f * size, 0.004f * size}, 5, 2);
    b.bough({at(0.11f, 0.16f, -0.18f), at(0.17f, 0.24f, -0.02f), at(0.20f, 0.38f, 0.08f)}, {0.024f * size, 0.018f * size, 0.005f * size}, 6, 3);
    b.bough({at(0.24f, 0.42f, -0.25f), at(0.27f, 0.50f, -0.38f), at(0.26f, 0.60f, -0.44f)}, {0.018f * size, 0.013f * size, 0.004f * size}, 5, 2);
    b.bough({at(0.30f, 0.62f, -0.16f), at(0.36f, 0.76f, -0.18f), at(0.38f, 0.88f, -0.14f)}, {0.017f * size, 0.012f * size, 0.004f * size}, 5, 2);
    b.bough({at(0.29f, 0.74f, -0.05f), at(0.31f, 0.86f, -0.02f), at(0.30f, 0.98f, 0.03f)}, {0.014f * size, 0.010f * size, 0.003f * size}, 5, 2);
}

void jaw(MeshBuilder& b, const mat4& m, uint32_t rgb) {
    const float size = glm::length(vec3(m[0]));
    auto at = [&](float x, float y, float z) { return spot(m, {x, y, z}); };
    b.of(Matter::Bone).color(rgb);
    for (float s : {-1.0f, 1.0f}) {
        b.bough({at(0, -0.02f, 0.03f), at(s * 0.055f, 0.03f, 0.02f), at(s * 0.115f, 0.13f, 0), at(s * 0.155f, 0.25f, -0.03f), at(s * 0.175f, 0.36f, -0.09f), at(s * 0.170f, 0.41f, -0.15f)},
                {0.030f * size, 0.052f * size, 0.062f * size, 0.056f * size, 0.040f * size, 0.026f * size}, 8, 2);
        b.blob(at(s * 0.095f, 0.16f, 0.055f), vec3(0.030f, 0.062f, 0.024f) * size, 0.12f, 4, 7, 7);      // the great grinding tooth
    }
}

// A skull kneaded out of clay, see sculpt.h: brows, sockets, snout.
void skull(MeshBuilder& b, Head whose, const mat4& m) {
    Clay k;
    std::vector<std::pair<vec3, vec3>> hollows;        // on the left; the right is its mirror
    float reach = 0.4f, cell = 0.022f;
    switch (whose) {
        case Head::Reindeer:
        case Head::Horse: {
            const float w = whose == Head::Horse ? 1.12f : 1.0f;
            k.melt(0.030f);
            k.ball({0, 0.030f, -0.030f}, {0.070f * w, 0.060f, 0.085f});
            k.limb({0, 0.020f, 0.02f}, {0, -0.040f, 0.255f}, 0.058f * w, 0.026f * w);
            k.limb({0, -0.030f, 0.10f}, {0, -0.052f, 0.235f}, 0.040f, 0.022f);
            k.both([&] { k.limb({0.058f * w, 0.012f, 0.0f}, {0.048f * w, 0.002f, 0.10f}, 0.018f, 0.014f); k.ball({0.052f, 0.075f, -0.030f}, {0.022f, 0.024f, 0.022f}); });
            hollows = {{{0.070f * w, 0.026f, 0.045f}, {0.026f, 0.026f, 0.028f}}, {{0.006f, -0.002f, 0.245f}, {0.016f, 0.017f, 0.036f}}};
            reach = 0.30f, cell = 0.011f;
            break;
        }
        case Head::Bear:
            k.melt(0.030f);
            k.ball({0, 0.045f, -0.045f}, {0.082f, 0.080f, 0.125f});
            k.ball({0, 0.090f, 0.030f}, {0.062f, 0.048f, 0.055f});                  // the steep forehead of the cave bear
            k.limb({0, 0.112f, -0.02f}, {0, 0.090f, -0.165f}, 0.016f, 0.014f);      // the crest its jaws pulled on
            k.limb({0, 0.026f, 0.07f}, {0, -0.002f, 0.215f}, 0.056f, 0.046f);
            k.both([&] {
                k.limb({0.050f, -0.002f, 0.10f}, {0.112f, -0.004f, 0.035f}, 0.022f, 0.014f), k.limb({0.112f, -0.004f, 0.035f}, {0.086f, 0.010f, -0.075f}, 0.014f, 0.016f);
                k.limb({0.046f, 0.072f, 0.075f}, {0.074f, 0.060f, 0.052f}, 0.014f, 0.007f);
                k.limb({0.034f, -0.022f, 0.10f}, {0.030f, -0.034f, 0.205f}, 0.018f, 0.018f);
            });
            k.melt(0.004f);
            k.both([&] {
                k.limb({0.031f, -0.030f, 0.226f}, {0.035f, -0.098f, 0.226f}, 0.015f, 0.004f);
                for (float z : {0.105f, 0.135f, 0.165f}) k.ball({0.036f, -0.046f, z}, {0.012f, 0.014f, 0.013f});
                k.ball({0.010f, -0.040f, 0.248f}, {0.008f, 0.014f, 0.007f});
            });
            hollows = {{{0.060f, 0.046f, 0.098f}, {0.022f, 0.021f, 0.030f}}, {{0.086f, 0.030f, 0.010f}, {0.016f, 0.036f, 0.050f}}, {{0.000f, 0.030f, 0.246f}, {0.024f, 0.022f, 0.034f}}};
            reach = 0.31f, cell = 0.0105f;
            break;
        case Head::Mammoth:
            k.melt(0.060f);
            k.ball({0, 0.320f, -0.075f}, {0.165f, 0.125f, 0.115f});                 // a high crown, mostly air
            k.ball({0, 0.140f, -0.050f}, {0.195f, 0.200f, 0.130f});
            k.both([&] {
                k.ball({0.185f, 0.060f, -0.075f}, {0.090f, 0.125f, 0.085f});
                k.limb({0.120f, 0.050f, 0.050f}, {0.150f, -0.340f, 0.185f}, 0.092f, 0.092f);                    // what the tusks grew out of
            });
            k.melt(0.022f);
            k.both([&] {
                k.limb({0.120f, 0.120f, 0.085f}, {0.262f, 0.075f, 0.020f}, 0.034f, 0.026f);                      // a ledge over each eye
                k.limb({0.262f, 0.075f, 0.020f}, {0.262f, -0.040f, 0.000f}, 0.024f, 0.022f), k.limb({0.262f, -0.060f, 0.005f}, {0.215f, -0.085f, -0.110f}, 0.024f, 0.028f);
                k.limb({0.110f, -0.120f, -0.010f}, {0.110f, -0.215f, 0.020f}, 0.048f, 0.040f);                    // grinding teeth, behind
            });
            k.melt(0.030f);
            k.cutLimb({0, -0.05f, 0.20f}, {0, -0.42f, 0.34f}, 0.030f, 0.056f);       // the cleft between them
            k.cutBall({0, 0.265f, 0.115f}, {0.105f, 0.085f, 0.045f});               // the brow is dished
            hollows = {{{0.060f, 0.085f, 0.128f}, {0.075f, 0.030f, 0.065f}},        // where the trunk was: men have seen one eye in it
                       {{0.238f, 0.012f, 0.028f}, {0.046f, 0.042f, 0.060f}}, {{0.156f, -0.415f, 0.212f}, {0.062f, 0.075f, 0.062f}}};
            reach = 0.54f, cell = 0.023f;
            break;
    }
    k.melt(0.008f);
    k.both([&] { for (const auto& [at, r] : hollows) k.cutBall(at, r); });
    b.transform(m).of(Matter::Bone).color(whose == Head::Mammoth ? 0xc4b695 : 0xd2c6a8);
    carve(b, [&](vec3 p) { return k.dist(p); }, vec3(-reach), vec3(reach), cell, [&](vec3 p, vec3) {
        float dark = 0;
        for (const auto& [at, r] : hollows) dark = std::max(dark, glm::smoothstep(1.22f, 0.90f, glm::length((vec3(std::abs(p.x), p.y, p.z) - at) / r)));
        return glm::mix(vec3(1), vec3(0.16f, 0.12f, 0.10f), dark);
    });
    b.transform(mat4(1));
}

// --- hides ---------------------------------------------------------------------------------------

uint32_t hideTone(uint32_t seed) {
    constexpr uint32_t tones[] = {0x8f7657, 0x7a6248, 0x9c8463, 0x6b543e, 0x866a4b, 0xa58c6a};
    return tones[static_cast<size_t>(hash01(seed * 7 + 3) * 6)];
}
uint32_t furTone(uint32_t seed) {
    constexpr uint32_t tones[] = {0x6e5b49, 0x86735c, 0x57483b, 0x9a8a72, 0x65513f};
    return tones[static_cast<size_t>(hash01(seed * 5 + 1) * 5)];
}

vec3 outward(const Chart& c, vec2 p) {
    constexpr float e = 0.012f;
    const vec3 n = glm::cross(c(p + vec2(e, 0)) - c(p - vec2(e, 0)), c(p + vec2(0, e)) - c(p - vec2(0, e)));
    return glm::length(n) > 1e-9f ? glm::normalize(n) : vec3(0, 1, 0);
}
Chart facing(vec3 at, vec3 n) {
    n = glm::normalize(n);
    const vec3 right = glm::normalize(glm::cross(std::abs(n.y) > 0.95f ? vec3(0, 0, -1) : vec3(0, 1, 0), n)), up = glm::cross(n, right);
    return [=](vec2 p) { return at + right * p.x + up * p.y; };
}
Chart lying(vec3 at, float yaw) {
    const vec3 right(std::cos(yaw), 0, std::sin(yaw)), up(right.z, 0, -right.x);
    return [=](vec2 p) { return at + right * p.x + up * p.y; };
}

Chart against(const Chart& flat, vec3 way, const std::function<float(vec3)>& dist) {
    return [=](vec2 p) {
        vec3 q = flat(p);
        float gone = 0;
        for (int i = 0; i < 48 && gone < 3; ++i) {
            const float d = dist(q);
            if (d < 0.002f) break;
            q += way * d * 0.8f, gone += d * 0.8f;
        }
        return q;
    };
}

void sheet(MeshBuilder& b, int nu, int nv, const std::function<vec3(float, float)>& at, const std::function<vec4(float, float)>& look, float thick) {
    const int w = nu + 1, h = nv + 1;
    std::vector<vec3> points, colors;
    std::vector<float> team;
    std::vector<uint32_t> tris;
    auto id = [&](int i, int j, int back = 0) { return static_cast<uint32_t>(back * w * h + j * w + i); };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(nu), v = static_cast<float>(j) / static_cast<float>(nv);
            const vec4 c = look(u, v);
            points.push_back(at(u, v)), colors.push_back(vec3(c)), team.push_back(c.a);
        }
    const size_t front = points.size();
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            auto p = [&](int x, int y) { return points[id(std::clamp(x, 0, nu), std::clamp(y, 0, nv))]; };
            const vec3 n = glm::cross(p(i + 1, j) - p(i - 1, j), p(i, j + 1) - p(i, j - 1));
            points.push_back(p(i, j) - (glm::length(n) > 1e-9f ? glm::normalize(n) : vec3(0)) * thick);
        }
    for (size_t i = 0; i < front; ++i) colors.push_back(colors[i] * 0.55f), team.push_back(0);
    auto quad = [&](uint32_t p, uint32_t q, uint32_t r, uint32_t s) { tris.insert(tris.end(), {p, q, r, p, r, s}); };
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            quad(id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1));
            quad(id(i, j, 1), id(i, j + 1, 1), id(i + 1, j + 1, 1), id(i + 1, j, 1));
        }
    for (int i = 0; i < nu; ++i) quad(id(i, 0, 1), id(i + 1, 0, 1), id(i + 1, 0), id(i, 0)), quad(id(i, nv), id(i + 1, nv), id(i + 1, nv, 1), id(i, nv, 1));
    for (int j = 0; j < nv; ++j) quad(id(0, j), id(0, j + 1), id(0, j + 1, 1), id(0, j, 1)), quad(id(nu, j, 1), id(nu, j + 1, 1), id(nu, j + 1), id(nu, j));
    b.skin(points, tris, colors, team);
}

// The whole skin of an animal, as it came off: a waist, four legs, a neck; its edges have dried and curl.
void pelt(MeshBuilder& b, const Chart& c, const Pelt& p) {
    const float cs = std::cos(p.turn), sn = std::sin(p.turn);
    auto flat = [&](float u, float v) {
        const float s = u * 2 - 1, t = v * 2 - 1, legs = std::exp(-std::pow((std::abs(t) - 0.74f) / 0.24f, 2.0f));
        const uint32_t h = p.seed * 57 + static_cast<uint32_t>(v * 40) * 3 + (s > 0 ? 1u : 0u);
        const float wide = p.half.x * (0.74f + 0.30f * legs + 0.05f * std::sin(t * 8 + static_cast<float>(p.seed)) + jitter(h, 0.035f));
        const float neck = std::exp(-std::pow(s / 0.34f, 2.0f)) * glm::smoothstep(0.6f, 1.0f, std::abs(t)) * (t > 0 ? 0.14f : 0.07f);
        const vec2 q(s * wide, p.half.y * t * (0.92f + neck - 0.07f * (1 - legs) + jitter(p.seed * 31 + static_cast<uint32_t>(u * 40), 0.025f)));
        return p.at + vec2(q.x * cs - q.y * sn, q.x * sn + q.y * cs);
    };
    b.of(p.fur ? Matter::Pelt : Matter::Hide).color(p.color);
    sheet(b, p.cells, p.cells + 2, [&](float u, float v) {
        const vec2 q = flat(u, v);
        const float edge = std::max(std::abs(u * 2 - 1), std::abs(v * 2 - 1)), e2 = edge * edge * edge * edge;
        const float loose = p.fur ? 0.016f : 0.010f;
        return c(q) + outward(c, q) * (p.lift + loose * e2 * (v > 0.55f ? 0.15f : 1.0f) * (0.4f + 1.2f * hash01(p.seed * 91 + static_cast<uint32_t>(u * 30 + v * 700))) + 0.005f * lumps(vec3(q * 2.6f, static_cast<float>(p.seed)), p.seed));
    }, [&](float u, float v) {
        const float s = std::abs(u * 2 - 1), t = std::abs(v * 2 - 1), edge = std::max(s, t);
        vec3 tone(1 - 0.32f * glm::smoothstep(0.72f, 1.0f, edge));
        if (p.fur) tone *= glm::mix(vec3(0.66f, 0.62f, 0.60f), vec3(1.18f, 1.15f, 1.10f), glm::smoothstep(0.05f, 0.75f, s));        // dark along the back, pale at the belly
        else tone *= 0.92f + 0.16f * hash01(p.seed * 13 + static_cast<uint32_t>(u * 6) + static_cast<uint32_t>(v * 6) * 7);
        return vec4(tone, p.dye * (1 - 0.6f * glm::smoothstep(0.55f, 1.0f, edge)));
    }, p.fur ? 0.020f : 0.010f);
    if (!p.fur) return;
    const int locks = static_cast<int>(48 * (p.half.x + p.half.y) / 0.7f);        // its long hair hangs over the edge
    for (int i = 0; i < locks; ++i) {
        const uint32_t h = p.seed * 311 + static_cast<uint32_t>(i) * 3;
        const float a = kTau * (static_cast<float>(i) + hash01(h)) / static_cast<float>(locks), m = std::max(std::abs(std::cos(a)), std::abs(std::sin(a)));
        const vec2 at(0.5f + 0.5f * std::cos(a) / m, 0.5f + 0.5f * std::sin(a) / m);
        const vec2 q = flat(at.x, at.y), in = flat(glm::mix(at.x, 0.5f, 0.12f), glm::mix(at.y, 0.5f, 0.12f));
        const vec2 way = glm::normalize(q - in + vec2(0, -0.02f)) * (0.045f + 0.04f * hash01(h + 1));
        const vec3 n = outward(c, q) * (p.lift + 0.006f);
        const glm::uvec3 rgb((p.color >> 16 & 255u), (p.color >> 8 & 255u), (p.color & 255u));
        const float shade = 0.55f + 0.35f * hash01(h + 2);
        const glm::uvec3 dark(vec3(rgb) * shade);
        b.color(dark.r << 16 | dark.g << 8 | dark.b).leaf(c(in) + n, c(q + way) + n * 0.6f, 0.017f);
    }
}

void sewn(MeshBuilder& b, const Chart& c, vec2 from, vec2 to, float lift, float every) {
    const vec2 along = glm::normalize(to - from), across = vec2(-along.y, along.x) * 0.026f;
    const int n = std::max(static_cast<int>(glm::distance(from, to) / every), 1);
    b.of(Matter::Cord).color(0x3e2d20);
    for (int i = 0; i < n; ++i) {
        const vec2 p = glm::mix(from, to, (static_cast<float>(i) + 0.5f) / static_cast<float>(n)), a = p - across - along * 0.010f, z = p + across + along * 0.010f;
        const vec3 out = outward(c, p);
        b.tube({c(a) + out * (lift - 0.006f), c(p) + out * (lift + 0.010f), c(z) + out * (lift - 0.006f)}, {0.0055f, 0.0065f, 0.0055f}, 3);
    }
}

void painted(MeshBuilder& b, const Chart& c, vec2 at, float size, int glyph, float turn, float lift) {
    constexpr int n = 5;
    const float cs = std::cos(turn) * size, sn = std::sin(turn) * size;
    auto on = [&](int i, int j) {
        const vec2 q(static_cast<float>(i) / n - 0.5f, static_cast<float>(j) / n - 0.5f), p = at + vec2(q.x * cs - q.y * sn, q.x * sn + q.y * cs);
        return c(p) + outward(c, p) * lift;
    };
    b.color(0x9c3a22).team(1).glyph(glyph);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const float u0 = static_cast<float>(i) / n, u1 = static_cast<float>(i + 1) / n, v0 = static_cast<float>(j) / n, v1 = static_cast<float>(j + 1) / n;
            b.corner(on(i, j), on(i + 1, j), on(i + 1, j + 1), {u0, v0, u1, v0}, {u1, v1});
            b.corner(on(i, j), on(i + 1, j + 1), on(i, j + 1), {u0, v0, u1, v1}, {u0, v1});
        }
    b.team(0).of(Matter::Plain);
}

}  // namespace game
