// What people put on the earth they have dug, and round it: lids and covers for pits, a house under turf, fences of brush, walls of
// pointed trunks. Walls are made of half pieces that reach from the middle of a tile to its edge along +Z, so that they turn every corner.
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "engine/hands.h"
#include "game/carving.h"
#include "game/models.h"

namespace game {
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();
const vec3 kOut = glm::normalize(vec3(1, 0, 1)), kSide = glm::normalize(vec3(1, 0, -1));

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }
mat4 stood(vec3 at, vec3 looks, float size = 1, float nod = 0) {
    const vec3 z = glm::normalize(looks), x = glm::normalize(glm::cross(vec3(0, 1, 0), z)), y = glm::cross(z, x);
    return glm::rotate(mat4(vec4(x * size, 0), vec4(y * size, 0), vec4(z * size, 0), vec4(at, 1)), nod, vec3(1, 0, 0));
}
void strip(MeshBuilder& b, vec3 top, vec3 end, float wide, uint32_t rgb, float dye) {
    b.of(Matter::Hide).color(rgb).team(dye).wind(0.7f, 0).leaf(top, end, wide);
    b.team(0).wind(0, 0);
}
void grass(MeshBuilder& b, vec3 at, float tall, int blades, uint32_t seed) {
    constexpr uint32_t tones[] = {0x6f7044, 0x8a7d50, 0x5e6440, 0xa08f60};
    b.of(Matter::Grass).team(0.7f);        // of the colour of the meadow round about
    for (int i = 0; i < blades; ++i) {
        const uint32_t h = seed + static_cast<uint32_t>(i) * 7;
        const float a = hash01(h) * kTau, r = 0.05f * hash01(h + 1), up = tall * (0.6f + 0.6f * hash01(h + 2));
        b.color(tones[h % 4]).wind(0, 0.4f).blade(at + polar(a, r, -0.02f), at + polar(a, r + up * 0.45f, up), 0.010f + 0.005f * hash01(h + 3), up * 0.25f, 2);
    }
    b.wind(0, 0).team(0);
}

// --- pits ----------------------------------------------------------------------------------------

// Down there it is always cold. Poles, a skin and earth over it, and stones, so that no fox gets in.
void pitLid(MeshBuilder& b) {
    b.of(Matter::Earth).color(0x6a5540);
    carve(b, [](vec3 p) {
        const float r = glm::length(vec2(p.x, p.z) * vec2(1.0f, 1.06f)), ring = std::max(std::abs(r - 0.36f) - 0.02f, 0.0f);
        return glm::length(vec2(ring * 0.72f, p.y + 0.06f)) - 0.135f + 0.024f * lumps(p * 3.4f, 9);
    }, {-0.62f, -0.12f, -0.62f}, {0.62f, 0.20f, 0.62f}, 0.030f, [](vec3 p, vec3 n) { return vec3(0.72f + 0.35f * hash01(static_cast<uint32_t>((p.x + 2) * 14) * 31 + static_cast<uint32_t>((p.z + 2) * 14))) * (0.75f + 0.25f * n.y); });
    b.of(Matter::Plain).color(0x0c0806).blob({0, 0.015f, 0}, {0.30f, 0.03f, 0.30f}, 0, 4, 14);
    for (int k = 0; k < 7; ++k) {
        const uint32_t h = static_cast<uint32_t>(k) * 11 + 5;
        const float off = -0.27f + 0.09f * static_cast<float>(k);
        const vec3 mid = kSide * (off + jitter(h, 0.012f)) + vec3(0, 0.105f + 0.012f * hash01(h + 1), 0);
        pole(b, mid - kOut * (0.40f + jitter(h + 2, 0.05f)), mid + kOut * (0.42f + jitter(h + 3, 0.05f)), 0.026f, 0.021f, k % 3 == 1, 6);
    }
    pelt(b, lying({-0.05f, 0.145f, -0.06f}, 0.62f), {{0, 0}, {0.27f, 0.33f}, 0.1f, 0.016f, hideTone(5), 41});
    pelt(b, lying({0.10f, 0.160f, 0.03f}, 1.25f), {{0, 0}, {0.20f, 0.24f}, -0.15f, 0.022f, hideTone(8), 42, 0.8f});
    for (uint32_t k = 0; k < 7; ++k) rubble(b, polar(kTau * static_cast<float>(k) / 7 + jitter(k + 70, 0.25f), 0.27f + jitter(k + 80, 0.05f), 0.185f), vec3(0.070f, 0.050f, 0.060f) * (0.8f + 0.6f * hash01(k + 90)), k + 60);
    longBone(b, kOut * 0.36f - kSide * 0.24f + vec3(0, 0.19f, 0), kOut * 0.30f + kSide * 0.26f + vec3(0, 0.20f, 0), 0.030f);
    longBone(b, kOut * 0.44f - kSide * 0.10f + vec3(0, 0.10f, 0), kOut * 0.50f + kSide * 0.22f + vec3(0, 0.09f, 0), 0.024f, 0xb3a482);
    pole(b, {-0.40f, -0.1f, 0.34f}, {-0.43f, 0.62f, 0.37f}, 0.020f, 0.013f, false, 6);         // so that it can be found under the snow
    strip(b, {-0.43f, 0.60f, 0.37f}, {-0.36f, 0.34f, 0.43f}, 0.034f, 0x9c3a22, 1);
    strip(b, {-0.43f, 0.57f, 0.37f}, {-0.47f, 0.36f, 0.44f}, 0.026f, 0xd8ceb6, 0);
}

// Rods laid across, twigs across those, grass over everything: it holds a hare.
void pitCover(MeshBuilder& b) {
    auto sag = [](vec3 p) { return 0.045f - 0.05f * std::max(1 - 5 * glm::dot(p, p), 0.0f); };
    for (int way = 0; way < 2; ++way)
        for (int k = 0; k < 6; ++k) {
            const uint32_t h = static_cast<uint32_t>(way * 40 + k * 7) + 3;
            const float off = -0.36f + 0.145f * static_cast<float>(k) + jitter(h, 0.03f), half = std::sqrt(std::max(0.27f - off * off, 0.02f)) * (0.95f + 0.2f * hash01(h + 1)), turn = jitter(h + 2, 0.12f);
            const vec3 along = way ? vec3(std::cos(turn), 0, std::sin(turn)) : vec3(std::sin(turn), 0, std::cos(turn)), mid = way ? vec3(0, 0, off) : vec3(off, 0, 0);
            const float r = way ? 0.009f : 0.014f;
            b.of(Matter::Bark).color(h % 3 ? 0x6b5848 : 0x7f6b55).bough({mid - along * half + vec3(0, 0.03f, 0), mid + vec3(0, sag(mid) + 0.008f * static_cast<float>(way), 0), mid + along * half + vec3(0, 0.03f, 0)}, {r, r, r * 0.6f}, 5, 3);
        }
    constexpr uint32_t dry[] = {0x9a8a5c, 0x85794c, 0xb09c6a, 0x6f7044, 0x7a5a3a};
    for (int i = 0; i < 190; ++i) {                 // cut grass, thrown on
        const uint32_t h = 900 + static_cast<uint32_t>(i) * 9;
        const vec3 at = polar(static_cast<float>(i) * 2.39996f, 0.47f * std::sqrt(hash01(h)), 0), d = polar(hash01(h + 1) * kTau, 0.07f + 0.09f * hash01(h + 2), jitter(h + 3, 0.018f));
        b.of(Matter::Grass).color(dry[h % 5]).leaf(at - d * 0.5f + vec3(0, sag(at) + 0.018f, 0), at + d * 0.5f + vec3(0, sag(at) + 0.022f + 0.02f * hash01(h + 4), 0), 0.011f + 0.006f * hash01(h + 5));
    }
    for (int k = 0; k < 7; ++k) grass(b, polar(static_cast<float>(k) * 0.9f + 0.3f, 0.36f + 0.1f * hash01(static_cast<uint32_t>(k)), 0.0f), 0.13f, 7, 3000 + static_cast<uint32_t>(k) * 80);
    pole(b, {-0.46f, -0.08f, 0.44f}, {-0.48f, 0.36f, 0.46f}, 0.011f, 0.007f, false, 5);        // whoever knows the sign walks round it
    strip(b, {-0.48f, 0.35f, 0.46f}, {-0.42f, 0.18f, 0.50f}, 0.026f, 0x9c3a22, 1);
}

// The same after something has gone through it.
void pitBroken(MeshBuilder& b) {
    for (int k = 0; k < 13; ++k) {
        const uint32_t h = static_cast<uint32_t>(k) * 13 + 7;
        const float a = kTau * static_cast<float>(k) / 13 + jitter(h, 0.2f), in = 0.10f + 0.22f * hash01(h + 1);
        const vec3 from = polar(a, 0.60f + jitter(h + 2, 0.05f), 0.035f), to = polar(a + jitter(h + 3, 0.5f), in, -0.10f - 0.32f * hash01(h + 4));
        b.of(Matter::Bark).color(h % 3 ? 0x6b5848 : 0x7f6b55).bough({from, glm::mix(from, to, 0.42f) + vec3(0, 0.05f, 0), to}, {0.013f, 0.012f, 0.007f}, 5, 2);
        b.of(Matter::Wood).color(0xc4a878).blob(to, vec3(0.011f), 0.3f, 3, 5, h);
    }
    constexpr uint32_t dry[] = {0x9a8a5c, 0x85794c, 0xb09c6a, 0x6f7044};
    for (int i = 0; i < 90; ++i) {
        const uint32_t h = 1900 + static_cast<uint32_t>(i) * 9;
        const vec3 at = polar(static_cast<float>(i) * 2.39996f, 0.46f + 0.20f * hash01(h), 0.02f), d = polar(hash01(h + 1) * kTau, 0.08f + 0.07f * hash01(h + 2), jitter(h + 3, 0.02f));
        b.of(Matter::Grass).color(dry[h % 4]).leaf(at - d * 0.5f, at + d * 0.5f + vec3(0, 0.02f, 0), 0.012f);
    }
    pole(b, {-0.50f, -0.08f, 0.48f}, {-0.55f, 0.36f, 0.50f}, 0.011f, 0.007f, false, 5);
    strip(b, {-0.55f, 0.35f, 0.50f}, {-0.48f, 0.18f, 0.54f}, 0.026f, 0x9c3a22, 1);
}

// After the one at Pavlov: a pit for roasting between hot stones, and small ones round it in which water was made to boil.
void roastPit(MeshBuilder& b) {
    b.of(Matter::Earth).color(0x553a2d);                                                        // burnt red
    carve(b, [](vec3 p) {
        const float r = glm::length(vec2(p.x, p.z)), rim = std::max(std::abs(r - 0.47f) - 0.04f, 0.0f);
        return glm::length(vec2(rim * 0.7f, p.y + 0.05f)) - 0.078f + 0.022f * lumps(p * 3.8f, 21);
    }, {-0.70f, -0.10f, -0.70f}, {0.70f, 0.10f, 0.70f}, 0.032f, [](vec3, vec3 n) { return vec3(0.70f + 0.30f * n.y); });
    auto course = [&](int n, float r, float y, vec3 size, uint32_t rgb, uint32_t seed) {
        for (int k = 0; k < n; ++k) {
            const uint32_t h = seed + static_cast<uint32_t>(k) * 13;
            rubble(b, polar(kTau * (static_cast<float>(k) + 0.5f * static_cast<float>(seed % 2)) / static_cast<float>(n) + jitter(h, 0.08f), r * (1 + jitter(h + 1, 0.05f)), y + jitter(h + 2, 0.015f)), size * (0.8f + 0.45f * hash01(h + 3)), h, rgb);
        }
    };
    course(12, 0.47f, 0.045f, {0.105f, 0.060f, 0.085f}, 0x8a8276, 11);
    course(10, 0.36f, -0.11f, {0.095f, 0.075f, 0.070f}, 0x4a403a, 402);
    course(8, 0.27f, -0.25f, {0.085f, 0.070f, 0.070f}, 0x332b27, 801);
    b.of(Matter::Plain).color(0x120d0a).blob({0, -0.36f, 0}, {0.30f, 0.05f, 0.30f}, 0.2f, 4, 14, 3);
    int k = 0;
    for (const vec2 at : {vec2(-0.50f, 0.56f), vec2(0.55f, 0.53f), vec2(0.60f, -0.46f)}) {         // lined with skin, a hot stone in the water
        const vec3 mid(at.x, 0.012f, at.y);
        const uint32_t h = 1300 + static_cast<uint32_t>(k++) * 50;
        b.of(Matter::Hide).color(hideTone(h % 7)).blob(mid + vec3(0, 0.006f, 0), {0.165f, 0.024f, 0.165f}, 0.22f, 4, 15, h);
        b.of(Matter::Plain).color(0x1b1a16).blob(mid + vec3(0, 0.022f, 0), {0.125f, 0.010f, 0.125f}, 0, 3, 15);
        for (int i = 0; i < 6; ++i) rubble(b, mid + polar(static_cast<float>(i) * 1.05f + 0.3f, 0.150f, 0.034f), vec3(0.036f, 0.025f, 0.030f), h + static_cast<uint32_t>(i));
        for (uint32_t i = 0; i < 2; ++i) rubble(b, mid + vec3(0.04f - 0.07f * static_cast<float>(i), 0.036f, 0.03f * static_cast<float>(i)), vec3(0.040f, 0.027f, 0.035f), h + 9 + i, 0x7c726a);
    }
    longBone(b, {-0.62f, 0.05f, -0.30f}, {-0.36f, 0.06f, -0.60f}, 0.034f);                      // a rib to rake the embers with
    longBone(b, {-0.66f, 0.03f, -0.02f}, {-0.60f, 0.03f, 0.22f}, 0.020f, 0xb3a482);
}
void roastStones(MeshBuilder& b) {
    for (uint32_t k = 0; k < 10; ++k) rubble(b, polar(static_cast<float>(k) * 2.4f, 0.075f * std::sqrt(static_cast<float>(k)), -0.27f + 0.03f * hash01(k + 30)), vec3(0.075f, 0.058f, 0.066f) * (0.85f + 0.4f * hash01(k + 40)), k + 2100, 0x8a8078);
}
void roastMound(MeshBuilder& b) {
    b.of(Matter::Earth).color(0x6a5540);
    carve(b, [](vec3 p) {
        const float r = glm::length(vec2(p.x, p.z));
        return (p.y - 0.30f * std::exp(-r * r * 6.0f) + 0.05f + 0.05f * r) * 0.8f + 0.030f * lumps(p * 3.6f, 33);
    }, {-0.56f, -0.08f, -0.56f}, {0.56f, 0.36f, 0.56f}, 0.032f, [](vec3 p, vec3 n) { return vec3(0.70f + 0.35f * hash01(static_cast<uint32_t>((p.x + 2) * 14) * 31 + static_cast<uint32_t>((p.z + 2) * 14))) * (0.72f + 0.28f * n.y); });
    for (uint32_t k = 0; k < 6; ++k) rubble(b, polar(kTau * static_cast<float>(k) / 6 + jitter(k + 70, 0.3f), 0.25f + jitter(k + 80, 0.08f), 0.19f), vec3(0.060f, 0.040f, 0.052f) * (0.8f + 0.5f * hash01(k + 90)), k + 2300);
    for (uint32_t k = 0; k < 5; ++k) pelt(b, lying(polar(kTau * static_cast<float>(k) / 5 + 0.4f, 0.37f, 0.07f), static_cast<float>(k) * 1.26f), {{0, 0}, {0.13f, 0.10f}, 0.15f, 0.014f, hideTone(k + 2), k + 60});    // skins under the earth keep the meat clean
}

void peg(MeshBuilder& b) {          // where the work will be
    pole(b, {0, -0.15f, 0}, {0.02f, 0.40f, 0.01f}, 0.018f, 0.014f, true, 6);
    cord(b, {{0.02f, 0.33f, 0.01f}, {0.035f, 0.33f, 0.03f}, {0.0f, 0.33f, 0.035f}, {0.0f, 0.325f, 0.0f}}, 0.006f);
    strip(b, {0.02f, 0.37f, 0.015f}, {0.10f, 0.20f, 0.05f}, 0.030f, 0x9c3a22, 1);
}

// --- the earth house -----------------------------------------------------------------------------

float roofAt(vec2 p) {              // of turf, over a floor that lies two feet lower than the grass outside
    const float r = glm::length(p);
    return 0.98f * std::pow(std::max(1 - std::pow(r / 1.52f, 2.3f), 0.0f), 0.62f) - 0.05f;
}
void earthHouse(MeshBuilder& b) {
    auto way = [](vec3 p) { return vec2(glm::dot(p, kOut), glm::dot(p, kSide)); };
    auto mound = [&](vec3 p) {
        const vec2 q = way(p);
        const float body = (p.y - roofAt({p.x, p.z}) + 0.045f * lumps(p * 1.7f, 21) + 0.018f * lumps(p * 5.1f, 22)) * 0.62f;
        const float wide = 0.33f - 0.04f * p.y, door = std::max({std::abs(q.y) - wide, 0.42f - q.x, p.y - 0.66f});           // the way in, down a ramp
        const float hole = std::max(glm::length(vec2(p.x + 0.10f, p.z + 0.10f)) - 0.17f, 0.55f - p.y);
        return std::max({body, glm::length(vec2(p.x, p.z)) - 1.56f, -door, -hole});
    };
    b.of(Matter::Earth).color(0x625e42);
    carve(b, mound, {-1.62f, -0.22f, -1.62f}, {1.62f, 1.12f, 1.62f}, 0.052f, [&](vec3 p, vec3 n) {
        const vec2 q = way(p);
        const float bare = glm::smoothstep(0.24f, 0.02f, p.y + 0.10f * lumps(p * 2.3f, 23)), inside = glm::smoothstep(0.01f, -0.04f, std::max(std::abs(q.y) - 0.35f, 0.44f - q.x)) * glm::smoothstep(0.9f, 0.3f, n.y);
        const vec3 turf = glm::mix(vec3(0.70f, 0.82f, 0.60f), vec3(1.12f, 1.02f, 0.88f), 0.5f + 0.5f * lumps(p * 2.9f, 24)), earth(1.00f, 0.80f, 0.74f);
        return glm::mix(glm::mix(turf, earth, bare), vec3(0.40f, 0.28f, 0.22f), inside);
    });
    b.of(Matter::Plain).color(0x0d0907);        // dark in there
    b.flat(true).quad(kOut * 0.60f - kSide * 0.40f - vec3(0, 0.60f, 0), kOut * 0.60f + kSide * 0.40f - vec3(0, 0.60f, 0), kOut * 0.60f + kSide * 0.36f + vec3(0, 0.72f, 0), kOut * 0.60f - kSide * 0.36f + vec3(0, 0.72f, 0));
    b.flat(false).blob({-0.10f, 0.66f, -0.10f}, {0.19f, 0.05f, 0.19f}, 0, 4, 12);
    // the doorway: thigh bones of mammoths for posts, a tusk over it, a skin pushed aside
    for (float side : {-1.0f, 1.0f}) {
        const vec3 foot = kOut * 1.10f + kSide * (side * 0.37f);
        longBone(b, foot - vec3(0, 0.42f, 0), foot + vec3(0, 0.60f, 0) - kOut * 0.06f, 0.062f, 0xc4b795);
        longBone(b, foot - kOut * 0.30f + kSide * (side * 0.02f) - vec3(0, 0.42f, 0), foot - kOut * 0.34f + vec3(0, 0.66f, 0), 0.055f, 0xb8a986);
    }
    pole(b, kOut * 1.06f - kSide * 0.52f + vec3(0, 0.66f, 0), kOut * 1.06f + kSide * 0.52f + vec3(0, 0.68f, 0), 0.052f, 0.046f);
    tusk(b, {kOut * 1.14f - kSide * 0.60f + vec3(0, 0.62f, 0), kOut * 1.20f - kSide * 0.28f + vec3(0, 0.78f, 0), kOut * 1.20f + kSide * 0.10f + vec3(0, 0.83f, 0), kOut * 1.15f + kSide * 0.46f + vec3(0, 0.76f, 0), kOut * 1.04f + kSide * 0.70f + vec3(0, 0.62f, 0)}, 0.066f);
    for (float side : {-1.0f, 1.0f}) lashing(b, kOut * 1.10f + kSide * (side * 0.38f) + vec3(0, 0.66f, 0), kSide, 0.062f);
    const Chart curtain = [](vec2 p) { return kOut * (0.98f + 0.03f * std::sin(p.x * 34)) - kSide * (0.20f + p.x * 0.80f) + vec3(0, 0.10f + p.y, 0); };
    pelt(b, curtain, {{0, 0.12f}, {0.19f, 0.44f}, 0.05f, 0.012f, hideTone(4), 91, 0.75f});
    // rafters come out under the turf, great bones lie along its foot
    for (int k = 0; k < 13; ++k) {
        const uint32_t h = static_cast<uint32_t>(k) * 17 + 300;
        const float a = kPi / 4 + 0.52f + (kTau - 1.04f) * static_cast<float>(k) / 12 + jitter(h, 0.05f);
        pole(b, polar(a, 1.06f, 0.44f), polar(a, 1.60f + jitter(h + 1, 0.05f), 0.02f), 0.034f, 0.028f, k % 4 == 2, 6);
        if (k % 3 == 0) jaw(b, glm::rotate(stood(polar(a + 0.12f, 1.50f, 0.03f), polar(a, 1, 0), 0.80f), -1.2f, vec3(1, 0, 0)));
        else if (k % 3 == 1) { const vec3 p = polar(a + 0.12f, 1.50f, 0.05f), t = polar(a + 0.12f + kPi / 2, 1, 0); longBone(b, p - t * 0.22f, p + t * 0.22f + vec3(0, 0.02f, 0), 0.042f, h % 2 ? 0xcfc3a4 : 0xb3a482); }
        else rubble(b, polar(a + 0.12f, 1.49f, 0.04f), vec3(0.13f, 0.09f, 0.11f) * (0.8f + 0.4f * hash01(h + 2)), h + 3);
    }
    skull(b, Head::Mammoth, stood(kOut * 1.02f + kSide * 0.86f + vec3(0, 0.30f, 0), kOut + kSide * 0.4f, 0.66f, 0.05f));
    skull(b, Head::Reindeer, stood(kOut * 1.10f + vec3(0, 0.80f, 0), kOut, 0.9f, 0.2f));
    for (uint32_t k = 0; k < 9; ++k) rubble(b, vec3(-0.10f, 0, -0.10f) + polar(kTau * static_cast<float>(k) / 9, 0.24f, 0.90f), vec3(0.075f, 0.052f, 0.062f) * (0.85f + 0.4f * hash01(k + 420)), k + 430);
    for (int i = 0; i < 120; ++i) {             // it goes on growing up there
        const uint32_t h = 5000 + static_cast<uint32_t>(i) * 90;
        const float r = 1.42f * std::sqrt(hash01(h)), a = static_cast<float>(i) * 2.39996f;
        const vec3 p = polar(a, r, 0);
        const vec2 q = way(p);
        if ((std::abs(q.y) < 0.42f && q.x > 0.35f) || glm::length(vec2(p.x + 0.1f, p.z + 0.1f)) < 0.32f) continue;
        grass(b, p + vec3(0, roofAt({p.x, p.z}) - 0.02f, 0), 0.12f + 0.07f * hash01(h + 1), 7, h);
    }
}

// --- fences --------------------------------------------------------------------------------------

void fenceHalf(MeshBuilder& b, uint32_t seed) {
    for (int k = 0; k < 3; ++k) {               // stakes
        const uint32_t h = seed + static_cast<uint32_t>(k) * 17;
        const float z = 0.05f + 0.17f * static_cast<float>(k) + jitter(h, 0.02f), side = k % 2 ? 0.030f : -0.030f;
        pole(b, {side, -0.30f, z}, {side * 0.4f + jitter(h + 1, 0.05f), 0.78f + 0.22f * hash01(h + 2), z + jitter(h + 3, 0.05f)}, 0.024f, 0.014f, false, 6);
    }
    for (int k = 0; k < 4; ++k) {               // long rods woven through them
        const uint32_t h = seed + 100 + static_cast<uint32_t>(k) * 19;
        const float y = 0.16f + 0.17f * static_cast<float>(k) + jitter(h, 0.03f), s = k % 2 ? 0.040f : -0.040f;
        b.of(Matter::Bark).color(h % 3 ? 0x6b5848 : 0x826e58).bough({{s, y, -0.05f}, {-s, y + jitter(h + 1, 0.03f), 0.13f}, {s, y + jitter(h + 2, 0.03f), 0.31f}, {-s, y, 0.55f}}, {0.013f, 0.013f, 0.012f, 0.010f}, 5, 3);
    }
    constexpr uint32_t twig[] = {0x5e4c3e, 0x74614d, 0x4f4036, 0x8a765e};
    for (int k = 0; k < 26; ++k) {              // brushwood pushed in, every way
        const uint32_t h = seed + 300 + static_cast<uint32_t>(k) * 13;
        const float z = 0.52f * hash01(h), y = 0.02f + 0.42f * hash01(h + 1), lean = jitter(h + 2, 0.30f);
        const vec3 from(jitter(h + 3, 0.085f), y, z), to = from + vec3(jitter(h + 4, 0.17f), 0.30f + 0.26f * hash01(h + 5), lean), mid = glm::mix(from, to, 0.5f) + vec3(jitter(h + 6, 0.05f), 0, jitter(h + 7, 0.04f));
        b.of(Matter::Bark).color(twig[h % 4]).wind(0, 0.12f).tube({from, mid, to}, {0.0085f, 0.006f, 0.0018f}, 4);
        b.tube({mid, mid + (to - from) * 0.28f + vec3(jitter(h + 8, 0.10f), 0.03f, jitter(h + 9, 0.10f))}, {0.0045f, 0.0012f}, 3);
    }
    b.of(Matter::Spray).team(0);
    for (int k = 0; k < 9; ++k) {               // some still with its leaves on
        const uint32_t h = seed + 800 + static_cast<uint32_t>(k) * 11;
        const vec3 at(jitter(h, 0.07f), 0.18f + 0.45f * hash01(h + 1), 0.5f * hash01(h + 2)), d(jitter(h + 3, 0.12f), 0.13f + 0.06f * hash01(h + 4), jitter(h + 5, 0.12f));
        b.color(k % 3 ? 0x7a6038 : 0x67683c).wind(0.05f, 0.25f).card(at, at + d, polar(hash01(h + 6) * kTau, 0.060f, 0), 0.010f, 0.02f);
    }
    b.wind(0, 0);
}

void trunk(MeshBuilder& b, float z, float r, float tall, uint32_t h) {
    const vec3 foot(jitter(h, 0.012f), -0.38f, z), top(jitter(h + 1, 0.022f), tall, z + jitter(h + 2, 0.012f)), tip = top + vec3(jitter(h + 3, 0.012f), 0.21f + 0.05f * hash01(h + 4), 0);
    b.of(Matter::Bark).color(h % 3 == 0 ? 0x75614e : h % 3 == 1 ? 0x67554a : 0x7f6a53).bough({foot, glm::mix(foot, top, 0.5f) + vec3(jitter(h + 5, 0.012f), 0, 0), top}, {r * 1.06f, r, r * 0.94f}, 9, 2);
    b.of(Matter::Wood).color(0xb89a6e).tube({top - vec3(0, 0.05f, 0), top + vec3(0, 0.012f, 0), glm::mix(top, tip, 0.55f), tip}, {r * 0.70f, r * 0.93f, r * 0.50f, 0.006f}, 7);      // hewn to a point
}
void palisadeHalf(MeshBuilder& b, uint32_t seed) {
    for (int k = 0; k < 4; ++k) {
        const uint32_t h = seed + static_cast<uint32_t>(k) * 23;
        trunk(b, 0.064f + 0.126f * static_cast<float>(k), 0.062f + 0.008f * hash01(h + 6), 1.18f + 0.17f * hash01(h + 7), h);
    }
    for (const float y : {0.46f, 0.98f}) {      // held together by a rail on the inside and out
        for (const float s : {-1.0f, 1.0f}) pole(b, {s * 0.086f, y + s * 0.015f, -0.02f}, {s * 0.086f, y - s * 0.012f, 0.52f}, 0.026f, 0.024f, s > 0, 6);
        lashing(b, {0, y, 0.127f}, {0, 0, 1}, 0.108f);
        lashing(b, {0, y, 0.379f}, {0, 0, 1}, 0.106f);
    }
    b.of(Matter::Earth).color(0x5e4e3c);        // rammed round their feet
    carve(b, [&](vec3 p) { return (glm::length(vec2(p.x * 0.42f, p.y + 0.07f)) - 0.105f + 0.022f * lumps(p * 5.0f, seed)) * 0.8f; }, {-0.26f, -0.10f, -0.03f}, {0.26f, 0.09f, 0.53f}, 0.035f);
}

void gate(MeshBuilder& b) {         // the wall runs along Z
    for (const float s : {-1.0f, 1.0f}) {
        const vec3 foot(0, -0.4f, s * 0.41f), top(0.01f, 1.62f, s * 0.40f);
        b.of(Matter::Bark).color(s > 0 ? 0x6f5c4a : 0x7a6652).bough({foot, glm::mix(foot, top, 0.5f) + vec3(0.012f, 0, 0), top}, {0.092f, 0.086f, 0.078f}, 11, 3);
        b.of(Matter::Wood).color(0xb89a6e).tube({top - vec3(0, 0.03f, 0), top + vec3(0, 0.012f, 0), top + vec3(0, 0.10f, 0)}, {0.06f, 0.074f, 0.03f}, 9);
        lashing(b, {0.01f, 1.40f, s * 0.40f}, {0, 0, 1}, 0.098f);
        b.of(Matter::Earth).color(0x6a5540).blob({0, -0.03f, s * 0.41f}, {0.21f, 0.11f, 0.17f}, 0.25f, 4, 10, 7);
        for (int k = 0; k < 3; ++k) strip(b, {0.09f, 1.36f, s * (0.22f + 0.09f * static_cast<float>(k))}, {0.12f, 1.36f - 0.24f - 0.06f * static_cast<float>((k + 1) % 3), s * (0.23f + 0.09f * static_cast<float>(k))}, 0.026f, k == 1 ? 0xd8ceb6 : 0x9c3a22, k == 1 ? 0.0f : 1.0f);
    }
    pole(b, {0.02f, 1.40f, -0.60f}, {0.02f, 1.42f, 0.60f}, 0.060f, 0.052f, false, 9);
    skull(b, Head::Horse, stood({0.10f, 1.50f, 0}, {1, 0, 0}, 1.0f, 0.2f));
    skull(b, Head::Horse, stood({-0.06f, 1.50f, 0}, {-1, 0, 0}, 1.0f, 0.2f));
}
void gateDoor(MeshBuilder& b) {     // hangs at the origin, reaches 0.66 along +Z
    for (int k = 0; k < 6; ++k) {
        const uint32_t h = static_cast<uint32_t>(k) * 9 + 60;
        pole(b, {0, 0.05f, 0.04f + 0.116f * static_cast<float>(k)}, {jitter(h, 0.01f), 1.14f + 0.08f * hash01(h + 1), 0.04f + 0.116f * static_cast<float>(k)}, 0.036f, 0.030f, k % 3 == 1, 7);
    }
    for (const float y : {0.28f, 0.92f}) {
        pole(b, {0.045f, y, -0.02f}, {0.045f, y + 0.01f, 0.68f}, 0.024f, 0.021f, true, 6);
        for (const float z : {0.10f, 0.36f, 0.58f}) lashing(b, {0.02f, y, z}, {0, 0, 1}, 0.046f);
    }
    pole(b, {0.050f, 0.30f, 0.05f}, {0.050f, 0.92f, 0.62f}, 0.021f, 0.018f, false, 6);
}

}  // namespace

void sculptWorks(Models& m) {
    struct Shape { M id; void (*sculpt)(MeshBuilder&); };
    constexpr Shape shapes[] = {
        {M::PitLid, pitLid}, {M::PitCover, pitCover}, {M::PitBroken, pitBroken}, {M::RoastPit, roastPit}, {M::RoastStones, roastStones}, {M::RoastMound, roastMound}, {M::Peg, peg}, {M::EarthHouse, earthHouse},
        {M::FenceA, [](MeshBuilder& b) { fenceHalf(b, 11); }}, {M::FenceB, [](MeshBuilder& b) { fenceHalf(b, 5011); }},
        {M::PalisadeA, [](MeshBuilder& b) { palisadeHalf(b, 31); }}, {M::PalisadeB, [](MeshBuilder& b) { palisadeHalf(b, 7031); }},
        {M::Gate, gate}, {M::GateDoor, gateDoor}};
    std::array<MeshBuilder, std::size(shapes)> made;
    std::array<engine::MeshRange, std::size(shapes)> range;
    engine::manyHands(made.size(), [&](size_t i) { shapes[i].sculpt(made[i]), range[i] = made[i].finish(); });
    for (size_t i = 0; i < made.size(); ++i) range[i].first += m.builder.append(made[i]), m.range[static_cast<size_t>(shapes[i].id)] = range[i];
}

}  // namespace game
