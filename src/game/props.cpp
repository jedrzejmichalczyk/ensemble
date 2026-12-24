// Things that only stand in tableaux: shelters of bent saplings and dry grass, old bare trees,
// and what grows by the feet of whoever is looking.
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include "game/models.h"

namespace game {
using engine::hash01;
using engine::MeshBuilder;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();
constexpr uint32_t kBone = 0xd6c8a6, kThong = 0x2e2018, kSapling = 0x5e4630;
constexpr uint32_t kStraw[] = {0xa98c58, 0x92764a, 0xb89a62, 0x7f673f, 0x9c7d4a, 0x6d5836};

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }

// A blade of grass: bends over under its own weight, seen from both sides.
void blade(MeshBuilder& b, vec3 root, vec3 knee, vec3 tip, float width, int steps, float windLo, float windHi) {
    const vec3 along = tip - root;
    vec3 side = glm::cross(along, vec3(0.31f, 0.2f, 0.93f));
    side = glm::length(side) < 1e-4f ? vec3(1, 0, 0) : glm::normalize(side);
    auto at = [&](float t) { return glm::mix(glm::mix(root, knee, t), glm::mix(knee, tip, t), t); };
    vec3 l = root - side * width, r = root + side * width;
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps), w = width * (1 - t * t);
        const vec3 p = at(t), nl = p - side * w, nr = p + side * w;
        const float sway = glm::mix(windLo, windHi, t * t);
        b.wind(sway, sway);
        if (i < steps) { b.quad(l, r, nr, nl); b.quad(r, l, nl, nr); }
        else { b.tri(l, r, p); b.tri(r, l, p); }
        l = nl, r = nr;
    }
}

// --- the shelter: a basket turned over ----------------------------------------------------------

constexpr float kDomeWide = 1.18f, kDomeTall = 1.62f, kDoor = 0.36f;      // half the doorway, in radians; it faces +Z
vec3 onDome(float a, float t, float out = 0) {                          // t: 0 at the hem, 1 at the crown
    const float c = std::pow(std::max(std::cos(t * kPi / 2), 0.0f), 0.74f);
    return polar(a, kDomeWide * c + out, kDomeTall * std::sin(t * kPi / 2) + out * t);
}
float fromDoor(float a) { return std::abs(std::remainder(a - kPi / 2, kTau)); }

void hoops(MeshBuilder& b, int ribs, bool door) {     // saplings planted in a ring, bent over and tied to their opposite
    for (int k = 0; k < ribs; ++k) {
        const float a = kPi * (static_cast<float>(k) + 0.5f) / static_cast<float>(ribs) + jitter(static_cast<uint32_t>(k) + 40, 0.07f);
        std::vector<vec3> spine;
        std::vector<float> r;
        for (int i = 0; i <= 14; ++i) {
            const float u = static_cast<float>(i) / 14 * 2 - 1, t = 1 - std::abs(u) * 1.06f;
            const uint32_t h = static_cast<uint32_t>(k * 37 + i);
            spine.push_back(onDome(u < 0 ? a : a + kPi, std::max(t, -0.05f), 0.045f + jitter(h, 0.018f)) + vec3(0, t < 0 ? -0.1f : jitter(h + 5, 0.015f), 0));
            r.push_back(0.034f - 0.012f * (1 - std::abs(u)));
        }
        if (door && fromDoor(a) < kDoor) continue;
        b.color(k % 2 ? kSapling : 0x4d3826).tube(spine, r, 5);
    }
}

void band(MeshBuilder& b, float t, float out, uint32_t seed, uint32_t rgb = kSapling) {       // a withy round it, open at the door
    std::vector<vec3> spine;
    std::vector<float> r;
    const float from = kPi / 2 + (t < 0.6f ? kDoor + 0.05f : 0), to = kPi / 2 + kTau - (t < 0.6f ? kDoor + 0.05f : 0);
    for (int i = 0; i <= 26; ++i) {
        const float a = glm::mix(from, to, static_cast<float>(i) / 26);
        spine.push_back(onDome(a, t + jitter(seed + static_cast<uint32_t>(i), 0.012f), out + jitter(seed + 50 + static_cast<uint32_t>(i), 0.012f)));
        r.push_back(0.021f);
    }
    b.color(rgb).tube(spine, r, 4);
}

// A bundle of dry grass tied at the top: hangs from `top` to `foot`, frayed below.
void bundle(MeshBuilder& b, float a, float top, float foot, float half, uint32_t h) {
    const vec3 out = polar(a, 1, 0), side = polar(a + kPi / 2, 1, 0);
    const vec3 knot = onDome(a, top, 0.015f), low = onDome(a + jitter(h, 0.05f), foot, 0.075f + 0.05f * hash01(h + 1)), mid = glm::mix(knot, low, 0.5f) + out * 0.05f;
    b.color(kStraw[h % 6]);
    auto strip = [&](vec3 p, vec3 q, float w0, float w1, float bulge) {
        const vec3 n = glm::normalize(out + vec3(0, 0.5f, 0));
        b.quad(p - side * w0, p + n * bulge, q + n * bulge, q - side * w1);
        b.quad(p + n * bulge, p + side * w0, q + side * w1, q + n * bulge);
        b.quad(q - side * w1, q + n * bulge, p + n * bulge, p - side * w0);      // the light comes through, so both sides
        b.quad(q + n * bulge, q + side * w1, p + side * w0, p + n * bulge);
    };
    strip(knot, mid, half * 0.45f, half, 0.045f);
    strip(mid, low, half, half * 1.15f, 0.045f);
    for (int i = 0; i < 4; ++i) {       // stray stalks
        const uint32_t s = h * 11 + static_cast<uint32_t>(i);
        const vec3 p = low + side * jitter(s, half) + vec3(0, 0.05f, 0);
        b.color(kStraw[s % 6]).leaf(p, p + (low - mid) * (0.35f + 0.5f * hash01(s + 3)) + out * jitter(s + 4, 0.06f) + side * jitter(s + 5, 0.05f), 0.018f);
    }
}

void dome(MeshBuilder& b) {
    // the dark inside, with a floor of skins; the doorway looks into it
    b.color(0x2a1d14).ink(0);
    constexpr int kSides = 20, kRings = 6;
    for (int i = 0; i < kRings; ++i)
        for (int j = 0; j < kSides; ++j) {
            auto at = [&](int ii, int jj) { return onDome(kTau * static_cast<float>(jj) / kSides + kPi / 2 + kPi / kSides, static_cast<float>(ii) / kRings, -0.03f) - vec3(0, ii ? 0.0f : 0.12f, 0); };
            const float a = kTau * (static_cast<float>(j) + 0.5f) / kSides + kPi / 2 + kPi / kSides;
            if (fromDoor(a) < kDoor && i < 4) continue;
            b.quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1));
        }
    b.color(0x7a5230);
    for (int i = 0; i < kRings; ++i)
        for (int j = 0; j < kSides; ++j) {      // seen from within, lit by the small fire they keep there
            auto at = [&](int ii, int jj) { return onDome(kTau * static_cast<float>(jj) / kSides, static_cast<float>(ii) / kRings, -0.10f); };
            if (std::abs(std::remainder(kTau * (static_cast<float>(j) + 0.5f) / kSides + kPi / 2, kTau)) < 0.9f)
                b.quad(at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i + 1, j));
        }
    b.ink(0.5f).flat(true);
    // grass in tiers, each hanging over the one below
    constexpr float tiers[][2] = {{0.24f, -0.03f}, {0.38f, 0.13f}, {0.52f, 0.28f}, {0.66f, 0.42f}, {0.80f, 0.56f}, {0.93f, 0.70f}};
    uint32_t h = 900;
    for (const auto& tier : tiers) {
        const float around = kTau * std::pow(std::cos((tier[0] + tier[1]) * kPi / 4), 0.74f) * kDomeWide;
        const int n = std::max(static_cast<int>(around / 0.155f), 7);
        for (int j = 0; j < n; ++j) {
            const float a = kTau * (static_cast<float>(j) + 0.5f * hash01(++h)) / static_cast<float>(n);
            if (fromDoor(a) < kDoor + (tier[1] < 0.4f ? 0.06f : -1.0f)) continue;
            bundle(b, a, tier[0], tier[1] + jitter(h + 7, 0.025f), 0.095f * (1 + jitter(h + 9, 0.25f)), h);
        }
    }
    b.flat(false).ink(0.8f);
    hoops(b, 6, true);
    band(b, 0.20f, 0.10f, 11);
    band(b, 0.45f, 0.10f, 12);
    band(b, 0.70f, 0.09f, 13);
    // the crown: the ends of the hoops stick out past the knot
    for (int k = 0; k < 7; ++k) {
        const uint32_t s = static_cast<uint32_t>(k) * 13 + 700;
        const float a = kTau * static_cast<float>(k) / 7 + jitter(s, 0.4f);
        b.color(kSapling).tube({polar(a + kPi, 0.22f, kDomeTall - 0.02f), polar(a, 0.05f, kDomeTall + 0.10f), polar(a, 0.17f + 0.15f * hash01(s + 1), kDomeTall + 0.24f + 0.16f * hash01(s + 2))}, {0.026f, 0.021f, 0.010f}, 4);
    }
    b.color(kThong).blob({0, kDomeTall + 0.075f, 0}, {0.10f, 0.055f, 0.10f}, 0.2f, 4, 7, 3);
    // tusks for doorposts, and a hide thrown back
    for (float side : {-1.0f, 1.0f})
        b.color(kBone).tube({{side * 0.50f, -0.1f, 1.13f}, {side * 0.56f, 0.45f, 1.20f}, {side * 0.42f, 0.90f, 1.12f}, {side * 0.06f, 1.18f, 0.93f}}, {0.066f, 0.062f, 0.045f, 0.010f}, 6);
    b.color(0x6e4c30).flat(true);
    const vec3 f0(0.44f, 1.02f, 1.10f), f1(0.86f, 0.98f, 0.93f), f2(0.98f, 0.10f, 0.92f), f3(0.62f, 0.02f, 1.22f), fm(0.74f, 0.55f, 1.17f);
    for (int s = 0; s < 2; ++s) {
        const vec3 q[4] = {f0, f1, f2, f3};
        for (int i = 0; i < 4; ++i) s ? b.tri(fm, q[i], q[(i + 1) % 4]) : b.tri(fm, q[(i + 1) % 4], q[i]);
    }
    // stones, jaws and long bones hold the hem down against the wind
    for (int k = 0; k < 17; ++k) {
        const uint32_t s = static_cast<uint32_t>(k) * 7 + 300;
        const float a = kTau * static_cast<float>(k) / 17 + jitter(s, 0.1f);
        if (fromDoor(a) < kDoor + 0.18f) continue;
        const vec3 p = polar(a, kDomeWide + 0.10f, 0.05f), along = polar(a + kPi / 2, 1, 0);
        if (k % 4 == 1)
            b.color(kBone).flat(false).tube({p - along * 0.24f, p + vec3(0, 0.05f, 0), p + along * 0.24f}, {0.06f, 0.036f, 0.055f}, 6);
        else
            b.color(k % 3 ? 0x736a5e : 0x5e574e).flat(true).blob(p, {0.15f + 0.05f * hash01(s + 1), 0.11f + 0.04f * hash01(s + 2), 0.13f}, 0.28f, 4, 7, s);
    }
    b.flat(false).ink(1);
}

// The same, begun this afternoon: hoops, withies and the first grass on the windward side.
void domeFrame(MeshBuilder& b) {
    b.ink(0.8f);
    hoops(b, 7, false);
    band(b, 0.20f, 0.02f, 11);
    band(b, 0.42f, 0.02f, 12);
    band(b, 0.66f, 0.02f, 13);
    b.color(kThong).blob({0, kDomeTall + 0.04f, 0}, {0.10f, 0.06f, 0.10f}, 0.2f, 4, 7, 3);
    b.flat(true);
    for (int j = 0; j < 13; ++j) bundle(b, kPi * 0.92f + static_cast<float>(j) * 0.125f, 0.24f, -0.02f, 0.10f, 60 + static_cast<uint32_t>(j));
    for (int j = 0; j < 6; ++j) bundle(b, kPi * 0.98f + static_cast<float>(j) * 0.14f, 0.40f, 0.14f, 0.10f, 90 + static_cast<uint32_t>(j));
    // more of it lies ready
    for (int j = 0; j < 26; ++j) {
        const uint32_t h = 130 + static_cast<uint32_t>(j) * 3;
        const vec3 p(1.55f + jitter(h, 0.16f), 0.04f + 0.17f * hash01(h + 1), 0.65f + jitter(h + 2, 0.12f));
        b.color(kStraw[h % 6]).leaf(p - vec3(0.12f, 0, 0.42f), p + vec3(0.10f + jitter(h, 0.08f), jitter(h, 0.05f), 0.42f), 0.05f);
    }
    b.flat(false).ink(1);
}

// --- trees that lost their leaves ---------------------------------------------------------------

void limb(MeshBuilder& b, vec3 from, vec3 dir, float len, float r, int left, uint32_t& seed) {
    const vec3 lean(0.10f, 0.05f, 0.05f);       // the wind of many winters
    vec3 p = from, d = dir;
    std::vector<vec3> spine{from};
    std::vector<float> thick{r};
    const int joints = left > 2 ? 4 : 3;
    for (int i = 1; i <= joints; ++i) {
        const uint32_t h = seed += 7;
        d = glm::normalize(d + vec3(jitter(h, 0.30f), jitter(h + 1, 0.16f) + 0.05f, jitter(h + 2, 0.30f)) + lean * 0.5f);
        p += d * (len / static_cast<float>(joints));
        spine.push_back(p);
        const float u = static_cast<float>(i) / static_cast<float>(joints);
        thick.push_back(left == 0 && i == joints ? 0.0f : r * glm::mix(1.0f, 0.62f, u));
    }
    b.wind(0.02f * static_cast<float>(5 - left), 0.03f * static_cast<float>(6 - left)).tube(spine, thick, left > 2 ? 7 : left > 0 ? 4 : 3);
    if (left == 0) return;
    const int forks = left > 3 ? 4 : 3;
    for (int k = 0; k < forks; ++k) {
        const uint32_t h = seed += 13;
        const float u = k == 0 ? 1.0f : 0.45f + 0.5f * hash01(h), a = kTau * (static_cast<float>(k) / static_cast<float>(forks) + hash01(h + 1) * 0.4f);
        const auto at = static_cast<size_t>(std::min(u * static_cast<float>(joints), static_cast<float>(joints) - 0.01f));
        const vec3 root = glm::mix(spine[at], spine[at + 1], u * static_cast<float>(joints) - static_cast<float>(at));
        vec3 side = glm::normalize(glm::cross(d, vec3(0.3f, 0.1f, 0.95f)));
        side = side * std::cos(a) + glm::cross(d, side) * std::sin(a);
        const float open = k == 0 ? 0.35f : 0.75f + 0.35f * hash01(h + 2);
        limb(b, root, glm::normalize(d + side * open), len * (0.62f + 0.16f * hash01(h + 3)), thick[at + 1] * (k == 0 ? 0.92f : 0.68f), left - 1, seed);
    }
}

void bareTree(MeshBuilder& b, uint32_t seed, float tall) {
    b.color(0x33281f).ink(0.7f);
    for (int k = 0; k < 5; ++k) {       // roots gripping the ground
        const float a = kTau * static_cast<float>(k) / 5 + jitter(seed + static_cast<uint32_t>(k), 0.4f);
        b.tube({polar(a, 0.05f, 0.42f), polar(a, 0.20f, 0.10f), polar(a, 0.52f, -0.10f)}, {0.13f, 0.085f, 0.02f}, 5);
    }
    limb(b, {0, -0.1f, 0}, glm::normalize(vec3(jitter(seed, 0.2f), 1, jitter(seed + 1, 0.2f))), tall, 0.19f, 5, seed);
    b.wind(0, 0).ink(1);
}

}  // namespace

void sculptProps(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    dome(b), done(M::Dome);
    domeFrame(b), done(M::DomeFrame);
    bareTree(b, 41, 1.75f), done(M::BareTreeA);
    bareTree(b, 977, 1.45f), done(M::BareTreeB);

    // Reeds against the light, right in front of the eye: long stalks that arch over, some with a plume.
    b.ink(0);
    for (int i = 0; i < 40; ++i) {
        const uint32_t h = 3000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.34f * std::sqrt(hash01(h)), tall = 0.7f + 0.9f * hash01(h + 1), over = 0.25f + 0.95f * hash01(h + 2) * hash01(h + 5);
        const vec3 root = polar(a, r, -0.1f), knee = polar(a + jitter(h + 3, 0.5f), r + over * 0.16f, tall * 1.02f), tip = polar(a + jitter(h + 4, 0.8f), r + over, tall * (1.05f - 0.42f * over));
        b.color(i % 3 ? 0x5a4c2c : 0x77633a);
        blade(b, root, knee, tip, 0.013f + 0.010f * hash01(h + 6), 9, 0, 0.9f);
        if (i % 5 == 0) {
            const vec3 d = glm::normalize(tip - knee);
            for (int k = 0; k < 12; ++k) {
                const float u = static_cast<float>(k) / 12;
                const vec3 p = tip - d * (0.24f * (1 - u)), out = polar(a + static_cast<float>(k) * 2.4f, 0.055f, -0.02f);
                b.wind(0.9f, 0.9f).color(0x8a7048).leaf(p, p + d * 0.08f + out, 0.012f);
            }
        }
    }
    done(M::TallReeds);

    // A tussock of the steppe: a hundred winters of its own dead blades, and this year's standing in it.
    b.ink(0);
    for (int i = 0; i < 52; ++i) {
        const uint32_t h = 5000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.10f * std::sqrt(hash01(h)), old = i % 3 == 0 ? 1.0f : 0.0f, tall = (0.20f + 0.30f * hash01(h + 1)) * (1 - 0.45f * old), over = 0.08f + (0.14f + 0.15f * old) * hash01(h + 2);
        constexpr uint32_t dry[] = {0x9a8350, 0xb09a62, 0x7c6a40, 0x8a7444};
        b.color(old > 0 ? 0x5c4d32 : dry[h % 4]);
        blade(b, polar(a, r, -0.03f), polar(a, r + over * 0.35f, tall), polar(a + jitter(h + 3, 0.6f), r + over, tall * (0.96f - 0.6f * old)), 0.0085f, 4, 0, 0.42f);
    }
    done(M::Tussock);

    // Dwarf birch and bilberry: knee high wood with small hard leaves.
    for (int i = 0; i < 15; ++i) {
        const uint32_t h = 7000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.24f + 0.18f * hash01(h), tall = 0.16f + 0.20f * hash01(h + 1);
        b.color(0x3a2a20).ink(0.3f).wind(0, 0.12f).tube({polar(a, 0.05f, -0.02f), polar(a, r * 0.6f, tall * 0.62f), polar(a + 0.3f, r, tall)}, {0.012f, 0.009f, 0.003f}, 3);
        for (int k = 0; k < 13; ++k) {
            const uint32_t s = h * 3 + static_cast<uint32_t>(k) * 5;
            const vec3 p = polar(a + jitter(s, 0.42f), r * (0.45f + 0.6f * hash01(s + 1)), tall * (0.55f + 0.5f * hash01(s + 2)));
            b.ink(0).team(1).color(0x808080).wind(0.08f, 0.14f).leaf(p, p + vec3(jitter(s + 3, 0.06f), 0.035f + jitter(s + 4, 0.03f), jitter(s + 5, 0.06f)), 0.026f);
        }
    }
    b.team(0).wind(0, 0).ink(1);
    done(M::Heath);
}

}  // namespace game
