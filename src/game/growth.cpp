// The shapes of what grows and lies about: spruces, birches, bushes, reeds, grass and stones.
// Leaves are cards which the shader cuts out (see matter.glsl); stone is sculpted like flesh, only harder.
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "engine/sculpt.h"
#include "game/models.h"

namespace game {
using engine::hash01, engine::Matter, engine::MeshBuilder;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kTau = glm::two_pi<float>(), kGolden = 2.39996f;

vec3 polar(float angle, float radius, float y) { return {std::cos(angle) * radius, y, std::sin(angle) * radius}; }
float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 stray(uint32_t n) { return {hash01(n) * 2 - 1, hash01(n + 1) * 2 - 1, hash01(n + 2) * 2 - 1}; }

struct Dice {               // a new number every time
    uint32_t n;
    float operator()() { return hash01(n++); }
    float operator()(float a, float b) { return glm::mix(a, b, hash01(n++)); }
    uint32_t of(uint32_t count) { return static_cast<uint32_t>(hash01(n++) * static_cast<float>(count)) % count; }
};

// --- trees ---------------------------------------------------------------------------------------

// An old spruce of a cold land: narrow, ragged, its boughs hanging under years of snow and lifting again at their ends.
void spruce(MeshBuilder& b, bool fine) {
    constexpr uint32_t greens[] = {0x3c4a34, 0x46513a, 0x334032, 0x4e5638, 0x3a4836};
    const int tiers = fine ? 17 : 11;
    Dice d{11};
    b.of(Matter::Needle);
    for (int t = 0; t < tiers; ++t) {
        const float v = static_cast<float>(t) / static_cast<float>(tiers - 1), y = glm::mix(0.52f, 3.20f, std::pow(v, 0.94f));
        const float r = glm::mix(0.80f, 0.12f, std::pow(v, 0.80f)) * d(0.84f, 1.14f), lean = 0.035f * std::sin(static_cast<float>(t) * 1.9f);
        const int boughs = (fine ? 8 : 6) - (v > 0.75f ? 2 : 0);
        b.wind(0.04f + 0.10f * y, 0.05f + 0.22f * y);
        for (int i = 0; i < boughs; ++i) {
            const float a = kTau * (static_cast<float>(i) + d(-0.3f, 0.3f)) / static_cast<float>(boughs) + static_cast<float>(t) * 0.9f;
            const float len = r * d(0.72f, 1.22f), sag = len * d(0.30f, 0.52f) * (1 - 0.45f * v), wide = (0.13f + 0.20f * len) * (fine ? 1.0f : 1.35f);
            const vec3 axis(lean, y + d(-0.06f, 0.06f), 0), root = axis + polar(a, 0.015f, 0.06f), tip = axis + polar(a, len, -sag), side = polar(a + kTau / 4, wide, 0);
            b.around(axis + vec3(0, -0.16f, 0), len * 0.95f, 0.72f).color(greens[d.of(5)]);
            b.card(root, tip, side + vec3(0, jitter(d.n++, 0.035f), 0), wide * 0.42f, -0.10f * len);
            if (!fine || v > 0.86f) continue;
            for (float s : {-1.0f, 1.0f}) {     // twigs hanging from it on both sides
                const float at = d(0.34f, 0.58f), turn = a + s * d(0.45f, 0.85f), l = len * d(0.40f, 0.58f);
                const vec3 from = glm::mix(root, tip, at) + vec3(0, -0.03f * len, 0);
                b.color(greens[d.of(5)]).card(from, from + polar(turn, l, -l * d(0.35f, 0.75f)), polar(turn + kTau / 4, wide * 0.62f, 0), wide * 0.30f, -0.05f * l);
            }
        }
    }
    // the leader and its last few shoots
    const vec3 top(0.05f, kPineTop, 0), below(0.035f, 3.02f, 0);
    b.around(below, 0.4f, 0.4f).color(0x4e5838).wind(0.7f, 0.85f);
    for (int i = 0; i < 3; ++i) b.card(below, top, polar(static_cast<float>(i) * kTau / 6, 0.075f, 0), 0, 0);
    b.around(vec3(0), 0, 0).wind(0, 0);
}

void boughs(MeshBuilder& b, const std::vector<std::vector<vec3>>& all, float thick) {      // each tapers from `thick` to nothing
    for (const auto& s : all) {
        std::vector<float> r;
        const float base = thick * (0.7f + 0.3f * hash01(static_cast<uint32_t>(s[0].y * 977)));
        for (size_t i = 0; i < s.size(); ++i) r.push_back(base * (1 - 0.88f * static_cast<float>(i) / static_cast<float>(s.size() - 1)));
        b.bough(s, r, thick > 0.03f ? 6 : 4, 3);
    }
}

// Leaves on their twigs, filling a ball of air more densely towards its skin.
void leaves(MeshBuilder& b, vec3 at, vec3 r, int n, float size, const uint32_t* tones, uint32_t count, uint32_t seed, float hang = 0.4f) {
    Dice d{seed};
    b.of(Matter::Spray).around(at - vec3(0, r.y * 0.25f, 0), std::max(r.x, r.y) * 1.15f, 0.78f);
    for (int i = 0; i < n; ++i) {
        const float a = static_cast<float>(i) * kGolden, y = 1 - 2 * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        const vec3 out = vec3(std::cos(a) * std::sqrt(1 - y * y), y, std::sin(a) * std::sqrt(1 - y * y));
        const vec3 p = at + out * r * d(0.35f, 0.92f), way = glm::normalize(out + stray(d.n) * 0.7f - vec3(0, hang, 0));
        d.n += 3;
        const float l = size * d(0.75f, 1.3f);
        vec3 side = glm::cross(way, glm::normalize(out + stray(d.n) * 0.8f));
        d.n += 3;
        side = glm::length(side) < 1e-3f ? vec3(1, 0, 0) : glm::normalize(side);
        b.color(tones[d.of(count)]).leaflet(p - way * l * 0.4f, p + way * l * 0.6f, side * l * 0.42f);
    }
    b.around(vec3(0), 0, 0);
}

struct Clump { vec3 at; float r; };
constexpr Clump kBirch[] = {{{0.04f, 2.18f, 0.00f}, 0.34f}, {{-0.37f, 1.66f, 0.12f}, 0.30f}, {{0.38f, 1.80f, -0.08f}, 0.29f}, {{-0.14f, 1.92f, -0.27f}, 0.27f},
                            {{0.14f, 2.54f, 0.05f}, 0.21f}, {{0.12f, 1.52f, 0.29f}, 0.23f}, {{-0.22f, 2.14f, 0.20f}, 0.22f}, {{0.26f, 2.14f, 0.20f}, 0.20f}};

void birchCrown(MeshBuilder& b, bool fine) {
    constexpr uint32_t rust[] = {0x8c7646, 0x9a8048, 0x75623e, 0xa48a52, 0x84703f, 0x946440};
    uint32_t seed = 3100;
    if (fine) {     // the fine twigs that carry them hang down
        b.of(Matter::Bark).color(0x3a2c26).wind(0.2f, 0.7f);
        for (const Clump& c : kBirch)
            for (uint32_t i = 0; i < 4; ++i) {
                const float a = hash01(seed += 3) * kTau;
                const vec3 from = c.at + polar(a, c.r * 0.15f, -c.r * 0.25f);
                b.tube({from, from + polar(a, c.r * 0.6f, c.r * 0.35f), from + polar(a + 0.3f, c.r * 1.02f, -c.r * 0.15f)}, {0.009f, 0.006f, 0.002f}, 3);
            }
    }
    b.wind(0.25f, 0.9f);
    for (const Clump& c : kBirch) leaves(b, c.at, {c.r, c.r * 0.80f, c.r}, fine ? 58 : 17, fine ? 0.19f : 0.33f, rust, 6, seed += 400);
    b.wind(0, 0);
}

void sculptTrees(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };

    // The stump is as wide at its top as the trunks are at their foot, and all their colours, so nothing shows where they meet.
    constexpr uint32_t kBark = 0x6e5a4a;
    b.of(Matter::Bark).color(kBark).bough({{0, -0.14f, 0}, {0, 0.02f, 0}, {0.004f, 0.16f, 0}, {0, kStumpTop, 0}}, {0.235f, 0.186f, 0.158f, 0.146f}, 11, 3);
    for (uint32_t i = 0; i < 6; ++i) {      // roots
        const float a = static_cast<float>(i) * 1.05f + jitter(i + 60, 0.3f), l = 0.30f + 0.16f * hash01(i + 70);
        b.bough({polar(a, 0.085f, 0.17f), polar(a + 0.1f, 0.19f, 0.035f), polar(a - 0.05f, l, -0.03f), polar(a - 0.15f, l + 0.12f, -0.10f)}, {0.060f, 0.056f, 0.034f, 0.012f}, 6, 3);
    }
    b.of(Matter::Wood).color(0xc09a66).lathe({{0.0f, 0.368f}, {0.07f, 0.362f}, {0.134f, kStumpTop - 0.002f}}, 11);
    b.color(0x86643e).lathe({{0.0f, 0.376f}, {0.046f, 0.370f}}, 9);
    done(M::Stump);

    b.of(Matter::Bark).color(kBark).bough({{0, -0.02f, 0}, {0.03f, 0.6f, 0.01f}, {-0.02f, 1.4f, -0.02f}, {0.035f, 2.3f, 0}, {0.04f, 3.3f, 0}}, {0.150f, 0.118f, 0.092f, 0.056f, 0.010f}, 10, 4);
    b.color(0x5c4c42);
    boughs(b, {{{0.02f, 0.24f, 0}, {0.16f, 0.26f, 0.08f}, {0.30f, 0.20f, 0.12f}}, {{0.0f, 0.36f, 0}, {-0.14f, 0.35f, 0.10f}, {-0.31f, 0.26f, 0.16f}},      // dead snags under the crown
               {{0.02f, 0.45f, 0}, {0.05f, 0.44f, -0.15f}, {0.09f, 0.34f, -0.34f}}, {{0.02f, 0.52f, 0}, {-0.10f, 0.52f, -0.12f}, {-0.26f, 0.44f, -0.20f}}}, 0.020f);
    done(M::PineTrunk);
    spruce(b, true);
    done(M::PineCrown);
    spruce(b, false);
    done(M::PineFar);

    const uint32_t kPale = 0xd8d2c6;
    b.of(Matter::Birch).color(kPale).bough({{0, -0.02f, 0}, {0.06f, 0.45f, 0.02f}, {-0.04f, 0.95f, 0}, {0.03f, 1.6f, 0}, {0.08f, 2.2f, 0.03f}, {0.12f, 2.7f, 0.04f}}, {0.149f, 0.100f, 0.080f, 0.050f, 0.022f, 0.004f}, 10, 4);
    b.color(0xb3aa9c);
    boughs(b, {{{0.03f, 0.75f, 0.01f}, {-0.16f, 1.12f, 0.07f}, {-0.30f, 1.48f, 0.10f}, {-0.40f, 1.76f, 0.13f}}, {{-0.03f, 0.98f, 0}, {0.16f, 1.32f, -0.05f}, {0.32f, 1.62f, -0.07f}, {0.44f, 1.92f, -0.10f}}}, 0.044f);
    b.color(0x7a6a5e);
    boughs(b, {{{0.0f, 1.25f, 0}, {-0.06f, 1.55f, -0.14f}, {-0.16f, 1.92f, -0.29f}}, {{-0.02f, 1.08f, 0}, {0.05f, 1.28f, 0.14f}, {0.13f, 1.52f, 0.31f}},
               {{0.03f, 1.55f, 0}, {-0.10f, 1.85f, 0.10f}, {-0.24f, 2.16f, 0.22f}}, {{0.04f, 1.65f, 0}, {0.16f, 1.90f, 0.10f}, {0.28f, 2.16f, 0.22f}}}, 0.026f);
    done(M::BirchTrunk);
    birchCrown(b, true);
    done(M::BirchCrown);
    birchCrown(b, false);
    done(M::BirchFar);

    b.of(Matter::Wood).color(0x8d8174).bough({{0, -0.02f, 0}, {0.09f, 0.42f, 0.02f}, {-0.07f, 0.85f, -0.03f}, {0.06f, 1.3f, 0.02f}, {-0.03f, 1.80f, 0}}, {0.149f, 0.104f, 0.080f, 0.050f, 0.004f}, 9, 4);
    boughs(b, {{{0.05f, 0.50f, 0}, {0.24f, 0.66f, 0.03f}, {0.40f, 0.86f, 0.05f}, {0.45f, 1.20f, 0.02f}}, {{-0.05f, 0.84f, -0.02f}, {-0.22f, 1.03f, 0.08f}, {-0.42f, 1.08f, 0.17f}, {-0.63f, 1.02f, 0.20f}}}, 0.054f);
    boughs(b, {{{0.32f, 0.76f, 0.04f}, {0.48f, 0.84f, 0.08f}, {0.66f, 0.84f, 0.11f}}, {{-0.28f, 1.05f, 0.11f}, {-0.35f, 1.24f, 0.13f}, {-0.35f, 1.48f, 0.11f}}, {{0.04f, 1.18f, 0.01f}, {0.15f, 1.40f, -0.14f}, {0.15f, 1.74f, -0.27f}},
               {{0.43f, 0.98f, 0.04f}, {0.54f, 1.12f, 0.03f}, {0.57f, 1.30f, -0.02f}}, {{0.0f, 0.70f, 0}, {0.03f, 0.82f, -0.16f}, {0.10f, 0.86f, -0.32f}}}, 0.026f);
    done(M::DeadTrunk);

    // The cut faces +Z: a shadowed upper face and a bright lower one, proud of the bark.
    b.of(Matter::Wood).flat(true);
    b.color(0xa87c48).tri({-0.12f, 0, 0.155f}, {0.12f, 0, 0.155f}, {0.015f, 0.105f, 0.168f});
    b.color(0xf0d49a).tri({-0.12f, 0, 0.155f}, {-0.01f, -0.075f, 0.172f}, {0.12f, 0, 0.155f});
    done(M::Notch);

    b.of(Matter::Bark).color(kBark).tube({{0, 0, 0}, {0.012f, 0.008f, 0.33f}, {0.006f, 0.012f, 0.66f}, {0, 0, 1}}, {0.128f, 0.126f, 0.122f, 0.116f}, 10);
    b.of(Matter::Wood).color(0xc9a46c).flat(true);
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) / 10 * kTau, c = static_cast<float>(i + 1) / 10 * kTau;
        const vec3 p{std::cos(a) * 0.106f, std::sin(a) * 0.106f, 0}, q{std::cos(c) * 0.106f, std::sin(c) * 0.106f, 0};
        b.tri({0, 0, 1.004f}, p + vec3(0, 0, 1.004f), q + vec3(0, 0, 1.004f));
        b.tri({0, 0, -0.004f}, q - vec3(0, 0, 0.004f), p - vec3(0, 0, 0.004f));
    }
    done(M::Log);
}

// --- stone ---------------------------------------------------------------------------------------

float lumps(vec3 p, uint32_t seed) {        // slow waves out of step with each other, about -1..1
    const float a = hash01(seed) * 6, b = hash01(seed + 1) * 6, c = hash01(seed + 2) * 6;
    return (std::sin(p.x * 5.1f + a + std::sin(p.y * 3.7f + b) * 1.3f) + std::sin(p.y * 6.3f + c + std::sin(p.z * 4.3f + a)) + std::sin(p.z * 5.7f + b + std::sin(p.x * 4.9f + c) * 1.2f)) / 3;
}
struct Stone {
    vec3 at, half;                  // where, and how large
    float yaw = 0, tip = 0;
    float round = 0.06f;            // how worn its edges are
    int faces = 9;                  // that broke off it besides the six it began with
    float beds = 0;                 // how far the softer layers have weathered back
    float rough = 0.018f;
    uint32_t color = 0x8a847a, seed = 1;
};
// A block broken out of the living rock, its corners split off and its edges worn by frost and wind.
void stone(MeshBuilder& b, const Stone& s, float cell = 0.050f) {
    struct Face { vec3 n; float d; };
    std::vector<Face> faces;
    for (int k = 0; k < 3; ++k)
        for (float way : {-1.0f, 1.0f}) {
            const uint32_t h = s.seed * 131 + static_cast<uint32_t>(k * 2 + (way > 0));
            vec3 n = stray(h) * 0.16f;
            n[k] = way;
            faces.push_back({glm::normalize(n), s.half[k] * (0.92f + 0.14f * hash01(h + 9))});
        }
    for (int i = 0; i < s.faces; ++i) {
        const uint32_t h = s.seed * 977 + static_cast<uint32_t>(i) * 11;
        const float y = 1 - 1.8f * (static_cast<float>(i) + 0.5f) / static_cast<float>(s.faces), a = static_cast<float>(i) * kGolden + hash01(h) * 1.5f;
        const vec3 n = glm::normalize(vec3(std::cos(a) * std::sqrt(1 - y * y), y, std::sin(a) * std::sqrt(1 - y * y)) + stray(h + 1) * 0.3f);
        const float reach = glm::length(n * s.half);        // of the ellipsoid inside; the corners lie further out
        faces.push_back({n, reach * (0.90f + 0.26f * hash01(h + 5))});
    }
    const mat4 turn = glm::rotate(glm::rotate(mat4(1), s.yaw, vec3(0, 1, 0)), s.tip, vec3(1, 0, 0.3f));
    const glm::mat3 back = glm::transpose(glm::mat3(turn));
    auto dist = [&](vec3 w, float) {
        const vec3 p = back * (w - s.at);
        float hard = -1e3f, soft = 0;
        const float k = 1 / std::max(s.round, 0.01f);
        for (const Face& f : faces) hard = std::max(hard, glm::dot(p, f.n) - f.d);
        for (const Face& f : faces) soft += std::exp((glm::dot(p, f.n) - f.d - hard) * k);
        float d = hard + std::log(soft) / k + lumps(p * 1.3f, s.seed) * s.rough + lumps(vec3(p.z, p.x, p.y) * 3.1f, s.seed + 5) * s.rough * 0.45f;
        if (s.beds > 0) {
            const float layer = (p.y + lumps(p, s.seed + 9) * 0.03f) * 11 + s.at.y * 3;
            d += s.beds * (0.5f + 0.5f * std::sin(layer)) * (0.4f + 0.6f * hash01(static_cast<uint32_t>(std::floor(layer / kTau + 40)) + s.seed));
        }
        return d;
    };
    engine::Skin skin;
    const float size = glm::length(s.half) * 1.12f + 0.05f;
    engine::Clay none;
    engine::cover(skin, none, s.at - vec3(size), s.at + vec3(size), cell, dist);
    std::vector<vec3> points, colors;
    for (const auto& v : skin.v) points.push_back(v.pos), colors.push_back(vec3(0.62f + 0.38f * static_cast<float>(v.color[3]) / 255));
    b.of(Matter::Rock).color(s.color).skin(points, skin.i, colors);
}

// Flint as it lies in chalk: a knobbly nodule with a pale rind, broken open to the black glass inside.
void nodule(MeshBuilder& b, vec3 at, float r, vec3 broken, uint32_t seed) {
    const vec3 cut = glm::normalize(broken);
    auto dist = [&](vec3 w, float) {
        const vec3 p = w - at;
        const float body = glm::length(p * vec3(0.86f, 1.18f, 1.0f)) - r * (1 + 0.20f * lumps(p * (0.55f / r), seed));
        const float face = glm::dot(p, cut) - r * 0.30f + 0.10f * r * std::sin(glm::length(p - cut * r * 0.3f - vec3(r * 0.5f, r * 0.4f, 0)) * 22 / (r * 8));       // the shell-like break
        return std::max(body, face);
    };
    engine::Skin skin;
    engine::cover(skin, {}, at - vec3(r * 1.5f), at + vec3(r * 1.5f), r * 0.16f, dist);
    std::vector<vec3> points, colors;
    for (const auto& v : skin.v) {
        const vec3 n(v.normal[0], v.normal[1], v.normal[2]);
        points.push_back(v.pos), colors.push_back(glm::dot(glm::normalize(n), cut) > 0.72f ? vec3(0.335f, 0.355f, 0.400f) : vec3(0.92f, 0.90f, 0.84f));
    }
    b.of(Matter::Flint).color(0xc9c2b2).skin(points, skin.i, colors);
}

// --- what is gathered ----------------------------------------------------------------------------

void sculptResources(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    Dice d{51};

    // Berries of the cold: low, woody, small stiff leaves already turning.
    constexpr Clump mounds[] = {{{0.00f, 0.30f, 0.00f}, 0.29f}, {{0.24f, 0.21f, 0.10f}, 0.22f}, {{-0.22f, 0.23f, 0.13f}, 0.23f}, {{-0.08f, 0.21f, -0.24f}, 0.23f}, {{0.16f, 0.27f, -0.14f}, 0.21f}};
    constexpr uint32_t heath[] = {0x617038, 0x4e6034, 0x748040, 0x6a7238, 0x8a5a34, 0x94442c};
    b.of(Matter::Bark).color(0x5a4636).wind(0, 0.2f);
    for (const Clump& c : mounds)
        for (int i = 0; i < 6; ++i) {
            const float a = d() * kTau;
            const vec3 tip = c.at + polar(a, c.r * d(0.4f, 0.95f), c.r * d(-0.2f, 0.7f)), root(c.at.x * 0.35f, -0.03f, c.at.z * 0.35f);
            b.tube({root, glm::mix(root, tip, 0.5f) + vec3(0, 0.04f, 0), tip}, {0.017f, 0.010f, 0.003f}, 4);
        }
    b.wind(0.05f, 0.35f);
    for (const Clump& c : mounds) leaves(b, c.at, {c.r, c.r * 0.86f, c.r}, 62, 0.155f, heath, 6, d.n += 400, -0.35f);
    done(M::BushLeaves);

    // One third of a full crop; turned copies make up the rest.
    b.of(Matter::Berry).wind(0.25f, 0.25f);
    const vec3 bunches[] = {{0.38f, 0.31f, 0.14f}, {0.14f, 0.555f, 0.13f}, {0.42f, 0.22f, -0.12f}, {0.02f, 0.42f, 0.33f}, {0.28f, 0.44f, -0.17f}, {0.24f, 0.18f, 0.36f}};
    for (const vec3 p : bunches)
        for (int i = 0; i < 4; ++i, d.n += 3) b.color(i == 3 ? 0x7a1d18 : 0xc2321f).blob(p + stray(d.n) * 0.040f, vec3(0.025f + jitter(d.n + 1, 0.004f)), 0.04f, 4, 7, d.n);
    done(M::BushBerries);

    // Hazel: a sheaf of thin stems from one root, broad leaves above, light falling through.
    constexpr uint32_t hazel[] = {0x7a8238, 0x8e8c40, 0x66723a, 0xa0903e, 0x84803a, 0x9a7a34};
    const vec3 tops[] = {{0.34f, 1.12f, 0.1f}, {-0.3f, 1.2f, 0.16f}, {0.05f, 1.36f, -0.24f}, {-0.12f, 0.95f, 0.36f}, {0.2f, 0.92f, -0.36f}, {-0.36f, 0.9f, -0.2f}, {0.02f, 1.12f, 0.06f}};
    b.of(Matter::Bark).color(0x6e5a48).wind(0, 0.25f);
    for (const vec3 t : tops) {
        b.bough({{t.x * 0.15f, -0.08f, t.z * 0.15f}, {t.x * 0.38f, t.y * 0.45f, t.z * 0.38f}, t + vec3(0, 0.1f, 0)}, {0.030f, 0.023f, 0.005f}, 5, 4);
        for (int i = 0; i < 3; ++i) {
            const float a = d() * kTau;
            const vec3 from = t * vec3(0.7f, 0.78f, 0.7f);
            b.tube({from, t + polar(a, 0.24f, d(-0.1f, 0.12f))}, {0.010f, 0.003f}, 3);
        }
    }
    b.wind(0.25f, 0.5f);
    for (const vec3 t : tops) leaves(b, t - vec3(0, 0.06f, 0), {0.30f, 0.24f, 0.30f}, 30, 0.27f, hazel, 6, d.n += 300, 0.3f);
    done(M::HazelLeaves);
    b.wind(0.25f, 0.5f);
    for (uint32_t i = 0; i < 14; ++i) {
        const vec3 t = tops[i % 6], p = t + polar(static_cast<float>(i) * 2.1f, 0.28f, -0.1f - 0.12f * hash01(i + 9));
        b.of(Matter::Leaf).color(0xa8a850);     // each in its ragged cup
        for (int k = 0; k < 4; ++k) { const vec3 o = polar(static_cast<float>(k) * kTau / 4, 1, 0); b.leaflet(p + vec3(0, 0.035f, 0), p + o * 0.036f - vec3(0, 0.022f, 0), vec3(-o.z, 0, o.x) * 0.026f); }
        b.of(Matter::Berry).color(0xb07a3e).blob(p, {0.029f, 0.034f, 0.029f}, 0.03f, 5, 7, d.n += 3);
    }
    done(M::HazelNuts);

    // Cattails: tall blades and brown velvet heads.
    b.of(Matter::Grass);
    for (int i = 0; i < 46; ++i) {
        const float a = static_cast<float>(i) * kGolden, r = 0.34f * std::sqrt(d()), tall = d(0.55f, 1.12f);
        b.color(i % 4 ? 0x7f8040 : 0xa89a54).wind(0.05f, 0.6f).blade(polar(a, r, -0.3f), polar(a + 0.4f, r + d(0.04f, 0.30f), tall), 0.017f, d(0.0f, 0.12f), 4);
    }
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * 2.7f + 0.5f, r = d(0.05f, 0.27f), tall = d(0.82f, 1.16f);
        const vec3 foot = polar(a, r, -0.3f), top = polar(a, r * 1.3f, tall);
        b.of(Matter::Reed).color(0x8a8248).wind(0.2f, 0.5f).tube({foot, top}, {0.011f, 0.008f}, 5);
        b.of(Matter::Pelt).color(0x5c3e2a).tube({top - vec3(0, 0.21f, 0), top - vec3(0, 0.195f, 0), top - vec3(0, 0.12f, 0), top - vec3(0, 0.035f, 0), top - vec3(0, 0.02f, 0)}, {0.010f, 0.029f, 0.032f, 0.029f, 0.010f}, 9);
        b.of(Matter::Reed).color(0xa89a60).tube({top - vec3(0, 0.02f, 0), top + vec3(0, 0.09f, 0)}, {0.009f, 0.002f}, 4);
    }
    b.wind(0, 0);
    done(M::Cattail);

    // Stone as it lies: about one unit across, sunk a little into the ground.
    constexpr uint32_t kCliff = 0x91897c, kCliffDark = 0x7d766c, kChalk = 0xbeb7a5;
    stone(b, {{0, 0.22f, 0}, {0.46f, 0.36f, 0.42f}, 0.4f, 0.05f, 0.030f, 13, 0, 0.018f, 0x8e877b, 5});
    nodule(b, {0.20f, 0.37f, 0.33f}, 0.125f, {0.5f, 0.35f, 0.8f}, 6);
    nodule(b, {-0.22f, 0.44f, 0.22f}, 0.075f, {-0.2f, 0.6f, 0.7f}, 16);
    done(M::FlintA);
    stone(b, {{0, 0.24f, 0}, {0.44f, 0.30f, 0.36f}, 0.3f, 0.10f, 0.012f, 9, 0.022f, 0.010f, kChalk, 21});
    nodule(b, {0.16f, 0.30f, 0.36f}, 0.115f, {0.35f, 0.3f, 0.9f}, 8);
    nodule(b, {-0.16f, 0.22f, 0.38f}, 0.080f, {-0.3f, 0.5f, 0.8f}, 18);
    done(M::FlintB);
    stone(b, {{-0.14f, 0.11f, 0}, {0.32f, 0.15f, 0.25f}, 0.8f, -0.2f, 0.010f, 8, 0.014f, 0.010f, kChalk, 23}, 0.042f);
    nodule(b, {0.22f, 0.13f, 0.10f}, 0.165f, {0.3f, 0.7f, 0.6f}, 9);
    nodule(b, {0.10f, 0.05f, 0.34f}, 0.070f, {0.2f, 0.8f, 0.4f}, 19);
    done(M::FlintC);
    stone(b, {{0, 0.20f, 0}, {0.50f, 0.36f, 0.42f}, 0.15f, 0.06f, 0.012f, 9, 0.028f, 0.012f, kCliff, 25});
    stone(b, {{0.08f, 0.69f, -0.05f}, {0.36f, 0.16f, 0.32f}, 0.45f, -0.05f, 0.012f, 8, 0.020f, 0.012f, kCliffDark, 27}, 0.046f);
    done(M::BlockA);
    stone(b, {{0, 0.28f, 0}, {0.42f, 0.52f, 0.38f}, -0.2f, 0.10f, 0.012f, 9, 0.030f, 0.012f, kCliffDark, 29});
    stone(b, {{0.42f, 0.05f, 0.30f}, {0.24f, 0.17f, 0.24f}, 0.7f, 0.3f, 0.012f, 8, 0.014f, 0.010f, kCliff, 31}, 0.042f);
    done(M::BlockB);
    stone(b, {{0, 0.18f, 0}, {0.50f, 0.36f, 0.44f}, 0.2f, 0.08f, 0.020f, 12, 0.008f, 0.016f, 0x857f74, 12});
    stone(b, {{0.43f, 0.06f, 0.26f}, {0.20f, 0.14f, 0.18f}, 0.9f, 0.2f, 0.020f, 9, 0, 0.010f, 0x928b80, 13}, 0.042f);
    done(M::BoulderA);
    stone(b, {{0, 0, 0}, {0.50f, 0.45f, 0.47f}, 0, 0, 0.070f, 16, 0, 0.026f, 0x7a746c, 12});
    done(M::RoundStone);

    b.of(Matter::Berry).color(0x0d1418);       // wet
    b.tube({{0, 0, -0.13f}, {0, 0, -0.08f}, {0, 0, -0.02f}, {0, 0, 0.05f}, {0, 0, 0.12f}, {0, 0, 0.18f}, {0, 0, 0.20f}}, {0.010f, 0.022f, 0.046f, 0.060f, 0.052f, 0.024f, 0.004f}, 9);
    b.of(Matter::Plain);
    b.leaf({0, 0.004f, -0.11f}, {0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0, 0.004f, -0.11f}, {-0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0.04f, 0, 0.05f}, {0.12f, -0.01f, -0.01f}, 0.02f);
    b.leaf({-0.04f, 0, 0.05f}, {-0.12f, -0.01f, -0.01f}, 0.02f);
    done(M::Fish);
}

// --- what keeps the ground from looking bare --------------------------------------------------------

// The grass of the cold steppe grows in tufts: fine, dry, some of it in seed, last year's still lying round its foot.
struct Tuft {
    int blades;
    float tall, spread, width, bow;
    int seeds;
    const uint32_t* tones;
    uint32_t count, seed;
    float own = 0.70f;
    int steps = 3;
};
void tuft(MeshBuilder& b, const Tuft& t, vec3 at = vec3(0)) {
    Dice d{t.seed};
    b.of(Matter::Grass).team(t.own);        // the rest of its colour comes from the ground it stands on
    for (int i = 0; i < t.blades; ++i) {
        const float a = static_cast<float>(i) * kGolden + d(-0.4f, 0.4f), out = std::sqrt(d()), h = t.tall * d(0.45f, 1.1f) * (1.12f - 0.42f * out), r = t.spread * (0.25f + out);
        b.color(t.tones[d.of(t.count)]).wind(0, 0.55f * h / t.tall).blade(at + polar(a, 0.10f * t.spread + 0.32f * t.spread * out, -0.015f), at + polar(a + d(-0.3f, 0.3f), r, h), t.width * d(0.7f, 1.3f), t.bow * out * t.tall, h > 0.12f ? t.steps : std::min(t.steps, 2));
    }
    for (int i = 0; i < t.seeds; ++i) {
        const float a = d() * kTau, h = t.tall * d(1.15f, 1.5f), r = t.spread * d(0.3f, 0.9f);
        const vec3 foot = at + polar(a, t.spread * 0.1f, 0), top = at + polar(a, r, h), way = glm::normalize(top - foot);
        b.team(0.3f).color(0xa8946a).wind(0, 0.6f).blade(foot, top, t.width * 0.45f, t.tall * 0.12f, 3);
        b.color(0xc2aa78).wind(0.6f, 0.65f).leaf(top - way * h * 0.05f, top + polar(a, h * 0.10f, h * 0.10f), t.width * 1.9f);
    }
    b.wind(0, 0).team(0);
}

void sculptCover(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    constexpr uint32_t meadow[] = {0x6f7044, 0x7f7a4c, 0x5e6440, 0x948758, 0x847448}, steppe[] = {0xa08f60, 0xb09c6a, 0x8a7d50, 0xc0aa78, 0x787848}, sedge[] = {0x7c7c42, 0x989054, 0xaa9a60, 0x6a6e3c};
    tuft(b, {22, 0.15f, 0.17f, 0.0085f, 0.30f, 0, meadow, 5, 100});
    done(M::GrassA);
    tuft(b, {22, 0.24f, 0.17f, 0.0080f, 0.34f, 4, steppe, 5, 400});
    done(M::GrassB);
    tuft(b, {9, 0.19f, 0.18f, 0.0170f, 0.30f, 0, meadow, 5, 160, 0.70f, 2});
    done(M::GrassFar);

    constexpr uint32_t heath[] = {0x6a5a38, 0x5e6038, 0x74543a, 0x584c34};
    b.of(Matter::Bark).color(0x4a382c);
    for (uint32_t i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * kGolden;
        b.wind(0, 0.12f).tube({polar(a, 0.02f, -0.01f), polar(a, 0.09f, 0.055f + 0.03f * hash01(i)), polar(a + 0.3f, 0.19f, 0.085f + 0.04f * hash01(i + 9))}, {0.006f, 0.004f, 0.0015f}, 3);
    }
    b.wind(0.02f, 0.15f).team(0.62f);
    leaves(b, {0, 0.055f, 0}, {0.21f, 0.065f, 0.21f}, 34, 0.115f, heath, 4, 5200, -0.3f);
    b.team(0).wind(0, 0);
    done(M::Shrublet);

    Dice d{700};
    b.of(Matter::Needle).around({0, -0.05f, 0}, 0.30f, 0.6f);        // a fern is cut like a twig of needles, only softer
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * kGolden, l = d(0.24f, 0.36f);
        b.color(i % 3 ? 0x6f7c3c : 0x8a7038).wind(0, 0.25f).card(polar(a, 0.015f, 0), polar(a, l, d(0.03f, 0.13f)), polar(a + kTau / 4, 0.062f, 0), 0.012f, 0.085f);
    }
    b.around(vec3(0), 0, 0);
    done(M::Fern);

    // Mountain avens and campion: eight petals round a yellow eye.
    for (const auto& [id, petal, eye] : {std::tuple{M::FlowerWhite, 0xf0ead8u, 0xd0a030u}, std::tuple{M::FlowerRed, 0xb0405cu, 0x6a2030u}}) {
        constexpr uint32_t green[] = {0x64703a, 0x55623a};
        tuft(b, {7, 0.07f, 0.09f, 0.009f, 0.2f, 0, green, 2, 900, 0.5f, 2});
        for (int i = 0; i < 5; ++i) {
            const float a = static_cast<float>(i) * kGolden, h = d(0.10f, 0.20f);
            const vec3 head = polar(a, d(0.03f, 0.11f), h), tilt = stray(d.n += 3) * 0.35f;
            b.of(Matter::Grass).color(0x6a7040).wind(0, 0.3f).blade(head * vec3(0.25f, 0, 0.25f), head, 0.004f, 0.02f, 2);
            b.of(Matter::Petal).color(petal).wind(0.3f, 0.3f);
            for (int k = 0; k < 7; ++k) {
                const vec3 o = polar(static_cast<float>(k) * kTau / 7 + a, 1, 0.22f) + tilt * 0.3f;
                b.leaflet(head, head + o * 0.031f, vec3(-o.z, 0, o.x) * 0.012f);
            }
            b.of(Matter::Pelt).color(eye).blob(head + vec3(0, 0.005f, 0), {0.0085f, 0.006f, 0.0085f}, 0, 3, 6, 3);
        }
        done(id);
    }

    tuft(b, {20, 0.55f, 0.17f, 0.0095f, 0.16f, 3, sedge, 4, 1300, 0});
    done(M::Reeds);

    for (const auto& [p, r, c, s] : {std::tuple{vec3(0.02f, 0.005f, 0), 0.066f, 0xa09683u, 5u}, std::tuple{vec3(-0.11f, 0, 0.08f), 0.044f, 0x877d70u, 9u}, std::tuple{vec3(0.10f, 0, 0.09f), 0.030f, 0xb0a48eu, 12u},
                                     std::tuple{vec3(-0.04f, 0, -0.10f), 0.026f, 0x8e8478u, 14u}, std::tuple{vec3(0.13f, 0, -0.05f), 0.018f, 0x988c7cu, 17u}})
        b.of(Matter::Rock).color(c).blob(p, {r, r * 0.62f, r * 0.85f}, 0.16f, 5, 8, s);
    done(M::Pebbles);

    for (const vec3 p : {vec3(0, 0.10f, 0), vec3(0.085f, 0.065f, 0.05f), vec3(-0.05f, 0.045f, 0.06f)}) {
        const mat4 at = glm::translate(mat4(1), vec3(p.x, 0, p.z));
        b.transform(at).of(Matter::Hide).color(0xe0d4b8).tube({{0, -0.02f, 0}, {0.004f, p.y * 0.5f, 0}, {0, p.y, 0}}, {p.y * 0.20f, p.y * 0.15f, p.y * 0.14f}, 7);
        b.of(Matter::Berry).color(0x935c3c).lathe({{0.0f, p.y * 1.42f}, {p.y * 0.30f, p.y * 1.34f}, {p.y * 0.56f, p.y * 1.10f}, {p.y * 0.62f, p.y * 0.92f}}, 10);
        b.of(Matter::Hide).color(0xd8c8a4).lathe({{p.y * 0.62f, p.y * 0.92f}, {p.y * 0.14f, p.y * 0.97f}}, 10);
    }
    b.transform(mat4(1));
    done(M::Mushroom);

    // Somebody died here long ago: an antler and a few long bones, half in the turf.
    b.of(Matter::Bone).color(0xe2d6ba);
    b.bough({{-0.22f, 0.01f, -0.04f}, {-0.06f, 0.055f, -0.09f}, {0.12f, 0.11f, -0.06f}, {0.24f, 0.21f, 0.03f}}, {0.017f, 0.015f, 0.012f, 0.004f}, 6, 4);
    b.bough({{-0.10f, 0.045f, -0.08f}, {-0.09f, 0.10f, -0.04f}, {-0.04f, 0.16f, 0.0f}}, {0.012f, 0.009f, 0.003f}, 5, 3);
    b.bough({{0.10f, 0.105f, -0.06f}, {0.13f, 0.17f, -0.09f}, {0.12f, 0.24f, -0.12f}}, {0.010f, 0.007f, 0.003f}, 5, 3);
    b.color(0xd2c4a2).bough({{-0.12f, 0.012f, 0.13f}, {0.02f, 0.016f, 0.10f}, {0.15f, 0.010f, 0.12f}}, {0.019f, 0.012f, 0.020f}, 6, 3);
    b.blob({-0.13f, 0.014f, 0.13f}, {0.022f, 0.020f, 0.026f}, 0.1f, 4, 7, 3);
    b.blob({0.16f, 0.012f, 0.12f}, {0.022f, 0.018f, 0.028f}, 0.1f, 4, 7, 4);
    done(M::Bones);
}
}  // namespace

void sculptNature(Models& m) {
    sculptTrees(m);
    sculptResources(m);
    sculptCover(m);
}

}  // namespace game
