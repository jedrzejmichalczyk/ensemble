// The three places where tribes have always met: a stone somebody raised, a tree older than the valley's people, and water that falls out of
// bare rock. They are larger than anything people build, so that they can be seen from afar, and they carry what those have left who came here.
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "engine/hands.h"
#include "game/carving.h"
#include "game/parts.h"

namespace game {
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>(), kGolden = 2.39996f;
const vec3 kOut = glm::normalize(vec3(1, 0, 1)), kSide = glm::normalize(vec3(1, 0, -1));      // towards the eye, and to its right

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }
vec3 spot(float out, float side, float y) { return kOut * out + kSide * side + vec3(0, y, 0); }
mat4 stood(vec3 at, vec3 looks, float size = 1, float nod = 0) {
    const vec3 z = glm::normalize(looks), x = glm::normalize(glm::cross(vec3(0, 1, 0), z)), y = glm::cross(z, x);
    return glm::rotate(mat4(vec4(x * size, 0), vec4(y * size, 0), vec4(z * size, 0), vec4(at, 1)), nod, vec3(1, 0, 0));
}

// Several stones grown together.
struct Outcrop {
    std::vector<Rock> rocks;
    float soft = 0.045f;
    explicit Outcrop(const std::vector<Stone>& all) { for (const Stone& s : all) rocks.emplace_back(s); }
    float operator()(vec3 p) const {
        float hard = 1e3f, sum = 0;
        std::array<float, 12> d{};
        for (size_t i = 0; i < rocks.size(); ++i) hard = std::min(hard, d[i] = rocks[i](p));
        for (size_t i = 0; i < rocks.size(); ++i) sum += std::exp((hard - d[i]) / soft);
        return hard - std::log(sum) * soft;
    }
};

// Whoever found somebody here leaves something: a strip of hide, a tooth, a feather.
void gift(MeshBuilder& b, vec3 from, float hang, uint32_t h) {
    constexpr uint32_t dyes[] = {0xa8442a, 0xd8c8a4, 0x6f5a45, 0xb98a3c, 0xa8442a, 0x8d9aa0};
    const vec3 knot = from - vec3(0, hang, 0);
    b.wind(0.10f, 0.02f);
    cord(b, {from + vec3(0, 0.02f, 0), from + vec3(jitter(h, 0.015f), -hang * 0.5f, 0), knot}, 0.007f);
    if (h % 5 == 3) { longBone(b, knot, knot - vec3(jitter(h + 1, 0.05f), 0.17f, 0.02f), 0.013f); return; }
    for (uint32_t k = 0; k < 2 + h % 2; ++k) {
        const vec3 end = knot + kSide * jitter(h + k * 3 + 2, 0.09f) + kOut * jitter(h + k * 3 + 3, 0.05f) - vec3(0, 0.24f + 0.26f * hash01(h + k + 4), 0);
        b.of(Matter::Hide).color(dyes[(h + k) % 6]).team(0).wind(0.75f, 0.05f).leaf(knot, end, 0.034f);
    }
    b.wind(0, 0);
}

// --- the stone -----------------------------------------------------------------------------------

void tallStone(MeshBuilder& b) {
    const Stone great{spot(-0.10f, 0.0f, 1.86f), {0.66f, 2.55f, 0.40f}, kPi / 4 + 0.05f, 0.035f, 0.030f, 17, 0.016f, 0.034f, 0x857d71, 911};
    const Rock rock(great);
    b.of(Matter::Rock).color(great.color);
    carve(b, rock, great.at - vec3(1.0f, 2.75f, 1.0f), great.at + vec3(1.0f, 2.75f, 1.0f), 0.066f);
    // smaller ones lean towards it, as people do towards somebody who tells a story
    stone(b, {spot(0.02f, -1.02f, 0.62f), {0.32f, 1.08f, 0.25f}, kPi / 4 + 0.35f, -0.05f, 0.022f, 12, 0.010f, 0.020f, 0x7b746a, 912}, 0.058f);
    stone(b, {spot(-0.02f, 1.06f, 0.42f), {0.36f, 0.80f, 0.27f}, kPi / 4 - 0.40f, 0.07f, 0.022f, 12, 0.010f, 0.020f, 0x90887b, 913}, 0.058f);
    stone(b, {spot(0.92f, 0.06f, 0.10f), {0.52f, 0.13f, 0.30f}, kPi / 4 + 0.08f, 0.02f, 0.020f, 10, 0.006f, 0.014f, 0x968e80, 914}, 0.046f);       // a table for gifts
    // hands, as high as an arm reaches; above them what only somebody on somebody's shoulders can have painted
    const Chart face = against(facing(spot(1.2f, 0, 0), kOut), -kOut, rock);
    for (uint32_t i = 0; i < 17; ++i) {
        const float row = static_cast<float>(i / 4), x = -0.40f + 0.26f * static_cast<float>(i % 4) + 0.10f * (i / 4 % 2 ? 1.0f : 0.0f) + jitter(i + 5, 0.04f);
        painted(b, face, {x, 0.62f + 0.31f * row + jitter(i + 25, 0.05f)}, 0.27f + 0.05f * hash01(i + 45), i % 3 == 1 ? engine::GlHandPrint2 : engine::GlHand, jitter(i + 65, 0.35f), 0.018f);
    }
    painted(b, face, {-0.02f, 2.36f}, 0.86f, engine::GlMammoth, 0.05f, 0.018f);
    painted(b, face, {0.10f, 2.98f}, 0.62f, engine::GlDeer, -0.06f, 0.018f);
    painted(b, face, {-0.04f, 3.56f}, 0.50f, engine::GlSpiral, 0.0f, 0.018f);
    cord(b, {spot(0.42f, -0.72f, 2.02f), spot(0.46f, -0.30f, 1.97f), spot(0.46f, 0.20f, 1.99f), spot(0.38f, 0.72f, 2.05f)}, 0.022f);       // tied round it
    for (uint32_t k = 0; k < 7; ++k) gift(b, spot(0.47f - 0.012f * static_cast<float>((k - 3) * (k - 3)), -0.60f + 0.20f * static_cast<float>(k), 1.99f), 0.05f + 0.05f * hash01(k + 7), 300 + k * 7);
    for (uint32_t k = 0; k < 16; ++k) {      // packed in at its foot
        const float a = kTau * (static_cast<float>(k) + 0.4f * hash01(k + 80)) / 16;
        rubble(b, spot(-0.10f, 0, 0) + polar(a, 0.72f + 0.16f * hash01(k + 60), 0.03f), vec3(0.17f, 0.12f, 0.15f) * (0.65f + 0.7f * hash01(k + 70)), k + 940, k % 3 ? 0x857d72 : 0x9a9082);
    }
    skull(b, Head::Reindeer, stood(spot(0.96f, -0.16f, 0.27f), kOut + kSide * 0.25f, 0.95f, -0.10f));
    skull(b, Head::Bear, stood(spot(0.98f, 0.30f, 0.27f), kOut - kSide * 0.35f, 0.80f, -0.05f));
    tusk(b, {spot(0.30f, -0.80f, -0.10f), spot(0.62f, -1.02f, 0.42f), spot(0.80f, -0.94f, 0.98f), spot(0.78f, -0.66f, 1.36f)}, 0.085f);
    tusk(b, {spot(0.28f, 0.84f, -0.10f), spot(0.60f, 1.08f, 0.40f), spot(0.80f, 1.00f, 0.94f), spot(0.80f, 0.74f, 1.30f)}, 0.083f);
}

// --- the tree ------------------------------------------------------------------------------------

struct Twig { vec3 at, way; float r; };
void branch(MeshBuilder& b, vec3 from, vec3 dir, float len, float r, int left, uint32_t& seed, std::vector<Twig>& ends, std::vector<vec3>& low) {
    vec3 p = from, d = dir;
    std::vector<vec3> spine{from};
    std::vector<float> thick{r};
    for (int i = 1; i <= 4; ++i) {
        const uint32_t h = seed += 7;
        const float up = left > 2 ? 0.03f : 0.07f;
        d = glm::normalize(d + vec3(jitter(h, 0.34f), jitter(h + 1, 0.20f) + up, jitter(h + 2, 0.34f)));
        p += d * (len / 4);
        spine.push_back(p);
        thick.push_back(r * glm::mix(1.0f, left ? 0.60f : 0.18f, static_cast<float>(i) / 4));
    }
    b.of(Matter::Bark).color(0x5f5042).wind(0.008f * static_cast<float>(4 - left), 0.012f * static_cast<float>(5 - left)).bough(spine, thick, left > 2 ? 11 : left > 1 ? 8 : left > 0 ? 6 : 4, left > 1 ? 3 : 2);
    if (left > 1 && glm::dot(d, kOut) > -0.2f) low.push_back(spine[3]), low.push_back(spine[2]);
    if (left <= 1) ends.push_back({p, d, left ? 0.42f : 0.52f});
    if (!left) return;
    const int forks = left > 1 ? 3 : 2;
    for (int k = 0; k < forks; ++k) {
        const uint32_t h = seed += 13;
        const float a = kTau * (static_cast<float>(k) / static_cast<float>(forks) + hash01(h) * 0.35f);
        const size_t at = k ? 3 : 4;
        vec3 side = glm::normalize(glm::cross(d, vec3(0.3f, 0.1f, 0.95f)));
        side = side * std::cos(a) + glm::cross(d, side) * std::sin(a);
        branch(b, spine[at], glm::normalize(d + side * (k ? 0.95f : 0.45f)), len * (0.62f + 0.14f * hash01(h + 3)), thick[at] * (k ? 0.70f : 0.90f), left - 1, seed, ends, low);
    }
}

void oldTree(MeshBuilder& b) {
    const vec3 heart(-0.10f, 0, -0.10f);
    b.of(Matter::Bark).color(0x5f5042).wind(0, 0);
    for (uint32_t k = 0; k < 9; ++k) {      // roots like the backs of beasts
        const float a = kTau * static_cast<float>(k) / 9 + jitter(k + 11, 0.25f), l = 1.05f + 0.45f * hash01(k + 21);
        b.bough({heart + polar(a, 0.20f, 0.95f), heart + polar(a, 0.44f, 0.36f), heart + polar(a + jitter(k + 31, 0.3f), 0.78f, 0.10f), heart + polar(a + jitter(k + 41, 0.5f), l, -0.12f)}, {0.22f, 0.22f, 0.15f, 0.05f}, 9, 4);
    }
    b.bough({heart + vec3(0, -0.2f, 0), heart + vec3(0.02f, 0.5f, 0), heart + vec3(-0.08f, 1.2f, 0.03f), heart + vec3(0.03f, 1.95f, -0.03f)}, {0.66f, 0.50f, 0.42f, 0.44f}, 17, 5);
    std::vector<Twig> ends;
    std::vector<vec3> low;
    uint32_t seed = 4100;
    for (int k = 0; k < 6; ++k) {
        const float a = kTau * static_cast<float>(k) / 6 + 0.35f + jitter(seed + static_cast<uint32_t>(k), 0.2f), rise = k % 2 ? 0.95f : 0.50f;
        branch(b, heart + vec3(0.02f, 1.60f + 0.10f * static_cast<float>(k % 3), -0.02f) + polar(a, 0.14f, 0), glm::normalize(polar(a, 1, rise)), 1.55f - 0.15f * static_cast<float>(k % 2), 0.235f, 3, seed, ends, low);
    }
    constexpr uint32_t rust[] = {0x8c7646, 0x9a8048, 0x75623e, 0xa48a52, 0x84703f, 0x946440};
    b.wind(0.14f, 0.26f);
    for (const Twig& t : ends) leaves(b, t.at + t.way * 0.10f, vec3(t.r, t.r * 0.74f, t.r), 26, 0.24f, rust, 6, seed += 90);
    b.wind(0, 0);
    // what hangs in it
    uint32_t h = 7000;
    std::sort(low.begin(), low.end(), [](vec3 a, vec3 c) { return glm::dot(a, kOut) - a.y * 0.3f > glm::dot(c, kOut) - c.y * 0.3f; });
    for (size_t i = 0; i < low.size() && i < 16; ++i, h += 11) gift(b, low[i], 0.30f + 0.50f * hash01(h), h);
    std::vector<vec3> rim;                  // the lowest twigs on the side of the fire
    for (const Twig& t : ends) if (glm::dot(t.at, kOut) > 0.9f && t.at.y < 3.4f) rim.push_back(t.at);
    std::sort(rim.begin(), rim.end(), [](vec3 a, vec3 c) { return a.y < c.y; });
    for (size_t i = 0; i < rim.size() && i < 26; ++i, h += 11) gift(b, rim[i] + kOut * 0.10f, 0.42f + 0.40f * hash01(h), h);
    cord(b, {heart + spot(0.50f, -0.30f, 1.28f), heart + spot(0.56f, 0.0f, 1.24f), heart + spot(0.50f, 0.32f, 1.29f)}, 0.020f);
    skull(b, Head::Reindeer, stood(heart + spot(0.52f, 0.02f, 1.42f), kOut, 1.05f, 0.15f));
    // and stands at its foot
    skull(b, Head::Mammoth, stood(heart + spot(1.18f, 0.62f, 0.20f), kOut - kSide * 0.4f, 0.62f, -0.10f));
    skull(b, Head::Bear, stood(heart + spot(1.30f, -0.50f, 0.13f), kOut + kSide * 0.3f, 0.95f, -0.05f));
    antler(b, stood(heart + spot(1.02f, -0.95f, 0.04f), kOut + kSide * 0.6f, 1.0f, -0.35f), 1, 0.85f);
    for (uint32_t k = 0; k < 13; ++k) {
        const float a = kPi / 4 + (static_cast<float>(k) - 6) * 0.24f;
        rubble(b, heart + polar(a, 1.50f + jitter(k + 90, 0.07f), 0.03f), vec3(0.15f, 0.12f, 0.13f) * (0.7f + 0.6f * hash01(k + 95)), k + 960, k % 3 ? 0x857d72 : 0x9a9082);
    }
}

// --- the spring ----------------------------------------------------------------------------------

const std::vector<Stone>& springRocks() {
    static const std::vector<Stone> all{
        {spot(-0.95f, -0.42f, 1.20f), {0.62f, 2.25f, 0.62f}, kPi / 4 + 0.16f, 0.03f, 0.030f, 15, 0.030f, 0.036f, 0, 931},      // the two halves of a split crag, and the way of the water between them
        {spot(-0.92f, 0.62f, 0.95f), {0.60f, 2.00f, 0.60f}, kPi / 4 - 0.18f, 0.04f, 0.030f, 15, 0.030f, 0.036f, 0, 932},
        {spot(-1.10f, 0.10f, 0.90f), {0.55f, 1.70f, 0.45f}, kPi / 4, 0.02f, 0.030f, 12, 0.030f, 0.030f, 0, 933},
        {spot(-0.55f, -1.32f, 0.55f), {0.55f, 1.12f, 0.58f}, kPi / 4 + 0.5f, -0.06f, 0.026f, 13, 0.026f, 0.030f, 0, 934},
        {spot(-0.50f, 1.38f, 0.42f), {0.52f, 0.92f, 0.56f}, kPi / 4 - 0.5f, 0.07f, 0.026f, 13, 0.026f, 0.030f, 0, 935},
        {spot(-0.52f, 0.08f, 1.98f), {0.44f, 0.20f, 0.52f}, kPi / 4 + 0.04f, 0.10f, 0.022f, 10, 0.018f, 0.020f, 0, 936},       // the lip
        {spot(-0.16f, 0.16f, 0.42f), {0.50f, 0.40f, 0.36f}, kPi / 4 - 0.12f, 0.06f, 0.024f, 11, 0.018f, 0.020f, 0, 937},       // where it strikes
        {spot(-0.20f, -0.62f, 0.20f), {0.42f, 0.42f, 0.36f}, kPi / 4 + 0.3f, 0.0f, 0.024f, 11, 0.014f, 0.020f, 0, 938}};
    return all;
}

void springRock(MeshBuilder& b) {
    const Outcrop rock(springRocks());
    b.of(Matter::Rock).color(0x837c72);
    carve(b, rock, {-2.4f, -0.35f, -2.4f}, {1.6f, 3.65f, 1.6f}, 0.074f, [](vec3 p, vec3 n) {
        const float s = glm::dot(p, kSide) - 0.10f, near = glm::smoothstep(0.62f, 0.20f, std::abs(s)) * glm::smoothstep(-0.75f, -0.35f, glm::dot(p, kOut));
        const vec3 wet = glm::mix(vec3(1), vec3(0.44f, 0.47f, 0.46f), near * glm::smoothstep(2.6f, 2.2f, p.y));
        return glm::mix(wet, wet * vec3(0.52f, 0.74f, 0.34f), near * glm::smoothstep(0.35f, 0.8f, n.y) * 0.7f + 0.55f * glm::smoothstep(0.55f, 0.05f, p.y));       // moss wherever it is damp
    });
    for (uint32_t k = 0; k < 19; ++k) {      // round the pool
        const float a = kPi / 4 + (static_cast<float>(k) - 9) * 0.225f, r = 1.10f + jitter(k + 210, 0.06f);
        rubble(b, spot(0.66f, 0.06f, 0.05f) + vec3(std::cos(a) * r, 0, std::sin(a) * r) * vec3(0.98f, 1, 0.98f), vec3(0.19f, 0.15f, 0.17f) * (0.60f + 0.75f * hash01(k + 220)), k + 970, k % 3 == 0 ? 0x9a9082 : k % 3 == 1 ? 0x7d766b : 0x6f7560);
    }
    const Chart face = against(facing(spot(0.9f, 0, 0), kOut), -kOut, rock);
    for (uint32_t i = 0; i < 9; ++i)        // hands on the dry side
        painted(b, face, {-0.34f - 0.22f * static_cast<float>(i % 3) + jitter(i + 15, 0.04f), 1.18f + 0.29f * static_cast<float>(i / 3) + jitter(i + 35, 0.04f)}, 0.26f, i % 2 ? engine::GlHandPrint2 : engine::GlHand, jitter(i + 55, 0.3f), 0.020f);
    painted(b, face, {0.66f, 1.62f}, 0.52f, engine::GlFish, 0.10f, 0.020f);
    painted(b, face, {-0.48f, 2.42f}, 0.62f, engine::GlDeer, 0.0f, 0.020f);
    skull(b, Head::Reindeer, stood(spot(0.86f, -1.32f, 0.16f), kOut + kSide * 0.5f, 0.95f, -0.05f));
    antler(b, stood(spot(0.60f, 1.42f, 0.02f), kOut - kSide * 0.5f, 1.0f, -0.30f), -1, 0.80f);
}

// The water itself: over the lip, onto the step, into the pool. Its grain runs across it and down with it, see WATER in matter.glsl.
void springWater(MeshBuilder& b) {
    const Outcrop rock(springRocks());
    struct Way { float out, y, half; };
    constexpr Way way[] = {{-0.86f, 2.42f, 0.09f}, {-0.62f, 2.32f, 0.12f}, {-0.34f, 2.27f, 0.17f}, {-0.10f, 2.22f, 0.21f}, {0.06f, 2.05f, 0.23f}, {0.14f, 1.70f, 0.24f}, {0.19f, 1.30f, 0.25f}, {0.23f, 0.96f, 0.27f},
                           {0.30f, 0.82f, 0.32f}, {0.40f, 0.70f, 0.35f}, {0.47f, 0.46f, 0.38f}, {0.52f, 0.20f, 0.42f}, {0.60f, 0.05f, 0.46f}};
    constexpr int kFine = 3, kAcross = 8, kRows = static_cast<int>(std::size(way) - 1) * kFine;
    std::vector<vec3> net;
    for (int j = 0; j <= kRows; ++j) {
        const int k = std::min(j / kFine, static_cast<int>(std::size(way)) - 2);
        const float t = static_cast<float>(j - k * kFine) / kFine;
        const Way &a = way[k], &c = way[k + 1];
        for (int i = 0; i <= kAcross; ++i) {
            const float u = static_cast<float>(i) / kAcross * 2 - 1, half = glm::mix(a.half, c.half, t);
            vec3 p = spot(glm::mix(a.out, c.out, t) - 0.05f * u * u, 0.10f + u * half, glm::mix(a.y, c.y, t));
            for (int tries = 0; tries < 24 && rock(p) < 0.022f; ++tries) p += kOut * 0.014f + vec3(0, 0.008f, 0);      // on the rock, not in it
            net.push_back(p);
        }
    }
    b.of(engine::Matter::Water).color(0x9fb6b4).team(0);
    const auto quad = [&](vec3 p, vec3 q, vec3 r, vec3 s, vec4 u, vec4 v) { b.corner(p, q, r, u, {v.x, v.y}), b.corner(p, r, s, {u.x, u.y, v.x, v.y}, {v.z, v.w}); };
    for (int j = 0; j < kRows; ++j)
        for (int i = 0; i < kAcross; ++i) {
            const auto at = [&](int jj, int ii) { return net[static_cast<size_t>(jj * (kAcross + 1) + ii)]; };
            const float x0 = static_cast<float>(i) / kAcross, x1 = static_cast<float>(i + 1) / kAcross, y0 = static_cast<float>(j) / kRows, y1 = static_cast<float>(j + 1) / kRows;
            quad(at(j, i), at(j + 1, i), at(j + 1, i + 1), at(j, i + 1), {x0, y0, x0, y1}, {x1, y1, x1, y0});
        }
    // the pool: a disc, its grain from where the water strikes it to the rim
    const vec3 middle = spot(0.70f, 0.06f, 0.10f);
    constexpr int kRound = 40, kRings = 6;
    const auto on = [&](int r, int k) {
        const float a = kTau * static_cast<float>(k % kRound) / kRound, far = static_cast<float>(r) / kRings * 1.10f * (1 + 0.06f * std::sin(a * 3 + 1) + 0.04f * std::sin(a * 5));
        return middle + vec3(std::cos(a) * far, 0, std::sin(a) * far);
    };
    for (int r = 0; r < kRings; ++r)
        for (int k = 0; k < kRound; ++k) {
            const float a0 = static_cast<float>(k) / kRound, a1 = static_cast<float>(k + 1) / kRound, r0 = static_cast<float>(r) / kRings, r1 = static_cast<float>(r + 1) / kRings;
            quad(on(r, k), on(r, k + 1), on(r + 1, k + 1), on(r + 1, k), {r0, a0, r0, a1}, {r1, a1, r1, a0});
        }
    b.of(Matter::Plain);
}

}  // namespace

void sculptLandmarks(Models& m) {
    struct Made { M id; void (*sculpt)(MeshBuilder&); };
    constexpr Made shapes[] = {{M::TallStone, tallStone}, {M::OldTree, oldTree}, {M::SpringRock, springRock}, {M::SpringWater, springWater}};
    std::array<MeshBuilder, std::size(shapes)> made;
    std::array<engine::MeshRange, std::size(shapes)> range;
    engine::manyHands(made.size(), [&](size_t i) { shapes[i].sculpt(made[i]), range[i] = made[i].finish(); });
    for (size_t i = 0; i < made.size(); ++i) range[i].first += m.builder.append(made[i]), m.range[static_cast<size_t>(shapes[i].id)] = range[i];
}

namespace {

class Landmarks : public Part {
    bool owns(sim::Type t) const override { return sim::isLandmark(t); }

    void draw(Ctx& c, const sim::Entity& e, vec3 at, float) override {
        const vec4 ochre(0.52f, 0.17f, 0.09f, 1), params(static_cast<float>(e.seed % 100) * 0.1f, 0, 1e6f, 1);
        const mat4 base = place(at, 0);
        const auto put = [&](M m, const mat4& where = mat4(1)) { c.out.add(m, instance(base * where, ochre, params)); };
        c.out.decals.push_back({at + vec3(0, 0.03f, 0), 2.1f, {0.07f, 0.045f, 0.03f, 0.55f}, Shadow, 0, 0, 1});
        const bool tree = e.type == sim::Type::OldTree, water = e.type == sim::Type::Spring;
        put(tree ? M::OldTree : water ? M::SpringRock : M::TallStone);
        if (water) {
            put(M::SpringWater);
            fall(c, at);
        }
    }

    // The ring of stones where the fire burns twice a year, black from all those before.
    void begin(Ctx& c) override {
        const sim::Meeting& m = c.w.meeting();
        if (!c.w.find(m.mark) || c.w.find(m.fire)) return;
        const vec2 hearth(m.at.x.toFloat(), m.at.y.toFloat());
        const vec3 ring(hearth.x, c.ground(hearth), hearth.y);
        if (!c.onScreen(ring, 1) || !(c.view.revealAll || c.w.explored(c.view.player, sim::tileOf(m.at)))) return;
        c.out.decals.push_back({ring + vec3(0, 0.035f, 0), 0.62f, {0.035f, 0.03f, 0.028f, 0.85f}, Shadow, 0, 0.3f, 1});
        c.out.add(M::CampStones, instance(place(ring, 0)));
    }

    static void fall(Ctx& c, vec3 at) {
        if (c.dt <= 0 || c.snow > 0.5f || !c.onScreen(at, 3) || !c.seen({at.x, at.z})) return;
        const auto often = [&](float perSecond) { return Effects::random() < perSecond * c.dt; };
        const vec3 step = at + kOut * 0.36f + kSide * 0.10f + vec3(0, 0.90f, 0), pool = at + kOut * 0.72f + kSide * 0.10f + vec3(0, 0.13f, 0);
        if (often(9)) c.fx.spawn({.look = {pool + kSide * Effects::random(-0.35f, 0.35f) + kOut * Effects::random(-0.1f, 0.25f), Effects::random(0.10f, 0.20f), {0.80f, 0.86f, 0.88f, 0.26f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                                  .velocity = {Effects::random(-0.1f, 0.1f), Effects::random(0.12f, 0.34f), Effects::random(-0.1f, 0.1f)}, .drag = 0.6f, .life = Effects::random(0.9f, 1.8f), .grow = 0.22f});
        if (often(16)) {
            const vec3 from = Effects::random() < 0.5f ? step : pool;
            c.fx.spawn({.look = {from + kSide * Effects::random(-0.25f, 0.25f), Effects::random(0.014f, 0.030f), {0.86f, 0.92f, 0.94f, 0.9f}, Drop, 0, Effects::random(), 0},
                        .velocity = kOut * Effects::random(0.0f, 0.7f) + kSide * Effects::random(-0.6f, 0.6f) + vec3(0, Effects::random(0.6f, 1.5f), 0), .gravity = 6, .life = Effects::random(0.25f, 0.5f)});
        }
        if (often(2.2f)) c.fx.spawn({.look = {pool + kOut * Effects::random(0.0f, 0.3f) + kSide * Effects::random(-0.2f, 0.2f), 0.10f, {0.86f, 0.93f, 0.94f, 0.55f}, Ripple, 0, Effects::random(), 1}, .life = 1.5f, .grow = 0.42f});
    }
};

}  // namespace

std::unique_ptr<Part> makeLandmarks() { return std::make_unique<Landmarks>(); }

}  // namespace game
