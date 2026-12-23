// The camp: buildings and building sites, the fire that keeps everyone alive, its smoke and light,
// and the weather that falls on all of it.
#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using engine::hash01;
using engine::MeshBuilder;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {

constexpr float kPi = glm::pi<float>();
constexpr uint32_t kHides[] = {0x7d664c, 0x67503c, 0x8a7356, 0x564233, 0x735a42};
constexpr uint32_t kBone = 0xd6c8a6, kWood = 0x604630, kBark = 0x46332a, kChar = 0x2a211d, kDark = 0x1c120e,
                   kThong = 0x2e2018, kRock = 0x7e756a, kFlint = 0x57565c, kAsh = 0x4d453f;
constexpr float kRackBar = 1.2f;    // height the food hangs from

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }

// --- sculpting -------------------------------------------------------------------------------

// A stick: never quite straight.
void pole(MeshBuilder& b, vec3 from, vec3 to, float r0, float r1, uint32_t rgb = kWood, int sides = 5) {
    const uint32_t h = static_cast<uint32_t>(std::abs(from.x * 913 + from.z * 571 + to.y * 337 + to.x * 131)) + 1;
    const vec3 mid = (from + to) * 0.5f + vec3(jitter(h, 0.035f), jitter(h + 1, 0.02f), jitter(h + 2, 0.035f));
    b.color(rgb).tube({from, mid, to}, {r0, (r0 + r1) * 0.55f, r1}, sides);
}

void rock(MeshBuilder& b, vec3 at, vec3 r, uint32_t seed, uint32_t rgb = kRock) {
    b.color(rgb).flat(true).blob(at, r, 0.28f, 4, 7, seed);
    b.flat(false);
}

// A curved ivory tusk through four points, thick at the root.
void tusk(MeshBuilder& b, vec3 root, vec3 a, vec3 c, vec3 tip, float r) {
    b.color(kBone).tube({root, a, c, tip}, {r, r * 0.85f, r * 0.55f, 0.008f}, 6);
}

// Thongs wound round a joint.
void lashing(MeshBuilder& b, vec3 at, float r) {
    b.color(kThong).ink(0.5f).blob(at, {r, r * 0.7f, r}, 0.2f, 4, 6, 3);
    b.ink(1);
}

// Pigment blown around nobody's hand: a palm and five splayed fingers, lying on a surface facing n.
void handPrint(MeshBuilder& b, vec3 p, vec3 n, float size) {
    n = glm::normalize(n);
    const vec3 u = glm::normalize(glm::cross(vec3(0, 1, 0), n)), v = glm::cross(n, u);
    auto at = [&](float x, float y) { return p + n * 0.025f + u * (x * size) + v * (y * size); };
    b.color(0x9c3a22).team(1).ink(0).flat(true);
    for (int i = 0; i < 7; ++i) {
        const float a0 = 2 * kPi * static_cast<float>(i) / 7, a1 = 2 * kPi * static_cast<float>(i + 1) / 7;
        b.tri(at(0, -0.1f), at(std::cos(a0) * 0.4f, std::sin(a0) * 0.42f - 0.1f), at(std::cos(a1) * 0.4f, std::sin(a1) * 0.42f - 0.1f));
    }
    constexpr float fingers[5][2] = {{2.9f, 0.72f}, {2.05f, 0.92f}, {1.62f, 1.02f}, {1.2f, 0.95f}, {0.7f, 0.82f}};
    for (const auto& f : fingers) {
        const vec2 d(std::cos(f[0]), std::sin(f[0])), s(-d.y * 0.09f, d.x * 0.09f), o(0, -0.1f);
        const vec2 a = o + d * 0.3f, e = o + d * f[1];
        b.quad(at(a.x - s.x, a.y - s.y), at(e.x - s.x, e.y - s.y), at(e.x + s.x, e.y + s.y), at(a.x + s.x, a.y + s.y));
    }
    b.team(0).ink(1).flat(false);
}

// A seam sewn with sinew: short dark ticks across the line from a to b.
void stitches(MeshBuilder& b, vec3 from, vec3 to, vec3 n, int count) {
    n = glm::normalize(n);
    const vec3 along = glm::normalize(to - from), across = glm::normalize(glm::cross(n, along)) * 0.05f;
    b.color(kThong).ink(0);
    for (int i = 0; i < count; ++i) {
        const vec3 p = glm::mix(from, to, (static_cast<float>(i) + 0.5f) / static_cast<float>(count)) + n * 0.02f;
        b.tube({p - across - along * 0.012f, p + across + along * 0.012f}, {0.011f, 0.011f}, 4);
    }
    b.ink(1);
}

// One stretched hide: a flat panel in its own shade, sometimes patched with the tribe's pigment.
void hide(MeshBuilder& b, vec3 p0, vec3 p1, vec3 p2, vec3 p3, uint32_t seed) {
    const float pick = hash01(seed * 37 + 5);
    b.color(kHides[seed * 7 % 5]).team(pick > 0.8f ? 0.8f : 0.0f).flat(true);
    b.quad(p0, p1, p2, p3);
    b.team(0).flat(false);
}

void hut(MeshBuilder& b) {
    constexpr int kSides = 12, kRings = 5;
    constexpr float t[kRings + 1] = {0, 0.2f, 0.42f, 0.64f, 0.83f, 0.96f};
    auto at = [&](int i, int j) {
        const float a = 2 * kPi * static_cast<float>(j % kSides) / kSides;
        const uint32_t h = static_cast<uint32_t>(i * 41 + j % kSides * 7);
        const float r = 0.9f * std::pow(std::cos(t[i] * kPi / 2), 0.72f) * (1 + jitter(h, 0.08f));
        const float y = i == 0 ? -0.1f : 1.38f * std::sin(t[i] * kPi / 2) + jitter(h + 3, 0.045f);
        return vec3(std::cos(a) * r, y, std::sin(a) * r);
    };
    b.color(0x3a291d).blob({0, -0.25f, 0}, {0.88f, 0.28f, 0.88f}, 0.06f, 4, 12, 5);
    for (int i = 0; i < kRings; ++i)
        for (int j = 0; j < kSides; ++j) {
            if (j == 1 && i < 3) continue;  // the doorway, facing +X+Z
            hide(b, at(i, j + 1), at(i, j), at(i + 1, j), at(i + 1, j + 1), static_cast<uint32_t>(i * 3 + j * 5));
        }
    auto dark = [](vec3 p) { return vec3(p.x * 0.8f, p.y, p.z * 0.8f); };
    b.color(kDark).flat(true);
    for (int i = 0; i < 3; ++i) b.quad(dark(at(i, 2)), dark(at(i, 1)), dark(at(i + 1, 1)), dark(at(i + 1, 2)));
    b.flat(false);
    // seams
    for (int j = 0; j < kSides; j += 2)
        for (int i = 0; i < 3; ++i) {
            const vec3 a = at(i, j), c = at(i + 1, j);
            stitches(b, a, c, {a.x, 0.4f, a.z}, 3);
        }
    for (int j : {0, 2, 3, 4, 11}) stitches(b, at(2, j), at(2, j + 1), at(2, j) + at(2, j + 1) + vec3(0, 0.5f, 0), 4);
    // the frame pokes out of the smoke hole
    for (int k = 0; k < 6; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 13 + 2);
        const float a = 2 * kPi * static_cast<float>(k) / 6 + jitter(h, 0.4f);
        const vec3 d(std::cos(a), 0, std::sin(a));
        pole(b, d * 0.32f + vec3(0, 1.22f, 0), -d * (0.2f + hash01(h) * 0.18f) + vec3(0, 1.68f + hash01(h + 1) * 0.3f, 0), 0.032f, 0.018f);
    }
    lashing(b, {0, 1.42f, 0}, 0.11f);
    // mammoth tusks arch over the door
    const vec3 f = glm::normalize(vec3(1, 0, 1)), s = glm::normalize(vec3(1, 0, -1));
    for (float side : {-1.0f, 1.0f})
        tusk(b, f * 0.98f + s * (side * 0.34f), f * 1.02f + s * (side * 0.42f) + vec3(0, 0.55f, 0),
             f * 0.90f + s * (side * 0.30f) + vec3(0, 1.02f, 0), f * 0.74f - s * (side * 0.10f) + vec3(0, 1.36f, 0), 0.085f);
    lashing(b, f * 0.77f + vec3(0, 1.30f, 0), 0.07f);
    // jawbones and stones weigh down the hem
    for (int k = 0; k < 11; ++k) {
        const float a = 2 * kPi * (static_cast<float>(k) / 11) + 1.45f;
        if (std::abs(a - kPi * 2.25f) < 0.4f) continue;
        const vec3 p(std::cos(a) * 0.92f, 0.04f, std::sin(a) * 0.92f);
        if (k % 3 == 0)
            b.color(kBone).tube({p + vec3(-p.z, 0, p.x) * 0.2f, p * 1.07f + vec3(0, 0.05f, 0), p - vec3(-p.z, -0.1f, p.x) * 0.2f},
                                {0.05f, 0.07f, 0.035f}, 5);
        else
            rock(b, p, {0.13f, 0.09f, 0.11f}, static_cast<uint32_t>(k + 20));
    }
    for (int j : {0, 3}) {
        const vec3 p = (at(1, j) + at(1, j + 1) + at(2, j) + at(2, j + 1)) * 0.25f;
        handPrint(b, p, {p.x, 0.45f, p.z}, 0.2f);
    }
}

void lodge(MeshBuilder& b) {
    constexpr int kAlong = 6, kUp = 4;
    constexpr float kBack = -1.3f, kFront = 1.05f;
    // side +1 is the wall facing +Z; t runs from the ground to the ridge
    auto at = [&](int i, int j, float side) {
        const float u = static_cast<float>(i) / kAlong, t = static_cast<float>(j) / kUp;
        const uint32_t h = static_cast<uint32_t>(i * 53 + j * 11 + (side > 0 ? 1 : 500));
        const float ridge = 1.72f - 0.2f * std::sin(u * kPi) + 0.12f * u;
        const float z = 1.15f * (1 - t) * (1 + 0.45f * t) * (1 + jitter(h, 0.05f));
        const float x = glm::mix(kBack, kFront, u) + (i > 0 && i < kAlong ? jitter(h + 2, 0.06f) : 0.0f);
        return vec3(x, j == 0 ? -0.1f : ridge * t + (j < kUp ? jitter(h + 1, 0.04f) : 0.0f), side * z);
    };
    for (float side : {1.0f, -1.0f})
        for (int i = 0; i < kAlong; ++i)
            for (int j = 0; j < kUp; ++j) {
                const uint32_t seed = static_cast<uint32_t>(i * 5 + j * 3 + (side > 0 ? 1 : 4));
                if (side > 0) hide(b, at(i, j, side), at(i + 1, j, side), at(i + 1, j + 1, side), at(i, j + 1, side), seed);
                else hide(b, at(i + 1, j, side), at(i, j, side), at(i, j + 1, side), at(i + 1, j + 1, side), seed);
            }
    for (int j = 0; j < kUp; ++j) {  // gable ends
        hide(b, at(kAlong, j, 1), at(kAlong, j, -1), at(kAlong, j + 1, -1), at(kAlong, j + 1, 1), static_cast<uint32_t>(j + 3));
        hide(b, at(0, j, -1), at(0, j, 1), at(0, j + 1, 1), at(0, j + 1, -1), static_cast<uint32_t>(j + 1));
    }
    for (int i = 1; i < kAlong; ++i)
        for (int j = 0; j < kUp - 1; ++j)
            if (i % 2 == 0 || j == 0) stitches(b, at(i, j, 1), at(i, j + 1, 1), {0, 0.6f, 1}, 3);
    for (int i = 0; i < kAlong; ++i) stitches(b, at(i, 2, 1), at(i + 1, 2, 1), {0, 0.6f, 1}, 3);
    // ridge beam and crossed gable poles
    std::vector<vec3> spine;
    for (int i = 0; i <= kAlong; ++i) spine.push_back(at(i, kUp, 1) + vec3(0, 0.02f, 0));
    b.color(kWood).tube(spine, std::vector<float>(spine.size(), 0.07f), 6);
    for (float x : {kBack - 0.04f, kFront + 0.04f})
        for (float side : {1.0f, -1.0f}) {
            const float top = x > 0 ? 1.84f : 1.72f;
            pole(b, {x, -0.1f, side * 1.2f}, {x + side * 0.05f, top + 0.45f, -side * 0.38f}, 0.06f, 0.03f);
        }
    lashing(b, {kFront + 0.04f, 1.84f, 0}, 0.11f);
    // poles laid on the hides against the wind
    for (int i : {1, 3, 5}) pole(b, at(i, 0, 1) + vec3(0, 0, 0.08f), at(i, kUp, 1) + vec3(0.1f, 0.3f, -0.1f), 0.04f, 0.02f);
    // door
    const float x = kFront + 0.05f;
    b.color(kDark).flat(true);
    b.quad({x, -0.1f, 0.42f}, {x, -0.1f, -0.42f}, {x, 0.78f, -0.27f}, {x, 1.02f, 0.02f});
    b.tri({x, -0.1f, 0.42f}, {x, 1.02f, 0.02f}, {x, 0.74f, 0.3f});
    b.flat(false);
    for (float side : {-1.0f, 1.0f})
        tusk(b, {x + 0.1f, 0, side * 0.52f}, {x + 0.16f, 0.62f, side * 0.56f}, {x + 0.14f, 1.02f, side * 0.34f}, {x + 0.1f, 1.14f, -side * 0.06f}, 0.09f);
    // antlers over the door, with the skull they came on
    const vec3 head(x + 0.16f, 1.26f, 0);
    b.color(kBone).blob(head, {0.09f, 0.14f, 0.1f}, 0.1f, 5, 7, 8);
    b.color(kDark).ink(0).blob(head + vec3(0.085f, 0.03f, 0.04f), {0.02f, 0.03f, 0.025f});
    b.blob(head + vec3(0.085f, 0.03f, -0.04f), {0.02f, 0.03f, 0.025f});
    b.ink(1).color(0xc9b48c);
    for (float side : {-1.0f, 1.0f}) {
        const vec3 a = head + vec3(0, 0.08f, side * 0.06f), m = head + vec3(0.08f, 0.3f, side * 0.46f), e = head + vec3(0.02f, 0.7f, side * 0.72f);
        b.tube({a, m, e}, {0.055f, 0.045f, 0.01f}, 5);
        b.tube({glm::mix(a, m, 0.6f), head + vec3(0.24f, 0.52f, side * 0.3f)}, {0.035f, 0.008f}, 5);
        b.tube({m, head + vec3(0.12f, 0.34f, side * 0.86f)}, {0.035f, 0.008f}, 5);
    }
    handPrint(b, {x + 0.005f, 0.5f, 0.66f}, {1, 0, 0}, 0.19f);
    handPrint(b, {x + 0.005f, 0.56f, -0.66f}, {1, 0, 0}, 0.19f);
    for (int i : {1, 4}) {
        const vec3 p = (at(i, 1, 1) + at(i + 1, 1, 1) + at(i, 2, 1) + at(i + 1, 2, 1)) * 0.25f;
        handPrint(b, p, {0, 0.55f, 1}, 0.22f);
    }
    rock(b, {1.3f, 0.02f, 0.85f}, {0.14f, 0.1f, 0.12f}, 9);
    rock(b, {-0.2f, 0.02f, 1.3f}, {0.12f, 0.08f, 0.1f}, 10);
    pole(b, {1.3f, -0.1f, -0.9f}, {1.22f, 1.25f, -0.82f}, 0.03f, 0.022f);  // a spear left by the door
    b.color(kFlint).tube({{1.22f, 1.25f, -0.82f}, {1.21f, 1.36f, -0.815f}, {1.2f, 1.48f, -0.81f}}, {0.02f, 0.055f, 0.004f}, 4);
}

// The heart of the camp: a standing stone raised by many hands, between the tusks of a mammoth.
void totem(MeshBuilder& b) {
    const vec3 o(-1.15f, 0, -1.15f), f = glm::normalize(vec3(1, 0, 1)), s = glm::normalize(vec3(1, 0, -1));
    auto at = [&](float across, float y, float out) { return o + s * across + vec3(0, y, 0) + f * out; };
    // the stone: five-sided, leaning a little, broken at the top
    const float ys[] = {-0.4f, 0.55f, 1.3f, 2.05f, 2.75f}, w[] = {0.52f, 0.47f, 0.41f, 0.35f, 0.17f}, d[] = {0.30f, 0.27f, 0.24f, 0.21f, 0.12f};
    b.color(0x67625b).flat(true).ink(0.8f);
    auto corner = [&](int ring, int k) {
        constexpr float cx[] = {-1.0f, -0.55f, 0.6f, 1.0f, 0.1f}, cz[] = {0.1f, 1.0f, 0.95f, -0.1f, -1.0f};
        const auto h = static_cast<uint32_t>(ring * 11 + k * 3 + 400);
        return at(cx[k % 5] * w[ring] + jitter(h, 0.05f) - 0.03f * static_cast<float>(ring), ys[ring] + (ring == 4 ? jitter(h + 1, 0.22f) : jitter(h + 1, 0.06f)), cz[k % 5] * d[ring] + jitter(h + 2, 0.03f));
    };
    for (int r = 0; r < 4; ++r)
        for (int k = 0; k < 5; ++k) b.quad(corner(r, k), corner(r, k + 1), corner(r + 1, k + 1), corner(r + 1, k));
    for (int k = 1; k < 4; ++k) b.tri(corner(4, 0), corner(4, k), corner(4, k + 1));
    b.flat(false);
    handPrint(b, at(-0.16f, 0.92f, 0.262f), f, 0.17f);
    handPrint(b, at(0.17f, 1.06f, 0.258f), f, 0.16f);
    handPrint(b, at(0.02f, 0.66f, 0.272f), f, 0.15f);
    handPrint(b, at(-0.10f, 1.42f, 0.245f), f, 0.17f);
    handPrint(b, at(0.14f, 1.62f, 0.235f), f, 0.14f);
    // two great tusks planted before it, bowing to each other over the fire's back
    for (float side : {-1.0f, 1.0f}) {
        b.ink(0.7f).color(0xa3957a).tube({at(side * 0.86f, -0.2f, 0.10f), at(side * 1.06f, 0.55f, 0.14f), at(side * 1.02f, 1.35f, 0.20f), at(side * 0.70f, 2.05f, 0.28f), at(side * 0.22f, 2.42f, 0.34f)},
                {0.13f, 0.135f, 0.115f, 0.08f, 0.012f}, 9);
        b.color(kThong).ink(0.4f).tube({at(side * 1.055f, 0.62f, 0.14f), at(side * 1.06f, 0.80f, 0.15f)}, {0.142f, 0.138f}, 9);
        for (int k = 0; k < 3; ++k) {  // strips of dyed hide stirring in the wind
            const vec3 p = at(side * (1.06f - 0.03f * static_cast<float>(k)), 0.64f, 0.27f + 0.02f * static_cast<float>(k)) + s * (0.09f * static_cast<float>(k - 1));
            b.color(k == 1 ? 0x9c3a22 : 0x5b4a3a).team(k == 1 ? 1.0f : 0.0f).wind(0.7f, 0).leaf(p, p - vec3(0.02f, 0.30f + 0.10f * hash01(static_cast<uint32_t>(k) + 9), 0), 0.05f);
            b.wind(0, 0).team(0);
        }
        rock(b, at(side * 0.86f, 0.03f, 0.22f), {0.22f, 0.15f, 0.18f}, side > 0 ? 91u : 92u, 0x67625b);
    }
    for (int k = 0; k < 9; ++k) {
        const float a = static_cast<float>(k) * 0.72f, r = 0.45f + 0.1f * hash01(static_cast<uint32_t>(k) + 60);
        rock(b, o + vec3(std::cos(a) * r, 0.02f, std::sin(a) * r), vec3(0.17f, 0.12f, 0.15f) * (0.7f + 0.6f * hash01(static_cast<uint32_t>(k) + 70)), static_cast<uint32_t>(k + 40));
    }
}

void leanTo(MeshBuilder& b) {
    const vec3 c(0.98f, 0, -1.02f);
    const vec3 a0 = c + vec3(-0.44f, 0.82f, 0.12f), a1 = c + vec3(0.4f, 0.93f, 0.2f);
    const vec3 g0 = c + vec3(-0.48f, -0.05f, -0.42f), g1 = c + vec3(0.48f, -0.05f, -0.36f);
    const vec3 m0 = glm::mix(g0, a0, 0.5f) - vec3(0, 0.07f, 0), m1 = glm::mix(g1, a1, 0.5f) - vec3(0, 0.05f, 0);
    const vec3 mt = glm::mix(a0, a1, 0.5f) - vec3(0, 0.06f, 0), mm = glm::mix(m0, m1, 0.5f) - vec3(0, 0.06f, 0),
               gm = glm::mix(g0, g1, 0.5f);
    auto both = [&](vec3 p0, vec3 p1, vec3 p2, vec3 p3, uint32_t seed) {
        hide(b, p0, p1, p2, p3, seed);
        hide(b, p3, p2, p1, p0, seed);
    };
    both(g0, gm, mm, m0, 1);
    both(gm, g1, m1, mm, 7);
    both(m0, mm, mt, a0, 4);
    both(mm, m1, a1, mt, 2);
    stitches(b, gm, mm, {0, 0.6f, 1}, 3);
    stitches(b, mm, mt, {0, 0.6f, 1}, 3);
    pole(b, c + vec3(-0.46f, -0.1f, 0.14f), a0 + vec3(-0.02f, 0.14f, 0), 0.045f, 0.03f);
    pole(b, c + vec3(0.42f, -0.1f, 0.24f), a1 + vec3(0.02f, 0.14f, 0), 0.045f, 0.03f);
    pole(b, a0 + vec3(-0.1f, 0, 0), a1 + vec3(0.1f, 0, 0), 0.03f, 0.03f);
    handPrint(b, glm::mix(m1, mt, 0.4f) + vec3(-0.05f, 0.02f, 0), {0, 0.7f, 0.7f}, 0.14f);
    // a sleeping fur under it
    b.color(0x6e5339).blob(c + vec3(0, 0.02f, -0.05f), {0.36f, 0.06f, 0.22f}, 0.2f, 4, 9, 11);
}

void hearthStones(MeshBuilder& b) {
    b.color(kAsh).ink(0.4f).blob({0, -0.02f, 0}, {0.66f, 0.055f, 0.66f}, 0.14f, 4, 13, 2);
    b.ink(1);
    for (int k = 0; k < 13; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 17 + 3);
        const float a = 2 * kPi * static_cast<float>(k) / 13 + jitter(h, 0.12f);
        rock(b, {std::cos(a) * 0.73f, 0.07f, std::sin(a) * 0.73f},
             {0.13f + hash01(h + 1) * 0.07f, 0.11f + hash01(h + 2) * 0.08f, 0.13f + hash01(h + 3) * 0.05f}, h, k % 4 == 1 ? 0x938775 : kRock);
    }
    // forked sticks carry the spit across the flames, side on to the eye
    const vec3 s = glm::normalize(vec3(1, 0, -1));
    for (float side : {-1.0f, 1.0f}) {
        const vec3 top = s * (side * 0.72f) + vec3(0, 1.0f, 0);
        pole(b, s * (side * 0.8f) - vec3(0, 0.1f, 0), top, 0.05f, 0.035f);
        pole(b, top, top + s * (side * 0.1f) + vec3(0, 0.14f, 0), 0.03f, 0.015f);
        pole(b, top, top - s * (side * 0.08f) + vec3(0, 0.13f, 0), 0.03f, 0.015f);
    }
    pole(b, -s * 0.84f + vec3(0, 1.02f, 0), s * 0.84f + vec3(0, 1.03f, 0), 0.025f, 0.025f, kBark);
    // where people sit: two logs, a fur, the knapper's litter and a few gnawed bones
    pole(b, {-1.3f, 0.09f, 0.05f}, {-1.18f, 0.09f, 0.95f}, 0.13f, 0.11f, kBark, 7);
    pole(b, {0.1f, 0.09f, 1.3f}, {0.95f, 0.09f, 1.12f}, 0.12f, 0.1f, kWood, 7);
    b.color(0xb99a6c).blob({0.95f, 0.1f, 1.115f}, {0.035f, 0.09f, 0.09f}, 0.08f, 4, 8, 13);
    b.color(0x75543a).blob({1.2f, -0.02f, 0.25f}, {0.25f, 0.045f, 0.4f}, 0.25f, 4, 11, 12);
    for (int k = 0; k < 5; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 7 + 200);
        rock(b, {1.05f + jitter(h, 0.25f), 0.04f, 0.9f + jitter(h + 1, 0.2f)}, {0.05f, 0.035f, 0.04f}, h, k % 2 ? kFlint : 0x8a8175);
    }
    for (float k : {0.0f, 1.0f}) {
        const vec3 a(-0.75f + 0.25f * k, 0.03f, 1.02f + 0.1f * k), c = a + vec3(0.2f, 0, -0.1f + 0.22f * k);
        b.color(kBone).tube({a, (a + c) * 0.5f, c}, {0.035f, 0.022f, 0.035f}, 5);
    }
}

void hearthLogs(MeshBuilder& b) {
    for (int k = 0; k < 6; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 29 + 1);
        const float a = 2 * kPi * static_cast<float>(k) / 6 + jitter(h, 0.3f);
        const vec3 d(std::cos(a), 0, std::sin(a)), tip = -d * 0.08f + vec3(0, 0.3f + hash01(h) * 0.12f, 0);
        const vec3 end = d * (0.54f + jitter(h + 1, 0.06f)) + vec3(0, 0.07f, 0);
        pole(b, end, glm::mix(end, tip, 0.55f), 0.075f, 0.07f, kBark, 6);
        pole(b, glm::mix(end, tip, 0.55f), tip, 0.07f, 0.045f, kChar, 6);
        b.color(0xb08a5c).blob(end, {0.06f, 0.06f, 0.06f}, 0.1f, 3, 6, h);
    }
}

void campStones(MeshBuilder& b) {
    b.color(kAsh).ink(0.4f).blob({0, -0.02f, 0}, {0.3f, 0.045f, 0.3f}, 0.15f, 4, 9, 6);
    b.ink(1);
    for (int k = 0; k < 8; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 23 + 9);
        const float a = 2 * kPi * static_cast<float>(k) / 8 + jitter(h, 0.15f);
        rock(b, {std::cos(a) * 0.35f, 0.04f, std::sin(a) * 0.35f}, {0.085f + hash01(h) * 0.04f, 0.07f + hash01(h + 1) * 0.04f, 0.085f}, h);
    }
    for (int k = 0; k < 4; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / 4 + 0.4f;
        const vec3 d(std::cos(a), 0, std::sin(a));
        pole(b, d * 0.33f + vec3(0, 0.05f, 0), -d * 0.04f + vec3(0, 0.24f, 0), 0.05f, 0.03f, k % 2 ? kBark : kChar, 6);
    }
}

void flame(MeshBuilder& b) {
    b.color(0xffa030).team(1);
    b.tube({{0, 0, 0}, {0.01f, 0.13f, 0}, {-0.05f, 0.4f, 0.02f}, {0.07f, 0.68f, -0.01f}, {-0.03f, 1.0f, 0}},
           {0.12f, 0.27f, 0.17f, 0.075f, 0.0f}, 7);
    b.tube({{0.1f, 0.1f, 0.02f}, {0.24f, 0.3f, 0.03f}, {0.21f, 0.6f, 0}}, {0.11f, 0.08f, 0.0f}, 5);
    b.tube({{-0.08f, 0.12f, -0.02f}, {-0.22f, 0.27f, 0}, {-0.21f, 0.47f, 0.02f}}, {0.09f, 0.06f, 0.0f}, 5);
}

void rack(MeshBuilder& b) {
    for (float x : {-0.82f, 0.82f}) {
        const vec3 top(x, kRackBar + 0.1f, 0);
        for (float z : {-0.66f, 0.66f}) pole(b, {x * 1.06f, -0.15f, z}, top + vec3(jitter(static_cast<uint32_t>(x * 7 + z * 19 + 40), 0.06f), 0.22f, -z * 0.22f), 0.055f, 0.032f);
        lashing(b, top, 0.09f);
        pole(b, {x, kRackBar, -0.46f}, {x, kRackBar, 0.46f}, 0.035f, 0.035f);
    }
    for (float z : {-0.42f, 0.0f, 0.42f}) pole(b, {-0.96f, kRackBar, z}, {0.98f, kRackBar + 0.02f, z}, 0.034f, 0.03f, kBark);
    b.color(0x9c3a22).team(1).wind(0.7f, 0).leaf({0.86f, kRackBar + 0.28f, 0}, {1.12f, kRackBar - 0.12f, 0.08f}, 0.09f);
    b.team(0).wind(0, 0);
    handPrint(b, {0.91f, 0.6f, 0.34f}, {1, 0.2f, 0.4f}, 0.13f);
    rock(b, {-0.7f, 0.04f, 0.7f}, {0.15f, 0.1f, 0.13f}, 61);
    rock(b, {0.45f, 0.02f, -0.75f}, {0.12f, 0.08f, 0.1f}, 62);
}

// Half a bar of food: strips of meat and two fish, hung at kRackBar around the origin's x.
void rackFood(MeshBuilder& b) {
    for (int k = 0; k < 5; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 31 + 4);
        const float x = -0.34f + 0.17f * static_cast<float>(k) + jitter(h, 0.02f), len = 0.3f + hash01(h + 1) * 0.22f;
        const vec3 top(x, kRackBar + 0.01f, 0);
        b.wind(0.5f, 0);
        if (k == 1 || k == 3) {
            const vec3 head = top - vec3(0, 0.1f, 0), tail = head - vec3(0.01f, len * 0.8f, 0);
            b.color(kThong).ink(0.3f).tube({top, head}, {0.01f, 0.01f}, 4);
            b.ink(0.8f).color(0x93917c).tube({head, glm::mix(head, tail, 0.3f), glm::mix(head, tail, 0.75f), tail}, {0.025f, 0.075f, 0.035f, 0.012f}, 6);
            b.color(0x6d6a58).leaf(tail, tail + vec3(0.07f, -0.1f, 0.01f), 0.03f);
            b.leaf(tail, tail + vec3(-0.07f, -0.1f, -0.01f), 0.03f);
            b.color(kDark).ink(0).blob(head + vec3(0.02f, -0.05f, 0.05f), {0.014f, 0.014f, 0.014f}, 0, 3, 5);
        } else {
            b.ink(0.8f).color(k == 2 ? 0x7a2c22 : 0x93402c)
                .tube({top, top - vec3(jitter(h + 2, 0.04f), len * 0.5f, 0), top - vec3(jitter(h + 3, 0.05f), len, 0)}, {0.035f, 0.07f, 0.022f}, 4);
            b.color(0xd2a478).ink(0).tube({top - vec3(0, 0.05f, -0.05f), top - vec3(0.01f, len * 0.7f, -0.055f)}, {0.014f, 0.008f}, 4);
        }
        b.ink(1).wind(0, 0);
    }
}

void stockpile(MeshBuilder& b) {
    // a low fence round the back and sides, open towards the eye
    const vec2 posts[] = {{0.9f, 0.55f}, {0.92f, -0.3f}, {0.9f, -0.9f}, {0.1f, -0.93f}, {-0.9f, -0.9f}, {-0.93f, 0}, {-0.9f, 0.9f}, {-0.2f, 0.93f}};
    for (size_t i = 0; i < std::size(posts); ++i) {
        const vec3 p(posts[i].x, 0, posts[i].y);
        const float top = 0.48f + hash01(static_cast<uint32_t>(i + 70)) * 0.22f;
        pole(b, p - vec3(0, 0.2f, 0), p + vec3(0, top, 0), 0.065f, 0.045f);
        if (!i) continue;
        const vec3 q(posts[i - 1].x, 0, posts[i - 1].y);
        pole(b, q + vec3(0, 0.34f, 0), p + vec3(0, 0.38f, 0), 0.028f, 0.028f, kBark);
        lashing(b, p + vec3(0, 0.37f, 0), 0.065f);
    }
    for (int i = 0; i < 4; ++i) {  // platform of split logs that keeps the wood dry
        const float z = -0.55f + 0.26f * static_cast<float>(i);
        pole(b, {-0.8f, 0.04f, z}, {-0.02f, 0.04f, z + 0.03f}, 0.07f, 0.065f, kBark, 6);
    }
    b.color(0x75543a).blob({0.45f, -0.01f, 0.1f}, {0.42f, 0.05f, 0.55f}, 0.18f, 4, 10, 71);  // a hide for the flint
    const vec3 flag(-0.9f, 0.66f, 0.9f);
    pole(b, flag - vec3(0, 0.3f, 0), flag + vec3(0, 0.45f, 0), 0.03f, 0.02f);
    b.color(0x9c3a22).team(1).flat(true).wind(0, 0.6f);
    const vec3 a = flag + vec3(0, 0.44f, 0), c = flag + vec3(0, 0.12f, 0), tip = flag + vec3(0.4f, 0.24f, -0.12f);
    b.tri(a, c, tip);
    b.tri(a, tip, c);
    b.team(0).flat(false).wind(0, 0);
    handPrint(b, {0.97f, 0.34f, 0.55f}, {1, 0, 0}, 0.1f);
}

// Contents, centred on their own spot so they can grow with the store.
void pileWood(MeshBuilder& b) {
    constexpr float at[][2] = {{-0.3f, 0.12f}, {0, 0.12f}, {0.3f, 0.12f}, {-0.15f, 0.35f}, {0.15f, 0.35f}, {0, 0.57f}};
    for (int i = 0; i < 6; ++i) {
        const uint32_t h = static_cast<uint32_t>(i * 19 + 80);
        const vec3 a(at[i][0] + jitter(h, 0.03f), at[i][1], -0.5f + jitter(h + 1, 0.09f)), c(at[i][0], at[i][1] + jitter(h + 2, 0.03f), 0.45f + jitter(h + 3, 0.09f));
        pole(b, a, c, 0.14f, 0.125f, i % 2 ? kBark : kWood, 7);
        b.color(0xc09a68).ink(0.4f).blob(c, {0.1f, 0.1f, 0.035f}, 0.05f, 4, 8, h);
        b.color(0x8a6840).ink(0).blob(c + vec3(0, 0, 0.03f), {0.04f, 0.04f, 0.012f}, 0.05f, 3, 6, h);
        b.ink(1);
    }
}

void pileStone(MeshBuilder& b) {
    constexpr float at[][3] = {{-0.18f, 0.1f, 0.2f}, {0.2f, 0.1f, 0.14f}, {0, 0.1f, -0.22f}, {-0.02f, 0.27f, 0.05f}, {0.16f, 0.22f, -0.14f}, {-0.2f, 0.22f, -0.08f}};
    for (int i = 0; i < 6; ++i)
        rock(b, {at[i][0], at[i][1], at[i][2]}, {0.19f, 0.14f, 0.17f}, static_cast<uint32_t>(i + 90), i % 2 ? kFlint : 0x8a8175);
    b.color(0x3d3c44).flat(true);
    b.tube({{-0.02f, 0.3f, 0.05f}, {0.05f, 0.46f, 0.06f}, {0.14f, 0.58f, 0.02f}}, {0.09f, 0.06f, 0.0f}, 4);
    b.flat(false);
}

// 1x1x1: scaled to whatever is going up.
void scaffold(MeshBuilder& b) {
    constexpr float h = 0.5f;
    const vec3 corners[] = {{h, 0, h}, {h, 0, -h}, {-h, 0, -h}, {-h, 0, h}};
    for (int i = 0; i < 4; ++i) {
        const vec3 p = corners[i], q = corners[(i + 1) % 4];
        pole(b, p - vec3(0, 0.15f, 0), p * 0.93f + vec3(0, 1.0f + 0.08f * hash01(static_cast<uint32_t>(i + 100)), 0), 0.022f, 0.016f);
        for (float y : {0.42f, 0.86f}) {
            pole(b, p * 0.97f + vec3(0, y, 0), q * 0.96f + vec3(0, y + 0.03f, 0), 0.012f, 0.012f, kBark, 4);
            lashing(b, p * 0.96f + vec3(0, y, 0), 0.028f);
        }
        pole(b, p + vec3(0, 0.05f, 0), q * 0.96f + vec3(0, 0.42f, 0), 0.01f, 0.01f, kBark, 4);
    }
}

void hideFrame(MeshBuilder& b) {
    const vec3 s = glm::normalize(vec3(1, 0, -1)), f = glm::normalize(vec3(1, 0, 1));
    const vec3 o = f * -0.25f;
    auto at = [&](float x, float y) { return o + s * x + vec3(0, y, 0) - f * (y * 0.16f); };
    for (float x : {-0.85f, 0.85f}) {
        pole(b, at(x, -0.15f), at(x * 0.97f, 1.62f), 0.06f, 0.04f);
        pole(b, at(x, 1.3f), at(x * 0.95f, 0) - f * 0.7f, 0.04f, 0.045f, kBark);
        lashing(b, at(x, 1.45f), 0.085f);
        lashing(b, at(x, 0.22f), 0.08f);
    }
    pole(b, at(-1.0f, 1.45f), at(1.0f, 1.47f), 0.045f, 0.04f);
    pole(b, at(-0.95f, 0.22f), at(0.95f, 0.2f), 0.04f, 0.04f);
    // the hide itself: neck, legs and belly pulled out to points
    const vec2 rim[] = {{-0.2f, 1.28f}, {0.2f, 1.28f}, {0.62f, 1.24f}, {0.46f, 0.92f}, {0.5f, 0.7f}, {0.64f, 0.4f}, {0.2f, 0.42f}, {-0.2f, 0.42f}, {-0.64f, 0.4f}, {-0.5f, 0.7f}, {-0.46f, 0.92f}, {-0.62f, 1.24f}};
    b.flat(true);
    for (size_t i = 0; i < std::size(rim); ++i) {
        const vec2 p = rim[i], q = rim[(i + 1) % std::size(rim)];
        const vec3 m = at(0, 0.84f) + f * 0.04f;
        b.color(i % 3 ? 0xb08a5e : 0xa27c52);
        b.tri(m, at(p.x, p.y), at(q.x, q.y));
        b.tri(m, at(q.x, q.y), at(p.x, p.y));
    }
    b.flat(false).color(kThong).ink(0.4f);
    for (const vec2 c : {vec2(-0.62f, 1.24f), vec2(0.62f, 1.24f), vec2(0.64f, 0.4f), vec2(-0.64f, 0.4f), vec2(-0.2f, 1.28f), vec2(0.2f, 1.28f)}) {
        const vec2 e(c.x * 1.32f, c.y > 0.8f ? 1.45f : 0.22f);
        b.tube({at(c.x, c.y), at(e.x, e.y)}, {0.014f, 0.014f}, 4);
    }
    b.ink(1);
    handPrint(b, at(0.0f, 0.86f) + f * 0.05f, f, 0.2f);
    // one more pegged out on the ground, and the scraper left on it
    const vec3 g = f * 0.55f + s * 0.1f;
    b.color(0x75543a).blob(g - vec3(0, 0.01f, 0), {0.42f, 0.04f, 0.3f}, 0.3f, 4, 11, 31);
    for (int k = 0; k < 6; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / 6 + 0.3f;
        const vec3 p = g + vec3(std::cos(a) * 0.46f, 0, std::sin(a) * 0.34f);
        pole(b, p - vec3(0, 0.05f, 0), p + vec3(0.01f, 0.12f, 0), 0.018f, 0.014f, kBone, 4);
    }
    rock(b, g + vec3(0.06f, 0.05f, 0.02f), {0.08f, 0.03f, 0.05f}, 33, kFlint);
}

void workshop(MeshBuilder& b) {
    // a windbreak of hides leaning over the knapper, open towards the eye
    const vec3 a0(-0.95f, 1.3f, 0.45f), a1(0.45f, 1.3f, -0.95f), g0(-1.0f, -0.05f, 0.1f), g1(0.1f, -0.05f, -1.0f);
    auto both = [&](vec3 p, vec3 q, vec3 r, vec3 t, uint32_t seed) { hide(b, p, q, r, t, seed); hide(b, t, r, q, p, seed); };
    constexpr int kPanels = 4;
    for (int k = 0; k < kPanels; ++k) {
        const float u = static_cast<float>(k) / kPanels, v = static_cast<float>(k + 1) / kPanels;
        const vec3 sag(-0.07f, 0, -0.07f);
        const vec3 lo0 = glm::mix(g0, g1, u), lo1 = glm::mix(g0, g1, v), hi0 = glm::mix(a0, a1, u), hi1 = glm::mix(a0, a1, v);
        const vec3 m0 = (lo0 + hi0) * 0.5f + sag, m1 = (lo1 + hi1) * 0.5f + sag;
        both(lo0, lo1, m1, m0, static_cast<uint32_t>(k * 3 + 1));
        both(m0, m1, hi1, hi0, static_cast<uint32_t>(k * 5 + 2));
        if (k) stitches(b, lo0 + vec3(0.03f, 0, 0.03f), hi0 + vec3(0.03f, 0, 0.03f), {1, 0.3f, 1}, 5);
    }
    pole(b, {-0.9f, -0.1f, 0.5f}, a0 + vec3(0, 0.2f, 0), 0.05f, 0.035f);
    pole(b, {0.5f, -0.1f, -0.9f}, a1 + vec3(0, 0.2f, 0), 0.05f, 0.035f);
    pole(b, a0 - vec3(0.1f, 0, -0.1f), a1 + vec3(0.1f, 0, -0.1f), 0.04f, 0.04f);
    // the anvil stone, a core, and a hundred years of chips
    rock(b, {0.05f, 0.1f, 0.05f}, {0.32f, 0.22f, 0.28f}, 41, 0x8d8477);
    rock(b, {0.02f, 0.36f, 0.04f}, {0.11f, 0.1f, 0.1f}, 42, kFlint);
    for (int k = 0; k < 12; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 11 + 300);
        rock(b, {0.35f + jitter(h, 0.42f), 0.02f, 0.4f + jitter(h + 1, 0.42f)}, {0.05f, 0.025f, 0.04f}, h, k % 3 ? kFlint : 0x8a8175);
    }
    // heaped bones and antlers
    for (int k = 0; k < 7; ++k) {
        const uint32_t h = static_cast<uint32_t>(k * 13 + 400);
        const vec3 c(-0.45f + jitter(h, 0.2f), 0.06f + 0.05f * static_cast<float>(k % 3), 0.7f + jitter(h + 1, 0.16f)), d(0.22f * std::cos(static_cast<float>(k)), 0.02f, 0.22f * std::sin(static_cast<float>(k)));
        b.color(kBone).tube({c - d, c, c + d}, {0.05f, 0.03f, 0.05f}, 5);
    }
    b.color(0xc9b48c).tube({{0.75f, 0.02f, -0.35f}, {0.82f, 0.35f, -0.3f}, {0.7f, 0.7f, -0.42f}}, {0.045f, 0.035f, 0.008f}, 5);
    b.tube({{0.82f, 0.33f, -0.3f}, {0.95f, 0.55f, -0.15f}}, {0.03f, 0.006f}, 5);
    b.tube({{0.79f, 0.2f, -0.31f}, {0.62f, 0.42f, -0.18f}}, {0.03f, 0.006f}, 5);
    handPrint(b, glm::mix((a0 + a1) * 0.5f, (g0 + g1) * 0.5f, 0.35f) + vec3(-0.02f, 0, -0.02f), {1, 0.2f, 1}, 0.24f);
}

void smokehouse(MeshBuilder& b) {
    constexpr int kSides = 9, kRings = 4;
    auto at = [&](int i, int j) {
        const float a = 2 * kPi * static_cast<float>(j % kSides) / kSides + 0.35f, t = static_cast<float>(i) / kRings;
        const float r = 0.82f - 0.6f * t + jitter(static_cast<uint32_t>(i * 17 + j % kSides * 5), 0.04f);
        return vec3(std::cos(a) * r, -0.08f + 1.9f * t, std::sin(a) * r);
    };
    for (int i = 0; i < kRings; ++i)
        for (int j = 0; j < kSides; ++j) {
            if (i == 0 && j == 0) continue;
            hide(b, at(i, j + 1), at(i, j), at(i + 1, j), at(i + 1, j + 1), static_cast<uint32_t>(i * 5 + j * 3 + 2));
        }
    b.color(kDark).flat(true);
    auto in = [](vec3 p) { return vec3(p.x * 0.8f, p.y, p.z * 0.8f); };
    b.quad(in(at(0, 1)), in(at(0, 0)), in(at(1, 0)), in(at(1, 1)));
    b.flat(false);
    b.color(kChar).ink(0.5f).blob({0, 1.8f, 0}, {0.22f, 0.07f, 0.22f}, 0.15f, 4, 9, 3);
    b.ink(1);
    for (int j = 0; j < kSides; j += 2)
        for (int i = 0; i < 3; ++i) stitches(b, at(i, j), at(i + 1, j), {at(i, j).x, 0.4f, at(i, j).z}, 3);
    for (int k = 0; k < 5; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / 5;
        const vec3 d(std::cos(a), 0, std::sin(a));
        pole(b, d * 0.24f + vec3(0, 1.7f, 0), -d * 0.12f + vec3(0, 2.15f, 0), 0.03f, 0.018f);
    }
    // meat waiting its turn on a low bar
    pole(b, {0.15f, -0.1f, 0.95f}, {0.15f, 0.85f, 0.92f}, 0.035f, 0.03f);
    pole(b, {0.95f, -0.1f, 0.15f}, {0.92f, 0.85f, 0.15f}, 0.035f, 0.03f);
    pole(b, {0.1f, 0.8f, 0.97f}, {0.97f, 0.8f, 0.1f}, 0.025f, 0.025f, kBark);
    for (int k = 0; k < 4; ++k) {
        const vec3 top = glm::mix(vec3(0.15f, 0.79f, 0.93f), vec3(0.93f, 0.79f, 0.15f), 0.2f + 0.2f * static_cast<float>(k));
        b.color(k % 2 ? 0x7a2c22 : 0x93402c).ink(0.8f).tube({top, top - vec3(0, 0.2f, 0), top - vec3(0.01f, 0.4f, 0)}, {0.03f, 0.065f, 0.02f}, 4);
    }
    b.ink(1);
}

void boneHouse(MeshBuilder& b) {
    b.color(0x3a291d).blob({0, 0.0f, 0}, {1.22f, 1.5f, 1.22f}, 0.05f, 6, 14, 5);
    for (int j = 0; j < 14; ++j) {  // patched hides show between the bones
        const float a0 = 2 * kPi * static_cast<float>(j) / 14, a1 = 2 * kPi * static_cast<float>(j + 1) / 14;
        for (int i = 0; i < 3; ++i) {
            const float t0 = 0.36f + 0.3f * static_cast<float>(i), t1 = t0 + 0.3f;
            auto p = [&](float a, float t) { return vec3(std::cos(a) * 1.27f * std::cos(t), 1.56f * std::sin(t), std::sin(a) * 1.27f * std::cos(t)); };
            hide(b, p(a1, t0), p(a0, t0), p(a0, t1), p(a1, t1), static_cast<uint32_t>(j * 3 + i * 7));
        }
    }
    const vec3 f = glm::normalize(vec3(1, 0, 1)), s = glm::normalize(vec3(1, 0, -1));
    // herringbone wall of jawbones, three courses
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 18; ++k) {
            const float a = 2 * kPi * (static_cast<float>(k) + 0.5f * static_cast<float>(row % 2)) / 18;
            const vec3 d(std::cos(a), 0, std::sin(a)), side(-d.z, 0, d.x);
            if (glm::dot(d, f) > 0.93f) continue;
            const float r = 1.36f - 0.06f * static_cast<float>(row), y = 0.06f + 0.24f * static_cast<float>(row);
            b.color(k % 4 == 0 ? 0xbfae88 : kBone).tube({d * r - side * 0.2f + vec3(0, y + 0.16f, 0), d * (r + 0.05f) + vec3(0, y, 0), d * r + side * 0.2f + vec3(0, y + 0.16f, 0)}, {0.05f, 0.085f, 0.045f}, 5);
        }
    // long bones and tusks hold the roof down
    for (int k = 0; k < 7; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / 7 + 1.3f;
        const vec3 d(std::cos(a), 0, std::sin(a));
        if (glm::dot(d, f) > 0.85f) continue;
        tusk(b, d * 1.24f + vec3(0, 0.72f, 0), d * 1.12f + vec3(0, 1.12f, 0), d * 0.7f + vec3(0, 1.5f, 0), d * 0.15f + vec3(0, 1.72f, 0), 0.075f);
    }
    // a doorway of two great tusks under a skull
    b.color(kDark).flat(true);
    b.quad(f * 1.3f - s * 0.4f - vec3(0, 0.1f, 0), f * 1.3f + s * 0.4f - vec3(0, 0.1f, 0), f * 1.24f + s * 0.32f + vec3(0, 0.75f, 0), f * 1.24f - s * 0.32f + vec3(0, 0.75f, 0));
    b.quad(f * 1.3f + s * 0.4f - vec3(0, 0.1f, 0), f * 1.3f - s * 0.4f - vec3(0, 0.1f, 0), f * 1.24f - s * 0.32f + vec3(0, 0.75f, 0), f * 1.24f + s * 0.32f + vec3(0, 0.75f, 0));
    b.flat(false);
    for (float side : {-1.0f, 1.0f})
        tusk(b, f * 1.36f + s * (side * 0.5f), f * 1.5f + s * (side * 0.66f) + vec3(0, 0.6f, 0), f * 1.42f + s * (side * 0.4f) + vec3(0, 1.12f, 0), f * 1.3f - s * (side * 0.06f) + vec3(0, 1.32f, 0), 0.11f);
    const vec3 skull = f * 1.16f + vec3(0, 1.22f, 0);
    b.color(kBone).blob(skull, {0.24f, 0.27f, 0.24f}, 0.1f, 6, 9, 8);
    b.blob(skull + f * 0.14f - vec3(0, 0.17f, 0), {0.13f, 0.17f, 0.13f}, 0.08f, 5, 8, 9);
    b.color(kDark).ink(0);
    for (float side : {-1.0f, 1.0f}) b.blob(skull + f * 0.2f + s * (side * 0.12f) + vec3(0, 0.02f, 0), {0.045f, 0.055f, 0.045f});
    b.ink(1);
    handPrint(b, vec3(1.02f, 0.98f, -0.32f) * 1.04f, {1, 0.7f, -0.3f}, 0.2f);
    handPrint(b, vec3(-0.32f, 0.98f, 1.02f) * 1.04f, {-0.3f, 0.7f, 1}, 0.2f);
}

void spiritPole(MeshBuilder& b) {
    const vec3 f = glm::normalize(vec3(1, 0, 1)), s = glm::normalize(vec3(1, 0, -1));
    b.color(0x6a4a30).tube({{0, -0.3f, 0}, {0.02f, 0.5f, 0}, {-0.01f, 1.1f, 0}, {0, 1.75f, 0}}, {0.13f, 0.11f, 0.1f, 0.07f}, 7);
    for (float y : {0.4f, 0.72f, 1.04f}) b.color(0x9c3a22).team(1).tube({{0, y, 0}, {0, y + 0.09f, 0}}, {0.128f, 0.122f}, 8);
    b.team(0);
    const vec3 head(0, 1.86f, 0);  // the bear watches
    b.color(kBone).blob(head, {0.17f, 0.16f, 0.17f}, 0.08f, 6, 9, 8);
    b.blob(head + f * 0.17f - vec3(0, 0.06f, 0), {0.1f, 0.08f, 0.1f}, 0.06f, 5, 8, 9);
    b.color(kDark).ink(0);
    for (float side : {-1.0f, 1.0f}) b.blob(head + f * 0.12f + s * (side * 0.09f) + vec3(0, 0.03f, 0), {0.035f, 0.04f, 0.035f});
    b.ink(1);
    for (float side : {-1.0f, 1.0f}) {
        b.color(0xc9b48c).tube({head + s * (side * 0.1f) + vec3(0, 0.1f, 0), head + s * (side * 0.34f) + vec3(0, 0.26f, 0), head + s * (side * 0.4f) + vec3(0, 0.55f, 0)}, {0.04f, 0.03f, 0.006f}, 5);
        b.tube({head + s * (side * 0.3f) + vec3(0, 0.23f, 0), head + s * (side * 0.54f) + vec3(0, 0.34f, 0)}, {0.025f, 0.005f}, 5);
        const vec3 t = s * (side * 0.12f) + vec3(0, 1.5f, 0);  // a fur hangs at either side
        b.color(side > 0 ? 0x6e5339 : 0x8b857a).wind(0.7f, 0).leaf(t, t + s * (side * 0.16f) - vec3(0, 0.62f, 0), 0.12f);
        b.wind(0, 0);
    }
    for (int k = 0; k < 7; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / 7;
        rock(b, {std::cos(a) * 0.32f, 0.03f, std::sin(a) * 0.32f}, {0.1f, 0.08f, 0.09f}, static_cast<uint32_t>(k + 120), k % 2 ? 0x938775 : kRock);
    }
}

// A sapling bent down over a hare's path, held by a peg, with a loop of cord hanging from its tip.
void snareFrame(MeshBuilder& b) {
    b.color(0x6a5136).tube({{-0.38f, -0.2f, -0.3f}, {-0.4f, 0.4f, -0.32f}, {-0.3f, 0.82f, -0.22f}, {-0.05f, 0.98f, 0}, {0.18f, 0.86f, 0.18f}}, {0.034f, 0.03f, 0.024f, 0.017f, 0.01f}, 5);
    for (float d : {-1.0f, 1.0f}) b.tube({{0.2f + d * 0.17f, -0.12f, 0.2f - d * 0.17f}, {0.2f + d * 0.16f, 0.42f, 0.2f - d * 0.16f}}, {0.024f, 0.016f}, 4);
    b.color(0x8f7a55).tube({{0.02f, 0.4f, 0.38f}, {0.38f, 0.4f, 0.02f}}, {0.014f, 0.014f}, 4);
    b.color(0xd8c494).ink(0.4f).tube({{0.18f, 0.86f, 0.18f}, {0.2f, 0.4f, 0.2f}}, {0.008f, 0.008f}, 3);
    std::vector<vec3> loop;
    std::vector<float> thin;
    for (int i = 0; i <= 12; ++i) {
        const float a = 2 * kPi * static_cast<float>(i) / 12, r = 0.12f * std::sin(a);
        loop.push_back({0.2f + r * 0.7071f, 0.27f + 0.13f * std::cos(a), 0.2f - r * 0.7071f});
        thin.push_back(0.009f);
    }
    b.tube(loop, thin, 3);
    b.ink(1).color(0x9c3a22).team(1).leaf({-0.3f, 0.82f, -0.22f}, {-0.42f, 0.56f, -0.1f}, 0.06f);
    b.team(0);
}
void hare(MeshBuilder& b) {
    b.color(0x9a7c56).blob({0, -0.34f, 0}, {0.085f, 0.19f, 0.095f}, 0.06f, 6, 8, 5);
    b.color(0xd9cdb4).blob({0, -0.36f, 0.045f}, {0.055f, 0.15f, 0.06f}, 0.05f, 5, 7, 6);
    b.color(0x8c6f4c).blob({0, -0.09f, 0.03f}, {0.055f, 0.06f, 0.075f}, 0.05f, 5, 7, 7);
    for (float d : {-1.0f, 1.0f}) {
        b.color(0x8c6f4c).leaf({d * 0.02f, -0.05f, 0}, {d * 0.075f, 0.12f, -0.05f}, 0.045f);
        b.tube({{d * 0.045f, -0.2f, 0.04f}, {d * 0.05f, -0.36f, 0.08f}}, {0.022f, 0.014f}, 4);
        b.tube({{d * 0.05f, -0.46f, 0}, {d * 0.055f, -0.7f, 0.05f}}, {0.035f, 0.016f}, 5);
    }
    b.color(0xe8dfca).blob({0, -0.5f, -0.07f}, vec3(0.035f), 0.1f, 3, 5, 8);
}

// A shoulder of rock with a hole in it. Local axes: f out of the mouth, s along the face.
const vec3 kOut = glm::normalize(vec3(1, 0, 1)), kSide = glm::normalize(vec3(1, 0, -1));
vec3 inCave(float f, float s, float y) { return kOut * f + kSide * s + vec3(0, y, 0); }

void cave(MeshBuilder& b) {
    // the hill behind
    rock(b, inCave(-0.75f, 0.1f, 0.35f), {1.45f, 1.75f, 1.45f}, 71, 0x67625b);
    rock(b, inCave(-0.45f, -1.15f, 0.2f), {0.95f, 1.15f, 0.95f}, 72, 0x787064);
    rock(b, inCave(-0.4f, 1.2f, 0.2f), {0.95f, 1.35f, 0.95f}, 73, 0x67605a);
    // the dark: an arch a little in front of the hill
    b.color(kDark).ink(0).flat(true);
    vec3 last = inCave(0.86f, -0.82f, -0.2f);
    for (int i = 0; i <= 10; ++i) {
        const float a = kPi * static_cast<float>(i) / 10;
        const vec3 p = inCave(0.86f, -std::cos(a) * 0.82f, 0.25f + std::sin(a) * 1.0f);
        b.tri(inCave(0.86f, 0, 0.1f), p, last);
        b.tri(inCave(0.86f, 0, 0.1f), last, p);
        last = p;
    }
    b.quad(inCave(0.86f, -0.82f, -0.2f), inCave(0.86f, 0.82f, -0.2f), inCave(0.86f, 0.82f, 0.3f), inCave(0.86f, -0.82f, 0.3f));
    b.ink(1).flat(false);
    // jambs and lintel
    rock(b, inCave(0.72f, -1.08f, 0.45f), {0.42f, 0.85f, 0.42f}, 74, 0x857c6f);
    rock(b, inCave(0.72f, 1.1f, 0.4f), {0.44f, 0.95f, 0.44f}, 75, 0x7d7468);
    rock(b, inCave(0.55f, -0.45f, 1.5f), {0.75f, 0.36f, 0.6f}, 76, 0x8c8375);
    rock(b, inCave(0.52f, 0.55f, 1.55f), {0.75f, 0.42f, 0.6f}, 77, 0x807769);
    // stone teeth, fallen boulders, old bones at the threshold
    for (int i = 0; i < 4; ++i) {
        const float s = -0.5f + 0.33f * static_cast<float>(i);
        b.color(0x5a534b).tube({inCave(0.95f, s, 1.32f), inCave(0.97f, s + 0.02f, 1.02f + jitter(static_cast<uint32_t>(i + 5), 0.1f))}, {0.07f, 0.01f}, 5);
    }
    rock(b, inCave(1.3f, -1.0f, 0.05f), {0.24f, 0.2f, 0.26f}, 78);
    rock(b, inCave(1.35f, 1.05f, 0.05f), {0.3f, 0.22f, 0.24f}, 79);
    rock(b, inCave(1.5f, 0.72f, 0.0f), {0.15f, 0.12f, 0.14f}, 80);
    b.color(kBone).tube({inCave(1.22f, -0.45f, 0.04f), inCave(1.3f, -0.2f, 0.05f)}, {0.035f, 0.03f}, 5);
    b.color(kBone).tube({inCave(1.35f, 0.2f, 0.03f), inCave(1.2f, 0.42f, 0.04f)}, {0.03f, 0.035f}, 5);
    b.flat(false);
}

void cavePaint(MeshBuilder& b) {
    constexpr float hands[7][4] = {{1.17f, -1.12f, 0.95f, 0.17f}, {1.17f, -0.98f, 0.55f, 0.15f}, {1.19f, 1.06f, 1.0f, 0.17f}, {1.19f, 1.2f, 0.62f, 0.14f},
                                   {1.17f, -0.52f, 1.52f, 0.16f}, {1.17f, 0.0f, 1.62f, 0.15f}, {1.17f, 0.52f, 1.6f, 0.17f}};
    for (const auto& h : hands) handPrint(b, inCave(h[0], h[1], h[2]), kOut + vec3(0, 0.12f, 0), h[3]);
}

}  // namespace

void sculptCamp(Models& m) {
    auto sculpt = [&](M id, void (*shape)(MeshBuilder&)) {
        shape(m.builder);
        m.range[static_cast<size_t>(id)] = m.builder.finish();
    };
    sculpt(M::HearthStones, hearthStones);
    sculpt(M::HearthLogs, hearthLogs);
    sculpt(M::HearthTotem, totem);
    sculpt(M::HearthTent, leanTo);
    sculpt(M::Hut, hut);
    sculpt(M::Rack, rack);
    sculpt(M::RackFood, rackFood);
    sculpt(M::Stockpile, stockpile);
    sculpt(M::PileWood, pileWood);
    sculpt(M::PileStone, pileStone);
    sculpt(M::Lodge, lodge);
    sculpt(M::CampStones, campStones);
    sculpt(M::Flame, flame);
    sculpt(M::Cave, cave);
    sculpt(M::CavePaint, cavePaint);
    sculpt(M::HideFrame, hideFrame);
    sculpt(M::Workshop, workshop);
    sculpt(M::Smokehouse, smokehouse);
    sculpt(M::BoneHouse, boneHouse);
    sculpt(M::SpiritPole, spiritPole);
    sculpt(M::SnareFrame, snareFrame);
    sculpt(M::Hare, hare);
    sculpt(M::Scaffold, scaffold);
}

namespace {

// --- the camp at play ------------------------------------------------------------------------

const vec3 kToEye = glm::normalize(vec3(1, 0, 1)), kAcross = glm::normalize(vec3(1, 0, -1));

float height(Type t) {
    switch (t) {
        case Type::Hearth: return 2.9f;
        case Type::Hut: return 2.65f;
        case Type::DryingRack: return 1.85f;
        case Type::Stockpile: return 1.2f;
        case Type::Lodge: return 3.25f;
        case Type::Cave: return 3.3f;
        case Type::HideFrame: return 1.95f;
        case Type::Workshop: return 1.6f;
        case Type::Smokehouse: return 2.9f;
        case Type::BoneHouse: return 2.5f;
        case Type::SpiritPole: return 3.2f;
        default: return 0.6f;
    }
}

struct Stores {
    float food = 0, wood = 0, stone = 0;    // 0..1, how full the camp looks
};
Stores storesOf(const Player& p) {
    return {glm::clamp(static_cast<float>(p.dried + p.raw) / 300, 0.0f, 1.0f), glm::clamp(static_cast<float>(p.wood) / 300, 0.0f, 1.0f),
            glm::clamp(static_cast<float>(p.stone) / 200, 0.0f, 1.0f)};
}

// Everything that stands still on a building's footprint.
float loom(Type t) {
    switch (t) {
        case Type::Hut: case Type::BoneHouse: case Type::Lodge: case Type::Smokehouse: case Type::SpiritPole: return 1.32f;
        case Type::DryingRack: case Type::HideFrame: case Type::Workshop: return 1.15f;
        default: return 1.0f;
    }
}

void shell(DrawList& out, Type t, const mat4& base, vec4 tint, vec4 params, const Stores& s) {
    // Shelters loom over the people who made them.
    const mat4 grand = glm::scale(mat4(1), t == Type::Cave ? vec3(1.14f, 1.42f, 1.14f) : vec3(1.07f, loom(t), 1.07f));
    auto add = [&](M m, const mat4& local) { out.add(m, instance(base * grand * local, tint, params)); };
    const mat4 one(1);
    switch (t) {
        case Type::Hearth:
            add(M::HearthStones, one);
            add(M::HearthTotem, one);
            add(M::HearthTent, one);
            break;
        case Type::Hut: add(M::Hut, one); break;
        case Type::Cave: add(M::Cave, one); break;
        case Type::HideFrame: add(M::HideFrame, one); break;
        case Type::Workshop: add(M::Workshop, one); break;
        case Type::Smokehouse: add(M::Smokehouse, one); break;
        case Type::BoneHouse: add(M::BoneHouse, one); break;
        case Type::SpiritPole: add(M::SpiritPole, one); break;
        case Type::Lodge: add(M::Lodge, one); break;
        case Type::Snare: add(M::SnareFrame, one); break;
        case Type::Campfire: add(M::CampStones, one); break;
        case Type::DryingRack: {
            add(M::Rack, one);
            const int hung = static_cast<int>(std::ceil(s.food * 6));
            constexpr float spot[6][2] = {{-0.4f, 0.42f}, {0.42f, 0.42f}, {-0.42f, 0}, {0.4f, 0}, {0.4f, -0.42f}, {-0.4f, -0.42f}};
            for (int i = 0; i < hung; ++i) add(M::RackFood, place({spot[i][0], 0, spot[i][1]}, i % 2 ? kPi : 0.0f));
            break;
        }
        case Type::Stockpile:
            add(M::Stockpile, one);
            if (s.wood > 0.01f)
                add(M::PileWood, glm::scale(glm::translate(one, vec3(-0.42f, 0.06f, -0.15f)), vec3(1, 0.3f + 0.95f * s.wood, 0.55f + 0.55f * s.wood)));
            if (s.stone > 0.01f) add(M::PileStone, place({0.45f, 0, 0.1f}, 0, 0.5f + 0.75f * std::sqrt(s.stone)));
            break;
        default: break;
    }
}

int burst(float perSecond, float dt) { return static_cast<int>(perSecond * dt + Effects::random()); }

void dust(Effects& fx, vec3 at, float radius, int n, vec3 rgb = {0.55f, 0.45f, 0.33f}) {
    for (int i = 0; i < n; ++i) {
        const float a = Effects::random(0, 2 * kPi), r = radius * Effects::random(0.6f, 1.1f);
        const vec3 d(std::cos(a), 0, std::sin(a));
        fx.spawn({.look = {at + d * r + vec3(0, Effects::random(0.05f, 0.35f), 0), Effects::random(0.14f, 0.3f), vec4(rgb * Effects::random(0.85f, 1.15f), 0.75f), Puff, 0, Effects::random(), 0},
                  .velocity = d * Effects::random(0.3f, 1.1f) + vec3(0, Effects::random(0.1f, 0.6f), 0),
                  .drag = 2.0f, .life = Effects::random(0.6f, 1.3f), .grow = 0.22f});
    }
}

void splinters(Effects& fx, vec3 at, float radius, int n) {
    for (int i = 0; i < n; ++i) {
        const vec3 d(Effects::random(-1, 1), 0, Effects::random(-1, 1));
        const vec3 rgb = i % 3 ? vec3(0.34f, 0.23f, 0.14f) : vec3(0.78f, 0.70f, 0.52f);
        fx.spawn({.look = {at + d * radius + vec3(0, Effects::random(0.2f, 1.0f), 0), Effects::random(0.03f, 0.075f), vec4(rgb, 1), Chip, 0, Effects::random(), 0},
                  .velocity = d * 1.6f + vec3(0, Effects::random(1.0f, 3.2f), 0), .gravity = 7, .life = Effects::random(1.0f, 2.2f),
                  .settle = true});
    }
}

void smoke(Effects& fx, vec3 at, float size, float alpha, float grey, float rise) {
    const float g = grey * Effects::random(0.85f, 1.15f), life = Effects::random(2.8f, 4.2f);
    const vec3 p = at + vec3(Effects::random(-0.08f, 0.08f), 0, Effects::random(-0.08f, 0.08f));
    const vec3 v = fx.wind * Effects::random(0.6f, 1.3f) + vec3(Effects::random(-0.1f, 0.1f), rise, Effects::random(-0.1f, 0.1f));
    const vec3 rgb(g * 1.08f, g, g * 0.92f);
    fx.spawn({.look = {p, size * 1.6f, vec4(rgb, alpha), Shadow, 0, Effects::random(), 0}, .velocity = v, .drag = 0.12f, .life = life, .grow = size});
    // a small hard-edged curl inside, like a brush dab
    fx.spawn({.look = {p, size * 0.75f, vec4(rgb, alpha * 0.55f), Puff, 0, Effects::random(), 0}, .velocity = v, .drag = 0.12f, .life = life * 0.7f, .grow = size * 0.3f});
}

class Camp : public Part {
    bool owns(Type t) const override { return isBuilding(t); }

    void onEvent(const World& w, const Event& e) override {
        const bool site = e.kind == Event::Placed || e.kind == Event::Built;
        if (site || (e.kind == Event::Death && isBuilding(e.type) && e.type != Type::Cave)) pending_.push_back({e, w.now()});
    }

    void begin(Ctx& c) override {
        for (const auto& [e, tick] : pending_)
            if (c.w.now() - tick < kTicksPerSecond) happen(c, e);   // studio runs skip hours; old news is no news
        pending_.clear();
        std::erase_if(builtAt_, [&](const auto& kv) { return c.time - kv.second > 2; });
        fires(c);
        wildfire(c);
        ruins(c);
        ghost(c);
        mist(c);
        snowfall(c);
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float) override {   // buildings always face the eye, not their random heading
        const Def& d = def(e.type);
        const float size = static_cast<float>(d.footprint), h = height(e.type);
        const vec4 tint(tribeColor(e.owner), 1);
        const Stores stores = storesOf(c.w.player(e.owner));
        vec4 params(static_cast<float>(e.seed % 100) * 0.1f, 0, 1e6f, 1);
        mat4 base = place(at, 0);
        c.out.decals.push_back({at + vec3(0, 0.03f, 0), size * (e.type == Type::Campfire ? 0.6f : 0.72f), {0.07f, 0.045f, 0.03f, 0.5f}, Shadow, 0, 0, 1});

        if (!e.built()) {
            const float done = static_cast<float>(e.progress) / static_cast<float>(d.makeTicks);
            // trodden earth, then poles, then the thing itself grows up inside them
            c.out.decals.push_back({at + vec3(0, 0.035f, 0), size * 0.55f, {0.36f, 0.27f, 0.17f, 0.75f}, Shadow, 0, 0, 1});
            c.out.add(M::Scaffold, instance(glm::scale(base, vec3(size * 0.94f, std::max(h * 0.85f, 0.5f), size * 0.94f)), tint, params));
            params.z = at.y + 0.08f + h * done;
            shell(c.out, e.type, base, tint, params, {});
            return;
        }

        if (const auto it = builtAt_.find(e.id.v); it != builtAt_.end()) {
            const float t = c.time - it->second, k = std::sin(t * 15) * std::exp(-t * 4.5f) * 0.2f;
            base = glm::scale(base, vec3(1 - k * 0.5f, 1 + k, 1 - k * 0.5f));
        }
        const float health = static_cast<float>(e.hp) / static_cast<float>(d.hp);
        if (health < 0.6f) {
            const float hurt = (0.6f - health) / 0.6f, lean = e.seed & 1 ? 1.0f : -1.0f;
            base = glm::rotate(base, lean * (0.04f + 0.13f * hurt), vec3(0.8f, 0, 0.6f));
            params.w = 1 - 0.35f * hurt;
            for (int i = burst(2 + 5 * hurt, c.dt); i > 0; --i)
                smoke(c.fx, at + vec3(Effects::random(-0.3f, 0.3f) * size, h * 0.55f, Effects::random(-0.3f, 0.3f) * size), 0.2f, 0.65f, 0.17f, 0.75f);
        }
        shell(c.out, e.type, base, tint, params, stores);
        if (e.type == Type::Cave && e.owner) c.out.add(M::CavePaint, instance(base * glm::scale(mat4(1), vec3(1.14f, 1.42f, 1.14f)), tint, params));

        const bool cold = c.w.night() || c.w.temperature() < 6;
        if (cold && (e.type == Type::Hut || e.type == Type::Lodge)) {
            const vec3 top = at + (e.type == Type::Hut ? vec3(0, 2.05f, 0) : vec3(-0.48f, 2.25f, 0));
            for (int i = burst(2.6f, c.dt); i > 0; --i) smoke(c.fx, top, 0.14f, 0.7f, 0.55f, 0.5f);
        }
        if (e.type == Type::Smokehouse && c.w.player(e.owner).raw > 0 && c.w.player(e.owner).wood > 0)
            for (int i = burst(4.0f, c.dt); i > 0; --i) smoke(c.fx, at + vec3(0, 2.6f, 0), 0.17f, 0.7f, 0.5f, 0.55f);
        if (e.type == Type::Snare && e.amount > 0) {
            const float sway = std::sin(c.time * 1.7f + static_cast<float>(e.seed % 7)) * 0.1f;
            c.out.add(M::Hare, instance(glm::rotate(glm::translate(base, vec3(0.2f, 0.42f, 0.2f)), 0.8f + sway * 2, vec3(0, 1, 0))));
        }
        if (e.type == Type::Hearth || e.type == Type::Campfire) fire(c, e, at, base);
    }

private:
    struct News { Event e; uint32_t tick; };
    struct Ruin { Type type; vec3 at; int owner; float since; };
    std::vector<News> pending_;
    std::vector<Ruin> ruins_;
    std::unordered_map<uint32_t, float> builtAt_;

    void happen(Ctx& c, const Event& e) {
        const vec2 p(e.at.x.toFloat(), e.at.y.toFloat());
        if (!c.seen(p)) return;
        const vec3 at(p.x, c.ground(p), p.y);
        const float r = static_cast<float>(def(e.type).footprint) * 0.5f;
        if (e.kind == Event::Placed) {
            dust(c.fx, at, r, static_cast<int>(14 * r));
        } else if (e.kind == Event::Built) {
            builtAt_[e.who.v] = c.time;
            dust(c.fx, at, r * 1.1f, static_cast<int>(22 * r));
        } else {
            ruins_.push_back({e.type, at, e.player, c.time});
            dust(c.fx, at, r, static_cast<int>(26 * r), {0.42f, 0.34f, 0.26f});
            splinters(c.fx, at, r * 0.7f, static_cast<int>(30 * r));
        }
    }

    // Down it goes: a shudder, a lean, then into the earth.
    void ruins(Ctx& c) {
        std::erase_if(ruins_, [&](const Ruin& r) { return c.time - r.since > 4; });
        for (const Ruin& r : ruins_) {
            const float t = c.time - r.since, fall = std::min(t / 1.1f, 1.0f), k = fall * fall;
            mat4 base = place(r.at - vec3(0, k * height(r.type) * 0.55f, 0), 0);
            base = glm::rotate(base, k * 0.5f + (t < 0.3f ? std::sin(t * 60) * 0.03f : 0.0f), vec3(0.6f, 0, -0.8f));
            base = glm::scale(base, vec3(1 + 0.15f * k, 1 - 0.4f * k, 1 + 0.15f * k));
            shell(c.out, r.type, base, {tribeColor(r.owner), 1 - smooth01((t - 2.5f) / 1.5f)}, {0, 0, 1e6f, 0.75f}, {});
            if (t < 2.5f && c.onScreen(r.at, 3))
                for (int i = burst(10 * (1 - t / 2.5f), c.dt); i > 0; --i) smoke(c.fx, r.at + vec3(0, 0.3f, 0), 0.3f, 0.5f, 0.36f, 0.35f);
        }
    }

    void fires(Ctx& c) {
        for (const Entity& e : c.w.entities()) {
            if ((e.type != Type::Hearth && e.type != Type::Campfire) || !e.lit()) continue;
            const vec2 p(e.pos.x.toFloat(), e.pos.y.toFloat());
            const float radius = e.type == Type::Hearth ? 9.0f : 6.0f;
            const vec3 at(p.x, c.ground(p), p.y);
            if (!c.onScreen(at, radius) || !(c.view.revealAll || c.w.explored(c.view.player, tileOf(e.pos)))) continue;
            const float fuel = static_cast<float>(e.fuel) / static_cast<float>(fuelRoom(e.type)), s = static_cast<float>(e.seed % 64);
            const float flicker = 1 + 0.09f * std::sin(c.time * 11 + s) + 0.06f * std::sin(c.time * 23.7f + s * 2) + 0.04f * std::sin(c.time * 5.3f);
            const float power = (0.3f + 1.7f * c.night) * (0.45f + 0.55f * fuel) * flicker;
            const vec3 color = glm::mix(vec3(0.9f, 0.27f, 0.08f), vec3(1.0f, 0.46f, 0.16f), fuel);
            c.light(at + vec3(0, 1.1f, 0), radius * (0.65f + 0.35f * fuel) * (0.96f + 0.04f * flicker), color * power);
        }
    }

    // Burning grass is a low restless line of tongues; a burning tree is a torch.
    void wildfire(Ctx& c) {
        int lamps = 0;
        for (const uint16_t i : c.w.burning()) {
            const Tile t{i % Map::N, i / Map::N};
            const vec2 mid(static_cast<float>(t.x) + 0.5f, static_cast<float>(t.y) + 0.5f);
            const vec3 at(mid.x, c.ground(mid), mid.y);
            if (!c.onScreen(at, 8) || !(c.view.revealAll || c.w.explored(c.view.player, t))) continue;
            const Entity* tree = c.w.occupantOf(t);
            if (tree && tree->type != Type::Tree) tree = nullptr;
            const float size = tree ? treeSize(tree->seed) : 1.0f, tall = tree && !tree->felled() ? 3.0f * size * treeTall(tree->seed) : 0.0f;
            const float left = std::min(static_cast<float>(c.w.ground().fire[i]) / 2.0f, 1.0f);
            const uint32_t seed = i * 13u;
            const bool seen = c.seen(mid);
            if (seen) {
                for (uint32_t k = 0; k < 4; ++k) {
                    const vec2 p = mid + vec2(hash01(seed + k) - 0.5f, hash01(seed + k + 40) - 0.5f) * 0.95f;
                    tongue(c, {p.x, c.ground(p) - 0.03f, p.y}, 0.62f, (0.42f + 0.5f * hash01(seed + k + 80)) * left, {1.0f, 0.34f + 0.12f * hash01(seed + k + 9), 0.07f}, 0.85f, seed + k);
                }
                tongue(c, at, 0.34f, 0.42f * left, {1.0f, 0.74f, 0.28f}, 1, seed + 7);
                for (uint32_t k = 0; k < 5 && tall > 0; ++k) {
                    const float h = tall * (0.12f + 0.17f * static_cast<float>(k)), wide = (0.55f - 0.08f * static_cast<float>(k)) * size;
                    const vec2 p = mid + vec2(hash01(seed + k + 20) - 0.5f, hash01(seed + k + 60) - 0.5f) * wide;
                    tongue(c, {p.x, at.y + h, p.y}, 1.5f * wide + 0.3f, (0.95f + 0.6f * hash01(seed + k)) * size * left, {1.0f, 0.32f + 0.05f * static_cast<float>(k), 0.06f}, 0.9f, seed + k + 11);
                }
                if (i % 5 == 0 && lamps < 5) {
                    ++lamps;
                    c.light(at + vec3(0, 1 + tall * 0.4f, 0), 6.5f, vec3(1.0f, 0.38f, 0.10f) * ((0.5f + 1.3f * c.night) * (1 + 0.12f * std::sin(c.time * 13 + static_cast<float>(i)))));
                }
            }
            for (int n = burst(tree ? 3.6f : 1.7f, c.dt); n > 0; --n) smoke(c.fx, at + vec3(0, 0.5f + tall * 0.7f, 0), tree ? 0.46f : 0.32f, 0.55f, 0.11f, tree ? 1.3f : 0.95f);
            for (int n = seen ? burst(tree ? 5.0f : 2.0f, c.dt) : 0; n > 0; --n)
                c.fx.spawn({.look = {at + vec3(Effects::random(-0.4f, 0.4f), 0.4f + tall * Effects::random(), Effects::random(-0.4f, 0.4f)), Effects::random(0.012f, 0.028f), {1.0f, 0.6f, 0.2f, 1}, Spark, 0, Effects::random(), 0},
                            .velocity = c.fx.wind * Effects::random(0.8f, 1.8f) + vec3(Effects::random(-0.3f, 0.3f), Effects::random(0.8f, 2.2f), Effects::random(-0.3f, 0.3f)), .gravity = -0.3f, .drag = 0.3f, .life = Effects::random(0.8f, 2.4f)});
        }
    }

    // One licking tongue, redrawn ten times a second the way an animator shoots on twos, with a
    // smooth breath underneath so it never stutters.
    void tongue(Ctx& c, vec3 root, float width, float tall, vec3 rgb, float glow, uint32_t seed) {
        const float beat = c.time * 10 + static_cast<float>(seed % 10) * 0.1f;
        const uint32_t pose = seed * 131 + static_cast<uint32_t>(beat);
        const float breath = std::sin(c.time * 7.3f + static_cast<float>(seed % 17)) * 0.5f + std::sin(c.time * 12.1f + static_cast<float>(seed % 7)) * 0.5f;
        const float h = tall * (1 + jitter(pose, 0.24f) + 0.09f * breath), w = width * (1 + jitter(pose + 1, 0.16f) - 0.05f * breath);
        const vec3 lean = c.fx.wind * 0.35f + vec3(jitter(pose + 2, 0.16f), 0, jitter(pose + 3, 0.16f));
        const float turn = kPi * 0.25f + jitter(pose + 4, 0.5f) + (hash01(pose + 5) > 0.5f ? kPi : 0.0f);
        mat4 m = place(root, turn);
        m[0] *= w;
        m[2] *= w;
        m[1] = vec4(lean * h + vec3(0, h, 0), 0);
        c.out.add(M::Flame, instance(m, vec4(rgb, 1), {0, glow, 1e6f, 1}));
    }

    void fire(Ctx& c, const Entity& e, vec3 at, const mat4& base) {
        const bool great = e.type == Type::Hearth;
        const float fuel = static_cast<float>(e.fuel) / static_cast<float>(fuelRoom(e.type)), scale = great ? 1.0f : 0.68f;
        const Player& owner = c.w.player(e.owner);
        const uint32_t seed = e.seed | 1;
        if (great)
            c.out.add(M::HearthLogs, instance(base * glm::scale(mat4(1), vec3(0.75f + 0.25f * fuel)), {1, 1, 1, 1}, {0, 0, 1e6f, e.lit() ? 1.0f : 0.6f}));
        const vec3 heart = at + vec3(0, 0.1f * scale, 0);

        if (!e.lit()) {
            for (int i = burst(3.0f, c.dt); i > 0; --i) smoke(c.fx, heart + vec3(0, 0.2f, 0), 0.085f * scale, 0.65f, 0.55f, 0.4f);
            return;
        }
        // size and colour tell how hungry it is
        const float big = scale * (0.42f + 0.68f * fuel), hot = smooth01(fuel * 2.2f);
        const vec3 red = glm::mix(vec3(0.34f, 0.04f, 0.01f), vec3(0.52f, 0.08f, 0.01f), hot);
        const vec3 orange = glm::mix(vec3(0.55f, 0.11f, 0.01f), vec3(0.78f, 0.27f, 0.02f), hot);
        const vec3 yellow = glm::mix(vec3(0.7f, 0.22f, 0.02f), vec3(0.95f, 0.62f, 0.12f), hot);
        // back to front, so each brighter tongue overlaps the one behind it
        tongue(c, heart - kToEye * 0.14f * big + kAcross * 0.14f * big, 0.95f * big, 1.12f * big, red, 0.45f, seed);
        tongue(c, heart - kToEye * 0.06f * big - kAcross * 0.24f * big, 0.75f * big, 0.82f * big, red, 0.45f, seed + 1);
        tongue(c, heart + kToEye * 0.08f * big + kAcross * 0.08f * big, 0.85f * big, 0.92f * big, orange, 0.8f, seed + 2);
        tongue(c, heart + kToEye * 0.16f * big - kAcross * 0.14f * big, 0.6f * big, 0.66f * big, orange, 0.8f, seed + 3);
        tongue(c, heart + kToEye * 0.3f * big + kAcross * 0.02f * big, 0.52f * big, 0.52f * big, yellow, 1, seed + 4);
        if (fuel > 0.55f) tongue(c, heart + kToEye * 0.2f * big + kAcross * 0.34f * big, 0.34f * big, 0.42f * big, orange, 0.8f, seed + 5);

        for (int i = burst((great ? 7.0f : 3.5f) * (0.35f + fuel), c.dt); i > 0; --i)
            c.fx.spawn({.look = {heart + vec3(Effects::random(-0.25f, 0.25f) * scale, Effects::random(0.3f, 0.9f) * big, Effects::random(-0.25f, 0.25f) * scale),
                                 Effects::random(0.018f, 0.038f), {0.95f, Effects::random(0.25f, 0.6f), 0.06f, 1}, Spark, 0, Effects::random(), 0},
                        .velocity = vec3(Effects::random(-0.4f, 0.4f), Effects::random(0.6f, 1.7f), Effects::random(-0.4f, 0.4f)) + c.fx.wind,
                        .drag = 0.4f, .life = Effects::random(0.8f, 2.0f), .grow = -0.008f});
        const float smoky = 1 - hot;
        for (int i = burst((great ? 3.4f : 4.0f) + 2.0f * smoky, c.dt); i > 0; --i)
            smoke(c.fx, heart + vec3(0, 1.4f * big, 0), 0.22f * scale, 0.42f + 0.35f * smoky, 0.42f - 0.2f * smoky, great ? 0.9f : 0.6f);
        if (c.night > 0.05f)
            c.out.decals.push_back({at + vec3(0, 0.07f, 0), (great ? 2.6f : 1.6f) * (0.6f + 0.4f * fuel), {0.85f, 0.36f, 0.08f, 0.45f * c.night}, Shadow, 0, 0, 1});

        if (owner.raw > 0) {  // supper
            if (great) {
                const int joints = std::min(1 + owner.raw / 25, 3);
                for (int i = 0; i < joints; ++i) {
                    const vec3 p = at + kAcross * (static_cast<float>(i - joints / 2) * 0.34f + 0.06f) + vec3(0, 1.0f, 0);
                    const mat4 m = glm::rotate(place(p, kPi * 0.25f), kPi + 0.08f * std::sin(c.time * 1.7f + static_cast<float>(i)), vec3(0, 0, 1));
                    c.out.add(M::MeatHaunch, instance(m, {1, 1, 1, 1}, {0, 0, 1e6f, 0.9f}));
                }
            } else {
                c.out.add(M::MeatHaunch, instance(glm::rotate(place(at + vec3(0, 0.55f, 0), kPi * 0.25f), 1.4f, vec3(0, 0, 1)), {1, 1, 1, 1}));
            }
        }
    }

    void ghost(Ctx& c) {
        const Ghost& g = c.view.ghost;
        if (g.type == Type::None) return;
        const float size = static_cast<float>(def(g.type).footprint);
        const vec2 p(static_cast<float>(g.corner.x) + size / 2, static_cast<float>(g.corner.y) + size / 2);
        const vec3 at(p.x, c.ground(p), p.y);
        const vec4 tint = g.allowed ? vec4(0.86f, 0.76f, 0.58f, 0.55f) : vec4(0.8f, 0.07f, 0.02f, 0.55f);
        shell(c.out, g.type, place(at, 0), tint, {0, 0, 1e6f, g.allowed ? 1.5f : 0.6f}, {0.5f, 0.5f, 0.5f});
        const vec4 mark = g.allowed ? vec4(0.95f, 0.86f, 0.64f, 0.6f) : vec4(0.8f, 0.1f, 0.04f, 0.75f);
        // one dab of pigment per tile of the footprint, on the terrain as it lies
        for (int y = 0; y < def(g.type).footprint; ++y)
            for (int x = 0; x < def(g.type).footprint; ++x) {
                const vec2 q(static_cast<float>(g.corner.x + x) + 0.5f, static_cast<float>(g.corner.y + y) + 0.5f);
                c.out.decals.push_back({{q.x, std::max(c.ground(q), 0.0f) + 0.06f, q.y}, 0.46f, {mark.r, mark.g, mark.b, mark.a * 0.55f}, Puff, 0, 0, 1});
            }
        c.out.decals.push_back({at + vec3(0, 0.08f, 0), size * 0.75f, mark, Ring, 0, 0.4f, 1});
        if (!g.allowed)     // meshes keep their own colours, so wash the whole shape red
            c.out.particles.push_back({at + vec3(0, height(g.type) * 0.35f, 0), size * 0.75f, {0.85f, 0.06f, 0.02f, 0.55f}, Shadow, 0, 0, 0});
    }

    // Dawn mist: broad faint breaths that lie in place on the land and drift.
    void mist(Ctx& c) {
        const float hour = (static_cast<float>(c.w.dayTick()) + c.alpha) / kDayTicks;
        const float amount = smooth01(1 - std::abs(hour - 0.25f) / 0.09f);
        if (amount <= 0.01f) return;
        constexpr float kCell = 4.5f;
        const float reach = c.cam.height * 1.3f, drift = c.time * 0.12f;
        const int x0 = static_cast<int>(std::floor((c.cam.target.x - reach - drift) / kCell)), x1 = static_cast<int>(std::floor((c.cam.target.x + reach - drift) / kCell));
        const int y0 = static_cast<int>(std::floor((c.cam.target.y - reach) / kCell)), y1 = static_cast<int>(std::floor((c.cam.target.y + reach) / kCell));
        int n = 0;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1 && n < 90; ++x) {
                const uint32_t h = static_cast<uint32_t>(x * 7349 + y * 911 + 13);
                const vec2 p((static_cast<float>(x) + hash01(h)) * kCell + drift, (static_cast<float>(y) + hash01(h + 1)) * kCell);
                const vec3 at(p.x, std::max(c.ground(p), 0.0f) + 0.9f, p.y);
                if (!c.onScreen(at, 3)) continue;
                c.out.particles.push_back({at, 1.8f + hash01(h + 2) * 1.6f, {0.46f, 0.49f, 0.53f, 0.26f * amount}, Shadow, 0, hash01(h + 3), 1});
                ++n;
            }
    }

    static sim::Vec2 exactly(glm::vec2 v) { return {sim::Fixed::fromRaw(static_cast<int64_t>(v.x * 65536)), sim::Fixed::fromRaw(static_cast<int64_t>(v.y * 65536))}; }

    // Every flake is a pure function of time, so the fall is steady from the first frame and when paused.
    void snowfall(Ctx& c) {
        const float storm = c.w.storm(exactly(c.cam.target)).toFloat(), snow = std::max(c.snow, storm * 1.1f);
        if (snow <= 0.2f) return;
        const float span = c.cam.height * 2.4f;
        const int flakes = static_cast<int>(420 * smooth01((snow - 0.2f) * 1.6f) * (1 + storm * 3.0f));
        const float gale = c.time * 3.5f * storm;         // up there it comes sideways
        auto wrap = [&](float v, float centre) { return centre - span / 2 + glm::mod(v - centre + span / 2, span); };
        for (int i = 0; i < flakes; ++i) {
            const uint32_t h = static_cast<uint32_t>(i) * 2654435761u;
            const float speed = 0.7f + hash01(h + 2) * 0.7f, sway = std::sin(c.time * 1.3f + hash01(h + 4) * 6.3f) * 0.25f;
            const float y = glm::mod(hash01(h + 3) * 6 - c.time * speed, 6.0f);
            const float x = wrap(hash01(h) * span + c.fx.blown.x * 1.6f + sway + gale, c.cam.target.x);
            const float z = wrap(hash01(h + 1) * span + c.fx.blown.z * 1.6f - sway, c.cam.target.y);
            const vec3 p(x, y + c.cam.lift, z);
            if (!c.onScreen(p, 0.2f)) continue;
            const float a = 0.85f * smooth01(y * 3) * smooth01((6 - y) * 0.8f);
            c.out.particles.push_back({p, (0.02f + hash01(h + 5) * 0.028f) * (1 + storm * 0.5f), {1.25f, 1.3f, 1.4f, a}, Snow, 0, hash01(h + 6), 0});
        }
    }
};
}  // namespace
std::unique_ptr<Part> makeCamp() { return std::make_unique<Camp>(); }
}  // namespace game
