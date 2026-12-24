// Things that only stand in tableaux: a shelter of bent saplings never finished, old bare trees,
// and what grows by the feet of whoever is looking.
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include "game/carving.h"
#include "game/models.h"

namespace game {
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }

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
        b.of(Matter::Bark).color(k % 2 ? 0x6b5848 : 0x5a493a).tube(spine, r, 8);
    }
}

void band(MeshBuilder& b, float t, float out, uint32_t seed) {       // a withy round it, open at the door
    std::vector<vec3> spine;
    std::vector<float> r;
    const float from = kPi / 2 + (t < 0.6f ? kDoor + 0.05f : 0), to = kPi / 2 + kTau - (t < 0.6f ? kDoor + 0.05f : 0);
    for (int i = 0; i <= 26; ++i) {
        const float a = glm::mix(from, to, static_cast<float>(i) / 26);
        spine.push_back(onDome(a, t + jitter(seed + static_cast<uint32_t>(i), 0.012f), out + jitter(seed + 50 + static_cast<uint32_t>(i), 0.012f)));
        r.push_back(0.021f);
    }
    b.of(Matter::Bark).color(0x74604c).tube(spine, r, 6);
}

// A shelter begun this afternoon: saplings bent over and tied to their opposite, withies, and the first skins on the windward side.
void domeFrame(MeshBuilder& b) {
    hoops(b, 7, false);
    band(b, 0.20f, 0.02f, 11);
    band(b, 0.42f, 0.02f, 12);
    band(b, 0.66f, 0.02f, 13);
    lashing(b, {0, kDomeTall + 0.04f, 0}, {0, 1, 0}, 0.10f);
    for (int k = 0; k < 7; ++k)
        for (const float t : {0.20f, 0.42f}) {
            const float a = kPi * (static_cast<float>(k) + 0.5f) / 7 + jitter(static_cast<uint32_t>(k) + 40, 0.07f);
            lashing(b, onDome(a, t, 0.035f), onDome(a, t + 0.05f) - onDome(a, t), 0.044f);
        }
    auto wall = [](float a0) -> Chart {
        return [=](vec2 p) {
            const float t = glm::clamp(p.y / 2.05f, -0.04f, 1.0f), c = std::max(kDomeWide * std::pow(std::max(std::cos(t * kPi / 2), 0.0f), 0.74f), 0.3f);
            return onDome(a0 - p.x / c, t, 0.065f);
        };
    };
    for (int j = 0; j < 4; ++j) pelt(b, wall(kPi * 0.94f + 0.44f * static_cast<float>(j)), {{0, 0.38f}, {0.32f, 0.44f}, 0.06f * static_cast<float>(j % 2 ? 1 : -1), 0.010f * static_cast<float>(j % 2), hideTone(static_cast<uint32_t>(j) + 3), static_cast<uint32_t>(j) + 700, j == 2 ? 0.7f : 0.0f, j == 1});
    for (int j = 0; j < 2; ++j) pelt(b, wall(kPi * 1.02f + 0.50f * static_cast<float>(j)), {{0, 0.92f}, {0.33f, 0.42f}, 0.10f, 0.035f, hideTone(static_cast<uint32_t>(j) + 9), static_cast<uint32_t>(j) + 720});
    painted(b, wall(kPi * 1.08f), {0, 0.84f}, 0.36f, engine::GlHand, 0.1f, 0.052f);
    // more of them lie ready, and the poles that were not needed any more
    pelt(b, lying({1.62f, 0.03f, 0.62f}, 0.5f), {{0, 0}, {0.34f, 0.46f}, 0, 0.02f, hideTone(12), 731});
    pelt(b, lying({1.60f, 0.07f, 0.66f}, 0.9f), {{0, 0}, {0.30f, 0.42f}, 0, 0.03f, furTone(2), 732, 0, true});
    for (int j = 0; j < 4; ++j) pole(b, {1.30f + 0.10f * static_cast<float>(j), 0.05f + 0.02f * static_cast<float>(j % 2), -0.95f}, {1.52f + 0.07f * static_cast<float>(j), 0.06f, 0.25f + 0.1f * static_cast<float>(j)}, 0.032f, 0.020f);
    for (uint32_t k = 0; k < 9; ++k) rubble(b, onDome(kPi * 0.85f + 0.21f * static_cast<float>(k), 0, 0.16f) + vec3(0, 0.03f, 0), vec3(0.12f, 0.085f, 0.10f) * (0.8f + 0.5f * hash01(k + 3)), k + 740);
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
    b.wind(0.02f * static_cast<float>(5 - left), 0.03f * static_cast<float>(6 - left)).bough(spine, thick, left > 3 ? 11 : left > 2 ? 8 : left > 0 ? 5 : 3, left > 1 ? 3 : left > 0 ? 2 : 1);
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
    b.of(Matter::Bark).color(0x5a4a3c);
    for (int k = 0; k < 5; ++k) {       // roots gripping the ground
        const float a = kTau * static_cast<float>(k) / 5 + jitter(seed + static_cast<uint32_t>(k), 0.4f);
        b.bough({polar(a, 0.05f, 0.46f), polar(a, 0.18f, 0.12f), polar(a + jitter(seed + static_cast<uint32_t>(k) + 9, 0.3f), 0.56f, -0.10f)}, {0.135f, 0.090f, 0.018f}, 8, 4);
    }
    limb(b, {0, -0.1f, 0}, glm::normalize(vec3(jitter(seed, 0.2f), 1, jitter(seed + 1, 0.2f))), tall, 0.19f, 5, seed);
    b.wind(0, 0);
}

}  // namespace

void sculptProps(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    domeFrame(b), done(M::DomeFrame);
    bareTree(b, 41, 1.75f), done(M::BareTreeA);
    bareTree(b, 977, 1.45f), done(M::BareTreeB);

    // Reeds against the light, right in front of the eye: long stalks that arch over, some with a plume.
    for (int i = 0; i < 48; ++i) {
        const uint32_t h = 3000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.34f * std::sqrt(hash01(h)), tall = 0.7f + 0.9f * hash01(h + 1), over = 0.20f + 0.85f * hash01(h + 2) * hash01(h + 5);
        const vec3 root = polar(a, r, -0.1f), tip = polar(a + jitter(h + 4, 0.8f), r + over, tall * (1.02f - 0.40f * over));
        b.of(Matter::Grass).color(i % 3 ? 0x756840 : 0x91804e).wind(0, 0.9f).blade(root, tip, 0.011f + 0.008f * hash01(h + 6), tall * (0.05f + 0.26f * over), 10);
        if (i % 5 == 0) {
            const vec3 d = glm::normalize(tip - root - vec3(0, tall * 0.35f, 0));
            for (int k = 0; k < 22; ++k) {
                const float u = static_cast<float>(k) / 22;
                const vec3 p = tip - d * (0.26f * (1 - u)) + vec3(0, 0.06f * (1 - u) * over, 0), out = polar(a + static_cast<float>(k) * 2.4f, 0.050f * (1.2f - u), -0.02f);
                b.wind(0.9f, 0.9f).color(k % 3 ? 0x9a8056 : 0x7c6440).leaf(p, p + d * 0.075f + out, 0.0085f);
            }
        }
    }
    b.wind(0, 0);
    done(M::TallReeds);

    // A tussock of the steppe: a hundred winters of its own dead blades, and this year's standing in it.
    for (int i = 0; i < 96; ++i) {
        const uint32_t h = 5000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.10f * std::sqrt(hash01(h)), old = i % 3 == 0 ? 1.0f : 0.0f, tall = (0.20f + 0.30f * hash01(h + 1)) * (1 - 0.45f * old), over = 0.08f + (0.14f + 0.15f * old) * hash01(h + 2);
        constexpr uint32_t dry[] = {0xa8905a, 0xbca66c, 0x8a7848, 0x98824c};
        b.of(Matter::Grass).color(old > 0 ? 0x6e5e40 : dry[h % 4]).wind(0, 0.42f).blade(polar(a, r, -0.03f), polar(a + jitter(h + 3, 0.6f), r + over, tall * (0.98f - 0.6f * old)), 0.0062f, tall * (0.10f + 0.22f * old), 5);
    }
    for (int i = 0; i < 7; ++i) {       // and a few stalks gone to seed
        const uint32_t h = 6000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 0.9f + hash01(h), tall = 0.46f + 0.16f * hash01(h + 1);
        const vec3 root = polar(a, 0.05f, 0), tip = polar(a, 0.12f + 0.14f * hash01(h + 2), tall);
        b.of(Matter::Grass).color(0xb09a66).wind(0, 0.5f).blade(root, tip, 0.0034f, 0.03f, 4);
        for (int k = 0; k < 6; ++k) { const vec3 p = glm::mix(root, tip, 0.80f + 0.035f * static_cast<float>(k)); b.color(0xc4ac7a).wind(0.45f, 0.5f).leaf(p, p + polar(a + 2.4f * static_cast<float>(k), 0.014f, 0.032f), 0.006f); }
    }
    b.wind(0, 0);
    done(M::Tussock);

    // Dwarf birch and bilberry: knee high wood with small hard leaves.
    for (int i = 0; i < 17; ++i) {
        const uint32_t h = 7000 + static_cast<uint32_t>(i) * 9;
        const float a = static_cast<float>(i) * 2.39996f, r = 0.24f + 0.18f * hash01(h), tall = 0.16f + 0.20f * hash01(h + 1);
        const vec3 root = polar(a, 0.05f, -0.02f), mid = polar(a, r * 0.6f, tall * 0.62f), tip = polar(a + 0.3f, r, tall);
        b.team(0).of(Matter::Bark).color(0x4a382c).wind(0, 0.12f).bough({root, mid, tip}, {0.011f, 0.008f, 0.003f}, 5, 2);
        b.of(Matter::Spray).team(1).around({0, 0.05f, 0}, 0.42f, 0.5f);
        for (int k = 0; k < 9; ++k) {
            const uint32_t s = h * 3 + static_cast<uint32_t>(k) * 5;
            const vec3 p = glm::mix(mid, tip, -0.5f + 1.4f * hash01(s)), way = glm::normalize(tip - root + vec3(jitter(s + 1, 0.30f), 0.10f + jitter(s + 2, 0.12f), jitter(s + 3, 0.30f)));
            const vec3 side = glm::normalize(glm::cross(way, vec3(jitter(s + 4, 0.6f), 1, jitter(s + 5, 0.6f))));
            b.color(0x9a9a9a).wind(0.08f, 0.14f).leaflet(p, p + way * (0.095f + 0.04f * hash01(s + 6)), side * 0.036f);
        }
        b.around({0, 0, 0}, 0, 0);
    }
    b.of(Matter::Plain).team(0).wind(0, 0);
    done(M::Heath);
}

}  // namespace game
