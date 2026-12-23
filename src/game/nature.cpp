// Everything that grows or lies about: trees and how they come down, berries, flint,
// fish under the water and the small cover that keeps the ground from looking bare.
#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

// --- sculpting -------------------------------------------------------------------------------

namespace {
constexpr float kStumpTop = 0.35f;
constexpr float kTau = glm::two_pi<float>();

vec3 polar(float angle, float radius, float y) { return {std::cos(angle) * radius, y, std::sin(angle) * radius}; }

// An old spruce: tier on tier of drooping boughs round a dark core.
constexpr float kPineTop = 3.55f;
void pine(engine::MeshBuilder& b) {
    constexpr int kTiers = 11;
    constexpr uint32_t greens[] = {0x2b3a30, 0x34453a, 0x26332c, 0x3c4a36};
    uint32_t seed = 11;
    for (int t = 0; t < kTiers; ++t) {
        const float v = static_cast<float>(t) / (kTiers - 1), y = glm::mix(0.62f, 3.12f, std::pow(v, 0.92f));
        const float r = glm::mix(0.74f, 0.13f, std::pow(v, 0.85f)) * (0.88f + 0.24f * hash01(seed + 3)), x = 0.05f * std::sin(static_cast<float>(t) * 1.9f);
        b.ink(0.5f).color(0x1b2620).wind(0.05f, y * 0.35f).transform(glm::translate(mat4(1), vec3(x, y, 0)));
        b.lathe({{0.0f, 0.42f}, {r * 0.36f, 0.12f}, {r * 0.72f, -0.10f}}, 9, 0.12f, seed += 7);
        const int boughs = 13 - t / 2;
        for (int i = 0; i < boughs; ++i) {
            const auto h = seed + static_cast<uint32_t>(i) * 5u;
            const float a = kTau * (static_cast<float>(i) + 0.7f * hash01(h)) / static_cast<float>(boughs) + static_cast<float>(t) * 0.7f;
            const float len = r * (0.82f + 0.38f * hash01(h + 1)), sag = 0.17f + 0.13f * hash01(h + 2), wide = 0.055f + 0.10f * r;
            const vec3 root = polar(a, r * 0.12f, 0.20f), knee = polar(a, len * 0.62f, 0.06f), tip = polar(a, len, -sag);
            const vec3 side = polar(a + kTau / 4, wide, 0);
            b.color(greens[(h >> 2) % 4]).ink(0.35f);
            for (float s : {-1.0f, 1.0f}) {  // two needled sides folded along the rib
                const vec3 e = side * s + vec3(0, -0.055f, 0);
                const vec3 mid = knee + e, out = glm::mix(knee, tip, 0.55f) + e * 0.7f;
                if (s > 0) { b.tri(root, mid, knee); b.tri(knee, mid, out); b.tri(knee, out, tip); }
                else { b.tri(root, knee, mid); b.tri(knee, out, mid); b.tri(knee, tip, out); }
            }
        }
    }
    b.transform(mat4(1)).ink(0.5f).color(0x2c3a30).tube({{0.03f, 3.1f, 0}, {0.05f, kPineTop, 0}}, {0.07f, 0.0f}, 5);
    b.wind(0, 0).ink(1);
}

// Loose leaves scattered through a ball of air, each its own small blade.
void foliageBall(engine::MeshBuilder& b, vec3 at, vec3 r, int n, float leaf, const uint32_t* tones, size_t count, uint32_t seed) {
    for (int i = 0; i < n; ++i) {
        const auto h = seed + static_cast<uint32_t>(i) * 7u;
        const float a = static_cast<float>(i) * 2.39996f, y = 1 - 2 * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        const vec3 d = vec3(std::cos(a) * std::sqrt(1 - y * y), y, std::sin(a) * std::sqrt(1 - y * y)) * (0.72f + 0.34f * hash01(h));
        const vec3 p = at + d * r, out = glm::normalize(d + vec3(hash01(h + 1) - 0.5f, hash01(h + 2) - 0.75f, hash01(h + 3) - 0.5f) * 1.1f);
        b.color(tones[h % count]).leaf(p, p + out * leaf * (0.75f + 0.5f * hash01(h + 4)), leaf * 0.42f);
    }
}

void birchCrown(engine::MeshBuilder& b) {
    struct Clump { vec3 at; float r; };
    const Clump clumps[] = {{{0.02f, 2.10f, 0.00f}, 0.36f}, {{-0.36f, 1.62f, 0.10f}, 0.30f}, {{0.36f, 1.76f, -0.08f}, 0.29f},
                            {{-0.12f, 1.86f, -0.28f}, 0.27f}, {{0.18f, 2.46f, 0.06f}, 0.24f}, {{0.10f, 1.52f, 0.28f}, 0.22f}};
    constexpr uint32_t rust[] = {0x8a5a26, 0x9c6b2c, 0x6f4420, 0xab7a34, 0x7c4c22}, dusk[] = {0x6a4320};
    uint32_t seed = 31;
    b.ink(0).wind(0.25f, 0.9f);
    for (const Clump& c : clumps) {
        b.color(dusk[0]).blob(c.at, vec3(c.r * 0.40f, c.r * 0.30f, c.r * 0.40f), 0.4f, 4, 7, seed += 5);
        foliageBall(b, c.at, {c.r, c.r * 0.78f, c.r}, 46, 0.12f, rust, 5, seed * 13);
    }
    b.wind(0, 0).ink(1);
}

void sculptTrees(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };

    b.color(0x4a3526).tube({{0, -0.12f, 0}, {0, 0.07f, 0}, {0, kStumpTop, 0}}, {0.21f, 0.165f, 0.148f}, 6);
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * 2.2f + 0.4f;
        b.tube({polar(a, 0.1f, 0.13f), polar(a + 0.15f, 0.25f, 0.02f), polar(a, 0.36f, -0.06f)}, {0.075f, 0.045f, 0.0f}, 3);
    }
    b.color(0xc9a46c).lathe({{0.0f, 0.375f}, {0.135f, 0.353f}}, 7);
    b.color(0x8a6840).lathe({{0.0f, 0.385f}, {0.055f, 0.368f}}, 5);
    done(M::Stump);

    b.color(0x46322a).tube({{0, 0, 0}, {0.03f, 0.6f, 0.01f}, {-0.02f, 1.4f, -0.02f}, {0.04f, 2.3f, 0}, {0.04f, 3.2f, 0}},
                           {0.150f, 0.120f, 0.095f, 0.060f, 0.012f}, 7);
    b.color(0x5a4232).tube({{0.02f, 0.3f, 0}, {0.2f, 0.34f, 0.08f}, {0.25f, 0.45f, 0.1f}}, {0.035f, 0.02f, 0.0f}, 3);
    done(M::PineTrunk);
    pine(b);
    done(M::PineCrown);

    const std::vector<vec3> birch{{0, 0, 0}, {0.06f, 0.45f, 0.02f}, {-0.04f, 0.95f, 0}, {0.03f, 1.6f, 0}, {0.10f, 2.35f, 0.03f}};
    b.color(0xb9b2a2).tube(birch, {0.148f, 0.105f, 0.08f, 0.05f, 0.012f}, 7);
    b.color(0x2e2824).ink(0.3f);  // bark scars
    b.tube({{0.018f, 0.13f, 0.006f}, {0.024f, 0.175f, 0.008f}}, {0.141f, 0.138f}, 5);
    b.tube({{0.052f, 0.51f, 0.018f}, {0.047f, 0.54f, 0.017f}}, {0.108f, 0.107f}, 5);
    b.tube({{-0.02f, 0.82f, 0.005f}, {-0.028f, 0.88f, 0.004f}}, {0.092f, 0.089f}, 5);
    b.ink(1).color(0x8f8674);
    b.tube({{0.03f, 0.75f, 0.01f}, {-0.2f, 1.2f, 0.08f}, {-0.36f, 1.62f, 0.1f}}, {0.045f, 0.028f, 0.008f}, 3);
    b.tube({{-0.03f, 0.98f, 0}, {0.18f, 1.35f, -0.05f}, {0.36f, 1.76f, -0.08f}}, {0.04f, 0.025f, 0.008f}, 3);
    done(M::BirchTrunk);
    birchCrown(b);
    done(M::BirchCrown);

    b.color(0x6c5c4e).tube({{0, 0, 0}, {0.09f, 0.42f, 0.02f}, {-0.07f, 0.85f, -0.03f}, {0.06f, 1.3f, 0.02f}, {-0.02f, 1.75f, 0}},
                           {0.150f, 0.108f, 0.082f, 0.052f, 0.0f}, 6);
    b.color(0x5c4e43);
    b.tube({{0.06f, 0.55f, 0}, {0.38f, 0.82f, 0.05f}, {0.45f, 1.18f, 0.02f}}, {0.055f, 0.033f, 0.0f}, 4);
    b.tube({{0.34f, 0.8f, 0.04f}, {0.62f, 0.86f, 0.1f}}, {0.026f, 0.0f}, 3);
    b.tube({{-0.06f, 0.9f, -0.02f}, {-0.34f, 1.08f, 0.14f}, {-0.6f, 1.05f, 0.2f}}, {0.048f, 0.026f, 0.0f}, 4);
    b.tube({{-0.3f, 1.06f, 0.12f}, {-0.36f, 1.45f, 0.12f}}, {0.024f, 0.0f}, 3);
    b.tube({{0.04f, 1.2f, 0.01f}, {0.2f, 1.45f, -0.2f}, {0.16f, 1.72f, -0.28f}}, {0.033f, 0.018f, 0.0f}, 3);
    done(M::DeadTrunk);

    // The cut faces +Z: a shadowed upper face and a bright lower one, proud of the bark.
    b.flat(true).ink(0.45f);
    b.color(0xa87c48).tri({-0.12f, 0, 0.155f}, {0.12f, 0, 0.155f}, {0.015f, 0.105f, 0.168f});
    b.color(0xf0d49a).tri({-0.12f, 0, 0.155f}, {-0.01f, -0.075f, 0.172f}, {0.12f, 0, 0.155f});
    done(M::Notch);

    b.color(0x503a2a).tube({{0, 0, 0}, {0.012f, 0.008f, 0.5f}, {0, 0, 1}}, {0.13f, 0.125f, 0.118f}, 7);
    b.color(0xc9a46c).flat(true).ink(0);
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) / 7 * kTau, c = static_cast<float>(i + 1) / 7 * kTau;
        const vec3 p{std::cos(a) * 0.1f, std::sin(a) * 0.1f, 0}, q{std::cos(c) * 0.1f, std::sin(c) * 0.1f, 0};
        b.tri({0, 0, 1.004f}, p + vec3(0, 0, 1.004f), q + vec3(0, 0, 1.004f));
        b.tri({0, 0, -0.004f}, q - vec3(0, 0, 0.004f), p - vec3(0, 0, 0.004f));
    }
    done(M::Log);
}

void sculptResources(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };

    struct Lump { vec3 at, r; uint32_t color; };
    const Lump lumps[] = {{{0.00f, 0.25f, 0.00f}, {0.31f, 0.29f, 0.31f}, 0x4b5729}, {{0.23f, 0.17f, 0.10f}, {0.22f, 0.19f, 0.21f}, 0x3b4724},
                          {{-0.21f, 0.19f, 0.13f}, {0.23f, 0.21f, 0.22f}, 0x647034}, {{-0.08f, 0.16f, -0.23f}, {0.24f, 0.19f, 0.22f}, 0x56602c},
                          {{0.14f, 0.34f, -0.12f}, {0.19f, 0.18f, 0.19f}, 0x6a7236}};
    uint32_t seed = 51;
    constexpr uint32_t leaves[] = {0x46552c, 0x37452a, 0x586332, 0x4f5a2e, 0x5f4a2a};
    b.ink(0);
    for (const Lump& l : lumps) {
        b.color(0x252f1c).wind(0, 0.3f).blob(l.at, l.r * 0.74f, 0.28f, 4, 7, seed += 3);
        foliageBall(b, l.at, l.r, 54, 0.105f, leaves, 5, seed * 17);
    }
    b.color(0x6f7a3a);
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * 2.4f, y = 0.12f + hash01(static_cast<uint32_t>(i) + 70) * 0.3f;
        b.leaf(polar(a, 0.28f, y), polar(a + 0.2f, 0.53f, y + 0.06f), 0.06f);
    }
    done(M::BushLeaves);

    // One third of a full crop; turned copies make up the rest.
    b.color(0xa3301f).wind(0.25f, 0.25f).ink(0.55f);
    const vec3 berries[] = {{0.36f, 0.33f, 0.14f}, {0.14f, 0.53f, 0.14f}, {0.42f, 0.2f, -0.12f}, {0.02f, 0.39f, 0.34f},
                            {0.3f, 0.43f, -0.17f}, {0.22f, 0.16f, 0.38f}};
    for (const vec3 p : berries) b.blob(p, vec3(0.048f), 0.1f, 3, 5, seed += 3);
    done(M::BushBerries);

    // Hazel: a sheaf of thin stems from one root, broad leaves above, light falling through.
    constexpr uint32_t hazel[] = {0x5f6a30, 0x74783a, 0x4e5a2c, 0x857c3a, 0x6b6a30};
    const vec3 tops[] = {{0.34f, 1.12f, 0.1f}, {-0.3f, 1.2f, 0.16f}, {0.05f, 1.36f, -0.24f}, {-0.12f, 0.95f, 0.36f}, {0.2f, 0.92f, -0.36f}, {-0.36f, 0.9f, -0.2f}};
    for (const vec3 t : tops)
        b.color(0x5c4632).ink(0.5f).wind(0, 0.25f).tube({{t.x * 0.15f, -0.08f, t.z * 0.15f}, {t.x * 0.5f, t.y * 0.5f, t.z * 0.5f}, t}, {0.034f, 0.026f, 0.008f}, 4);
    b.ink(0).wind(0.25f, 0.5f);
    for (const vec3 t : tops) {
        b.color(0x2f381e).blob(t - vec3(0, 0.08f, 0), {0.15f, 0.12f, 0.15f}, 0.35f, 3, 6, seed += 3);
        foliageBall(b, t - vec3(0, 0.06f, 0), {0.3f, 0.24f, 0.3f}, 34, 0.15f, hazel, 5, seed * 17);
    }
    done(M::HazelLeaves);
    b.wind(0.25f, 0.5f).ink(0.5f);
    for (int i = 0; i < 14; ++i) {
        const vec3 t = tops[i % 6];
        const vec3 p = t + polar(static_cast<float>(i) * 2.1f, 0.27f, -0.1f - 0.12f * hash01(static_cast<uint32_t>(i) + 9));
        b.color(0x9aa04a).blob(p + vec3(0, 0.03f, 0), {0.05f, 0.035f, 0.05f}, 0.2f, 3, 5, seed += 3);
        b.color(0xb07a3e).blob(p, vec3(0.043f), 0.05f, 4, 6, seed += 3);
    }
    done(M::HazelNuts);

    // Cattails: tall blades and brown velvet heads.
    b.ink(0).flat(true);
    for (int i = 0; i < 26; ++i) {
        const auto h = static_cast<uint32_t>(i) * 5u + 700u;
        const float a = static_cast<float>(i) * 2.4f, r = 0.34f * std::sqrt(hash01(h)), tall = 0.6f + 0.5f * hash01(h + 1);
        const vec3 foot = polar(a, r, -0.3f), tip = polar(a + 0.4f, r + 0.05f + 0.2f * hash01(h + 2), tall);
        b.color(i % 3 ? 0x6f7038 : 0x968a48).wind(0.1f, 0.6f).leaf(foot, tip, 0.04f);
    }
    b.flat(false).ink(0.4f);
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) * 2.7f + 0.5f, r = 0.08f + 0.2f * hash01(static_cast<uint32_t>(i) + 730), tall = 0.8f + 0.32f * hash01(static_cast<uint32_t>(i) + 740);
        const vec3 foot = polar(a, r, -0.3f), top = polar(a, r * 1.3f, tall);
        b.color(0x7a7440).wind(0.2f, 0.5f).tube({foot, top}, {0.012f, 0.009f}, 3);
        b.color(0x5a3620).tube({top - vec3(0, 0.21f, 0), top - vec3(0, 0.19f, 0), top - vec3(0, 0.04f, 0), top - vec3(0, 0.02f, 0)}, {0.01f, 0.04f, 0.04f, 0.01f}, 6);
        b.color(0x9a8a50).tube({top - vec3(0, 0.02f, 0), top + vec3(0, 0.09f, 0)}, {0.012f, 0.003f}, 3);
    }
    b.wind(0, 0);
    done(M::Cattail);

    // Stone as it lies: about one unit across, sunk a little into the ground.
    auto boulder = [&](vec3 at, vec3 r, uint32_t color, uint32_t s) { b.color(color).flat(true).ink(0.7f).blob(at, r, 0.20f, 6, 9, s); };
    auto block = [&](vec3 at, vec3 half, float yaw, float tip, uint32_t color, uint32_t s) {
        vec3 k[8];
        const mat4 xf = glm::rotate(glm::rotate(glm::translate(mat4(1), at), yaw, vec3(0, 1, 0)), tip, vec3(1, 0, 0.3f));
        for (uint32_t i = 0; i < 8; ++i) {
            const vec3 c((i & 1) ? 1 : -1, (i & 2) ? 1 : -1, (i & 4) ? 1 : -1);
            const vec3 j(hash01(s + i * 3) - 0.5f, hash01(s + i * 3 + 1) - 0.5f, hash01(s + i * 3 + 2) - 0.5f);
            k[i] = vec3(xf * vec4(half * (c + j * 0.30f), 1));
        }
        b.color(color).flat(true).ink(0.7f);
        b.quad(k[4], k[5], k[7], k[6]); b.quad(k[1], k[0], k[2], k[3]);
        b.quad(k[5], k[1], k[3], k[7]); b.quad(k[0], k[4], k[6], k[2]);
        b.quad(k[6], k[7], k[3], k[2]); b.quad(k[0], k[1], k[5], k[4]);
    };
    constexpr uint32_t kCliff = 0x7c766d, kCliffDark = 0x68635d, kNodule = 0x33363c, kChalk = 0xb0aa9c;
    boulder({0, 0.24f, 0}, {0.48f, 0.42f, 0.44f}, 0x77726a, 5);
    b.color(kNodule).blob({0.20f, 0.36f, 0.32f}, {0.13f, 0.10f, 0.10f}, 0.25f, 4, 6, 6);
    done(M::FlintA);
    block({0, 0.27f, 0}, {0.46f, 0.30f, 0.36f}, 0.3f, 0.10f, kCliff, 210);
    b.color(kNodule).blob({0.16f, 0.30f, 0.36f}, {0.15f, 0.07f, 0.09f}, 0.25f, 4, 6, 8);
    done(M::FlintB);
    block({-0.12f, 0.13f, 0}, {0.34f, 0.16f, 0.27f}, 0.8f, -0.2f, kChalk, 230);
    b.color(kNodule).blob({0.22f, 0.12f, 0.10f}, {0.22f, 0.16f, 0.18f}, 0.35f, 4, 6, 9);
    done(M::FlintC);
    block({0, 0.22f, 0}, {0.50f, 0.38f, 0.42f}, 0.15f, 0.06f, kCliff, 250);
    block({0.10f, 0.72f, -0.05f}, {0.36f, 0.17f, 0.32f}, 0.45f, -0.05f, kCliffDark, 270);
    done(M::BlockA);
    block({0, 0.30f, 0}, {0.42f, 0.50f, 0.38f}, -0.2f, 0.10f, kCliffDark, 290);
    block({0.42f, 0.05f, 0.30f}, {0.24f, 0.18f, 0.26f}, 0.7f, 0.3f, kCliff, 310);
    done(M::BlockB);
    boulder({0, 0.2f, 0}, {0.52f, 0.40f, 0.46f}, 0x6f6b64, 12);
    boulder({0.42f, 0.08f, 0.26f}, {0.22f, 0.17f, 0.2f}, 0x7d786f, 13);
    done(M::BoulderA);
    b.color(0x5a5650).flat(true).ink(0.7f).blob({0, 0, 0}, {0.55f, 0.47f, 0.51f}, 0.30f, 7, 10, 12);
    done(M::RoundStone);
    b.flat(false);

    b.color(0x0d1418).ink(0.45f);
    b.tube({{0, 0, -0.13f}, {0, 0, -0.04f}, {0, 0, 0.09f}, {0, 0, 0.2f}}, {0.012f, 0.05f, 0.062f, 0.0f}, 6);
    b.leaf({0, 0.004f, -0.11f}, {0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0, 0.004f, -0.11f}, {-0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0.04f, 0, 0.05f}, {0.12f, -0.01f, -0.01f}, 0.02f);
    b.leaf({-0.04f, 0, 0.05f}, {-0.12f, -0.01f, -0.01f}, 0.02f);
    done(M::Fish);
}

void sculptCover(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    auto blades = [&](int n, float height, float spread, float width, uint32_t dark, uint32_t light, uint32_t seed) {
        for (int i = 0; i < n; ++i) {
            const float a = static_cast<float>(i) * 2.4f + hash01(seed + static_cast<uint32_t>(i));
            const float h = height * (0.6f + 0.6f * hash01(seed + 20u + static_cast<uint32_t>(i)));
            b.color(i & 1 ? light : dark).wind(0, 0.45f).leaf(polar(a, 0.025f, -0.01f), polar(a, spread, h), width);
        }
    };
    b.ink(0).flat(true);
    blades(6, 0.20f, 0.11f, 0.022f, 0x625f27, 0x8f8237, 1);
    done(M::GrassA);
    b.ink(0).flat(true);
    blades(6, 0.30f, 0.14f, 0.018f, 0x8a6f30, 0xc0a453, 40);
    done(M::GrassB);

    b.ink(0.25f).flat(true).wind(0, 0.25f);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.1f + 0.3f * hash01(static_cast<uint32_t>(i) + 3);
        b.color(i & 1 ? 0x5f6c2e : 0x3f4c22).leaf(polar(a, 0.02f, 0.02f), polar(a, 0.33f, 0.13f + 0.08f * static_cast<float>(i % 3)), 0.075f);
    }
    done(M::Fern);

    for (const auto& [id, petal] : {std::pair{M::FlowerWhite, 0xe4dcc0u}, std::pair{M::FlowerRed, 0xa84030u}}) {
        b.ink(0.2f).flat(true);
        const vec3 heads[] = {{0.07f, 0.17f, 0.02f}, {-0.08f, 0.13f, 0.06f}, {0.0f, 0.2f, -0.07f}};
        for (const vec3 h : heads) {
            b.color(0x55602a).wind(0, 0.3f).leaf({h.x * 0.3f, 0, h.z * 0.3f}, h, 0.016f);
            b.color(petal).wind(0.3f, 0.3f).quad(h + vec3(-0.042f, 0, 0), h + vec3(0, 0.012f, 0.042f), h + vec3(0.042f, 0, 0), h + vec3(0, 0.012f, -0.042f));
        }
        done(id);
    }

    b.ink(0).flat(true);
    blades(5, 0.55f, 0.13f, 0.022f, 0x6e6a30, 0xa08f48, 80);
    b.color(0x50321f).wind(0.3f, 0.45f).leaf({0.02f, 0.4f, 0.01f}, {0.035f, 0.57f, 0.02f}, 0.035f);
    done(M::Reeds);

    b.ink(0.35f);
    b.color(0x857a68).blob({0.02f, 0.01f, 0}, {0.075f, 0.045f, 0.062f}, 0.15f, 2, 6, 5);
    b.color(0x6b6256).blob({-0.1f, 0.0f, 0.08f}, {0.046f, 0.03f, 0.042f}, 0.15f, 2, 6, 9);
    done(M::Pebbles);

    b.ink(0.35f);
    for (const vec3 p : {vec3(0, 0.11f, 0), vec3(0.1f, 0.075f, 0.05f)}) {
        b.color(0xd9ccaa).leaf({p.x, 0, p.z}, p, 0.022f);
        b.color(0x9a4a2c).lathe({{0.0f, p.y + 0.05f}, {p.y * 0.7f, p.y - 0.005f}}, 5);
    }
    done(M::Mushroom);

    b.ink(0.4f).flat(true);
    b.color(0xd8cdb0).blob({0, 0.05f, 0}, {0.085f, 0.065f, 0.11f}, 0.15f, 3, 4, 21);
    b.leaf({-0.05f, 0.04f, 0.04f}, {-0.2f, 0.13f, -0.02f}, 0.022f);
    b.leaf({0.05f, 0.04f, 0.04f}, {0.22f, 0.1f, -0.04f}, 0.022f);
    done(M::Bones);
}
}  // namespace

void sculptNature(Models& m) {
    sculptTrees(m);
    sculptResources(m);
    sculptCover(m);
}

// --- the living scene ------------------------------------------------------------------------

namespace {
constexpr uint32_t kStumpTicks = 240 * kTicksPerSecond;
constexpr uint32_t kStumpFade = 10 * kTicksPerSecond;
constexpr size_t kMaxStumps = 400;
constexpr float kLie = 2.9f;            // from the foot of a fallen trunk to where the tip rests

enum class Species : uint8_t { Pine, Birch, Dead };
struct Look {
    Species species;
    float size, tall, yaw;
    vec2 lean;                          // radians towards sim x,y
};

Look lookOf(const World& w, vec2 pos, uint32_t seed) {
    const Tile t{static_cast<int>(pos.x), static_cast<int>(pos.y)};
    const float forest = Map::inside(t) ? static_cast<float>(w.map().forest[static_cast<size_t>(Map::idx(t))]) / 255 : 0;
    const float birches = forest < 0.3f ? 0.38f : forest < 0.6f ? 0.18f : 0.05f;
    const float pick = hash01(seed);
    const Species s = pick < 0.05f ? Species::Dead : pick < 0.05f + birches ? Species::Birch : Species::Pine;
    return {s, treeSize(seed), treeSize(seed) * treeTall(seed), hash01(seed + 2) * kTau,
            vec2(hash01(seed + 3) - 0.5f, hash01(seed + 4) - 0.5f) * 0.13f};
}

vec3 flat3(vec2 v, float y = 0) { return {v.x, y, v.y}; }
vec2 toVec(Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }

// Leans things standing on the Y axis; the length of `tilt` is the angle.
mat4 tipped(vec2 tilt) {
    const float a = glm::length(tilt);
    return a < 1e-5f ? mat4(1) : glm::rotate(mat4(1), a, vec3(tilt.y, 0, -tilt.x) / a);
}
mat4 moved(vec3 p) { return glm::translate(mat4(1), p); }
mat4 turned(float yaw) { return glm::rotate(mat4(1), yaw, vec3(0, 1, 0)); }
mat4 scaled(vec3 s) { return glm::scale(mat4(1), s); }

float noise(vec2 p, uint32_t seed) {
    const vec2 i = glm::floor(p);
    vec2 f = p - i;
    f = f * f * (3.0f - 2.0f * f);
    auto v = [&](int dx, int dy) {
        return hash01(seed + static_cast<uint32_t>(static_cast<int>(i.x) + dx) * 7349u + static_cast<uint32_t>(static_cast<int>(i.y) + dy) * 9151u);
    };
    return glm::mix(glm::mix(v(0, 0), v(1, 0), f.x), glm::mix(v(0, 1), v(1, 1), f.x), f.y);
}

class Nature : public Part {
    struct Memory {
        Type type = Type::None;
        vec2 pos{0};
        uint32_t seed = 0;
        float hitAt = -1e6f;            // tick of the last blow
        vec2 from{0.7f, 0.7f};          // towards whoever struck it
        bool fresh = false;             // the blow has not thrown its bits yet
        bool landed = false;
        int leap = -1;                  // shoals: the last jump that splashed, and how far it got
    };
    struct Stump {
        vec2 pos;
        uint32_t seed, at;
    };
    struct Tuft {
        vec3 pos;
        float yaw, size, rank;
        M mesh;
    };

    std::unordered_map<uint32_t, Memory> memory_;
    std::deque<Stump> stumps_;
    std::vector<vec2> mine_;            // everyone and everything worth seeing
    std::vector<Tuft> cover_;           // sorted by tile
    std::vector<uint32_t> first_;       // tile -> first tuft, N*N+1 entries
    std::vector<uint8_t> shore_;

    bool owns(Type t) const override { return t == Type::Tree || t == Type::BerryBush || t == Type::Flint || t == Type::Shoal || t == Type::Reeds || t == Type::Hazel; }

    Memory& remember(const Entity& e) {
        Memory& m = memory_[e.id.v];
        m.type = e.type;
        m.pos = toVec(e.pos);
        m.seed = e.seed;
        return m;
    }

    void onEvent(const World& w, const Event& ev) override {
        if (ev.kind != Event::Strike) return;
        const Entity* e = w.find(ev.target);
        if (!e || !owns(e->type)) return;
        Memory& m = remember(*e);
        m.hitAt = static_cast<float>(w.now());
        m.fresh = true;
        if (const Entity* by = w.find(ev.who)) {
            const vec2 d = toVec(by->pos) - toVec(e->pos);
            if (glm::length(d) > 0.01f) m.from = glm::normalize(d);
        }
    }

    // --- once a frame ----------------------------------------------------------------------------

    void begin(Ctx& c) override {
        if (first_.empty()) scatter(c);
        mine_.clear();
        for (const Entity& e : c.w.entities())
            if ((isMobile(e.type) || e.owner) && c.seen(toVec(e.pos))) mine_.push_back(toVec(e.pos));
        std::erase_if(memory_, [&](const auto& entry) {
            if (c.w.find(Id{entry.first})) return false;
            const Memory& m = entry.second;
            if (m.type == Type::Tree) {
                stumps_.push_back({m.pos, m.seed, c.w.now()});
                if (stumps_.size() > kMaxStumps) stumps_.pop_front();
            }
            return true;
        });
        while (!stumps_.empty() && c.w.now() > stumps_.front().at + kStumpTicks + kStumpFade) stumps_.pop_front();
        for (const Stump& s : stumps_) drawOldStump(c, s);
        drawCover(c);
    }

    void drawOldStump(Ctx& c, const Stump& s) {
        const Tile t{static_cast<int>(s.pos.x), static_cast<int>(s.pos.y)};
        const vec3 at = flat3(s.pos, c.ground(s.pos));
        if (!c.onScreen(at, 1) || !(c.view.revealAll || c.w.explored(c.view.player, t)) || c.w.occupantOf(t)) return;
        const Look l = lookOf(c.w, s.pos, s.seed);
        const float age = static_cast<float>(c.w.now() - s.at);
        const float fade = 1 - glm::clamp((age - kStumpTicks) / kStumpFade, 0.0f, 1.0f);
        stump(c, at, l, fade);
    }

    static void stump(Ctx& c, vec3 at, const Look& l, float opacity = 1) {
        const float bright = l.species == Species::Birch ? 1.55f : l.species == Species::Dead ? 1.2f : 1.0f;
        c.out.add(M::Stump, instance(moved(at) * turned(l.yaw) * scaled(vec3(l.size)), {1, 1, 1, opacity}, {0, 0, 1e6f, bright}));
    }

    // --- entities --------------------------------------------------------------------------------

    void draw(Ctx& c, const Entity& e, vec3 at, float) override {
        switch (e.type) {
            case Type::Tree: tree(c, e, at); break;
            case Type::BerryBush: bush(c, e, at); break;
            case Type::Flint: flint(c, e, at); break;
            case Type::Reeds: cattails(c, e, at); break;
            case Type::Hazel: hazel(c, e, at); break;
            default: shoal(c, e, at); break;
        }
    }

    static float now(const Ctx& c) { return static_cast<float>(c.w.now()) + c.alpha; }

    // Damped swing after a blow, in radians away from the striker.
    static float shudder(float ticksSince, float strength) {
        const float t = std::max(ticksSince, 0.0f) / kTicksPerSecond;
        return t > 1.5f ? 0 : strength * std::exp(-3.8f * t) * std::sin(t * 27);
    }

    static void flutter(Ctx& c, vec3 from, float spread, int n, vec4 color, float size) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random() * kTau, r = Effects::random() * spread;
            c.fx.spawn({.look = {from + polar(a, r, Effects::random(-0.3f, 0.3f)), size * Effects::random(0.7f, 1.3f), color, Leaf, a, Effects::random(), 0},
                        .velocity = polar(a, 0.25f, Effects::random(-0.1f, 0.35f)),
                        .gravity = 0.9f, .drag = 1.6f, .life = Effects::random(2.2f, 3.6f), .spin = Effects::random(-4, 4),
                        .settle = true});
        }
    }

    static void chips(Ctx& c, vec3 from, vec2 toward, int n, vec4 color, float size) {
        for (int i = 0; i < n; ++i)
            c.fx.spawn({.look = {from, size * Effects::random(0.6f, 1.3f), color, Chip, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(toward * Effects::random(0.4f, 1.4f), Effects::random(0.6f, 2.0f)) +
                                    vec3(Effects::random(-0.6f, 0.6f), 0, Effects::random(-0.6f, 0.6f)),
                        .gravity = 6, .life = Effects::random(0.8f, 1.6f), .spin = Effects::random(-9, 9), .settle = true});
    }

    static vec4 foliage(Species s) {
        return s == Species::Pine ? vec4(0.045f, 0.075f, 0.050f, 1) : s == Species::Birch ? vec4(0.34f, 0.19f, 0.06f, 1) : vec4(0.13f, 0.10f, 0.07f, 1);
    }

    void tree(Ctx& c, const Entity& e, vec3 at) {
        Look l = lookOf(c.w, toVec(e.pos), e.seed);
        const auto tile = static_cast<size_t>(Map::idx(tileOf(e.pos)));
        const int alight = c.w.ground().fire[tile];
        if (e.burnt || (alight && alight < 6)) l.species = Species::Dead;     // the needles go first
        const float soot = e.burnt || alight ? 0.30f : 1.0f;
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const vec2 from = m ? m->from : vec2(0.707f);
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float s = l.size;
        const vec3 top = at + vec3(0, kStumpTop * s, 0);
        const float wind = hash01(e.seed + 9) * kTau;

        const float weakened = glm::clamp((static_cast<float>(e.fell) - 4) / (kFellStrokes - 5), 0.0f, 1.0f);
        vec2 tilt = l.lean - from * (0.1f * weakened * weakened);
        vec3 pivot = top;
        float length = l.tall, girth = s, crown = s, squash = 0;
        mat4 press(1);
        stump(c, at, l);

        if (!e.felled()) {
            tilt -= from * shudder(since, 0.085f);
        } else {
            const vec2 dir = toVec(e.fallDir), here = toVec(e.pos);
            const vec2 footAt = here + dir * 0.24f, tipAt = here + dir * (0.24f + kLie * l.tall);
            const vec3 foot = flat3(footAt, std::max(c.ground(footAt), 0.0f) + 0.14f * s);
            const vec3 rest = glm::normalize(flat3(tipAt, std::max(c.ground(tipAt), 0.0f) + 0.2f * s) - foot);
            // The rules swing it down; here it only shivers in its fibres, and rebounds once from the ground.
            const float flat = std::acos(glm::clamp(rest.y, -1.0f, 1.0f));
            const float after = e.landedAt ? (now(c) - static_cast<float>(e.landedAt)) / kTicksPerSecond : -1.0f;
            float angle = flat;
            if (after < 0) angle = std::min(flat, e.hinge.lean.toFloat() - e.hinge.swing.toFloat() * (1 - c.alpha) / kTicksPerSecond);
            else angle -= std::min(0.16f, 0.05f * e.hinge.swing.toFloat()) * std::exp(-5.0f * after) * std::abs(std::sin(after * 11));
            const float t = glm::clamp(angle / flat, 0.0f, 1.0f);
            tilt = glm::mix(tilt, vec2(0), smooth01(t * 6)) + dir * angle + vec2(-dir.y, dir.x) * (0.02f * std::sin(now(c) * 0.9f) * (1 - t));
            pivot = glm::mix(top, foot, smooth01((t - 0.45f) / 0.55f));
            const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Tree).amount, 0.0f, 1.0f);
            length = l.tall * (0.3f + 0.7f * left);
            crown = s * smooth01((left - 0.15f) / 0.75f);
            squash = after < 0 ? smooth01((t - 0.86f) / 0.14f) : 1.0f;
            const vec3 d = flat3(dir);
            press = mat4(glm::mat3(1) - 0.5f * squash * glm::outerProduct(d, d));
            if (Memory& mem = remember(e); after >= 0 && !mem.landed) {
                mem.landed = true;
                if (after < 1) crash(c, l, pivot, rest, dir, length);
            }
            billets(c, e, dir, left, s);
        }

        const mat4 lean = moved(pivot) * tipped(tilt);
        const mat4 trunk = lean * turned(l.yaw) * scaled({girth, length, girth});
        const Instance bole = instance(trunk, {1, 1, 1, 1}, {wind, 0, 1e6f, soot});
        const M bare = l.species == Species::Pine ? M::PineTrunk : l.species == Species::Birch ? M::BirchTrunk : M::DeadTrunk;
        c.out.add(bare, bole);
        if (l.species != Species::Dead && crown > 0.08f) {
            // The first blows clear the low boughs of a pine, which also lets the player see the axe bite.
            const float lop = l.species == Species::Pine ? 0.32f * smooth01(static_cast<float>(e.fell) / 4) : 0.0f;
            // A crown that hides somebody thins out. The eye looks along (-1,-1).
            const vec2 here = toVec(e.pos);
            const bool hides = !e.felled() && std::any_of(mine_.begin(), mine_.end(), [&](vec2 p) {
                const vec2 d = here - p;
                const float ahead = (d.x + d.y) * 0.7071f, aside = std::abs(d.x - d.y) * 0.7071f;
                return aside < 0.8f * s && ahead > 0.5f && ahead < 6.0f * l.tall;
            });
            const mat4 trim = moved({0, kPineTop * lop, 0}) * scaled({1 - lop * 0.6f, 1 - lop, 1 - lop * 0.6f});
            const mat4 leaves = moved(pivot) * tipped(tilt) * press * turned(l.yaw) * scaled({crown, length, crown}) * trim;
            c.out.add(l.species == Species::Pine ? M::PineCrown : M::BirchCrown, instance(leaves, {1, 1, 1, hides ? 0.3f : 1.0f}, {wind, 0, 1e6f, 1}));
        }

        if (e.fell > 0 && !e.felled()) {
            // A notch behind the trunk would be a secret, so it wraps round to where it can be seen.
            const float toCamera = glm::quarter_pi<float>();
            const float turn = std::remainder(std::atan2(from.x, from.y) - toCamera, kTau);
            const float yaw = toCamera + glm::clamp(turn, -1.2f, 1.2f);
            const float deep = static_cast<float>(e.fell) / (kFellStrokes - 1);
            c.out.add(M::Notch, instance(lean * moved({0, 0.14f * s, 0}) * turned(yaw) * scaled({s * (0.55f + 0.6f * deep), s * (0.4f + 1.1f * deep), s})));
        }

        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) {
                const vec3 bite = top + flat3(from * 0.18f, 0.14f);
                if (e.felled()) {
                    chips(c, flat3(toVec(e.log), c.ground(toVec(e.log)) + 0.3f), from, 4, {0.86f, 0.70f, 0.44f, 1}, 0.045f);
                } else {
                    chips(c, bite, from, 4, {0.90f, 0.75f, 0.48f, 1}, 0.045f);
                    flutter(c, at + vec3(0, 1.9f * l.tall, 0), 0.55f * s, l.species == Species::Dead ? 2 : 3 + e.fell / 3, foliage(l.species), 0.055f);
                }
            }
        }
        if (l.species == Species::Birch && !e.felled() && c.night < 0.5f && c.dt > 0 && Effects::random() < c.dt * 0.12f)
            flutter(c, at + vec3(0, 2.0f * l.tall, 0), 0.5f * s, 1, foliage(l.species), 0.05f);
    }

    static void crash(Ctx& c, const Look& l, vec3 foot, vec3 along, vec2 dir, float s) {
        const vec2 side(-dir.y, dir.x);
        for (int i = 0; i < 14; ++i) {
            const float d = Effects::random(0.3f, 3.0f) * s, q = (i & 1) ? 1.0f : -1.0f;
            vec3 p = foot + along * d + flat3(side * (q * Effects::random(0.1f, 0.55f)));
            p.y = std::max(c.ground({p.x, p.z}), 0.0f) + 0.1f;
            c.fx.spawn({.look = {p, Effects::random(0.07f, 0.16f), {0.68f, 0.57f, 0.40f, 0.42f}, Puff, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(side * (q * Effects::random(0.4f, 1.3f)), Effects::random(0.2f, 0.7f)),
                        .drag = 2.2f, .life = Effects::random(0.6f, 1.2f), .grow = 0.2f});
            flutter(c, p + vec3(0, 0.3f, 0), 0.3f, 1, foliage(l.species), 0.06f);
            if (i % 2 == 0) chips(c, p + vec3(0, 0.2f, 0), side * q, 1, {0.28f, 0.2f, 0.13f, 1}, 0.07f);
        }
    }

    // Lengths already cut off the fallen trunk, waiting to be carried home.
    static void billets(Ctx& c, const Entity& e, vec2 dir, float left, float s) {
        const int n = std::min(4, static_cast<int>((1 - left) * 5.5f));
        const vec2 side(-dir.y, dir.x), here = toVec(e.pos);
        for (int i = 0; i < n; ++i) {
            const auto h = static_cast<uint32_t>(i) * 13u + e.seed;
            const vec2 p = here + dir * (0.55f + 0.34f * static_cast<float>(i)) + side * ((i & 1 ? 0.46f : -0.42f) + 0.1f * hash01(h));
            const float yaw = std::atan2(dir.x, dir.y) + (hash01(h + 1) - 0.5f) * 1.6f;
            c.out.add(M::Log, instance(moved(flat3(p, std::max(c.ground(p), 0.0f) + 0.075f * s)) * turned(yaw) * scaled({0.7f * s, 0.7f * s, 0.34f})));
        }
    }

    void bush(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float size = 0.9f + 0.22f * hash01(e.seed), yaw = hash01(e.seed + 1) * kTau;
        const vec2 tilt = m ? m->from * -shudder(since, 0.16f) : vec2(0);
        const mat4 base = moved(at) * tipped(tilt) * turned(yaw) * scaled(vec3(size));
        const Instance params = instance(base, {1, 1, 1, 1}, {yaw, 0, 1e6f, 1});
        c.out.add(M::BushLeaves, params);
        float crop = !c.w.ripe(e.type) ? 0.0f : 4.0f * static_cast<float>(e.amount) / def(Type::BerryBush).amount;
        for (int i = 0; i < 4 && crop > 0; ++i, crop -= 1) {
            const float ripe = 0.82f + 0.18f * std::min(crop, 1.0f);
            c.out.add(M::BushBerries, instance(base * turned(static_cast<float>(i) * glm::half_pi<float>() + 0.3f * static_cast<float>(i & 1)) * scaled(vec3(ripe)),
                                               {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) flutter(c, at + vec3(0, 0.45f, 0), 0.35f, 3, {0.36f, 0.42f, 0.18f, 1}, 0.045f);
        }
    }

    void cattails(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f, left = static_cast<float>(e.amount) / static_cast<float>(def(e.type).amount);
        const vec3 foot(at.x, c.ground(vec2(at.x, at.z)), at.z);
        const int stands = left > 0.66f ? 3 : left > 0.33f ? 2 : left > 0.03f ? 1 : 0;      // dug up one after the other
        const float dead = c.w.ripe(e.type) ? 1.0f : 1.25f;
        for (int i = 0; i < stands; ++i) {
            const float a = hash01(e.seed + 5) * kTau + static_cast<float>(i) * 2.1f, yaw = hash01(e.seed + static_cast<uint32_t>(i)) * kTau;
            const vec3 p = foot + polar(a, i ? 0.42f : 0.08f, 0);
            const vec2 tilt = m && i == stands - 1 ? m->from * -shudder(since, 0.2f) : vec2(0);
            c.out.add(M::Cattail, instance(moved(p) * tipped(tilt) * turned(yaw) * scaled(vec3(0.85f + 0.3f * hash01(e.seed + 9 + static_cast<uint32_t>(i)))), {1, 1, 1, 1}, {yaw, 0, 1e6f, dead}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) splash(c, vec2(at.x, at.z) + m->from * 0.3f);
        }
    }

    void hazel(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f, size = 0.95f + 0.25f * hash01(e.seed), yaw = hash01(e.seed + 1) * kTau;
        const mat4 base = moved(at) * tipped(m ? m->from * -shudder(since, 0.1f) : vec2(0)) * turned(yaw) * scaled(vec3(size));
        const Season s = c.w.season();
        const vec4 tint = s == Season::Autumn ? vec4(1.35f, 1.0f, 0.6f, 1) : s == Season::Winter ? vec4(0.95f, 0.72f, 0.55f, 1) : vec4(1);
        c.out.add(M::HazelLeaves, instance(base, tint, {yaw, 0, 1e6f, 1}));
        if (e.amount > 0 && c.w.ripe(e.type)) {
            c.out.add(M::HazelNuts, instance(base, {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
            if (e.amount * 2 > def(e.type).amount) c.out.add(M::HazelNuts, instance(base * turned(1.3f), {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) flutter(c, at + vec3(0, 1.0f, 0), 0.4f, 3, {0.55f, 0.46f, 0.18f, 1}, 0.055f);
        }
    }

    static bool quarry(const Ctx& c, vec2 p) {
        for (int y = -4; y <= 4; ++y)
            for (int x = -4; x <= 4; ++x) {
                const Tile t{static_cast<int>(p.x) + x, static_cast<int>(p.y) + y};
                if (Map::inside(t) && !c.w.map().passableGround(t) && c.w.map().height(t) > 2_fx) return true;
            }
        return false;
    }

    void flint(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Flint).amount, 0.0f, 1.0f);
        const float jolt = shudder(since, 0.07f);
        auto shard = [&](int i, vec2 off, float size, float yaw, vec2 tilt) {
            // squared blocks where it fell from a cliff, round field stones on the plain; flint shows in the breaks
            const M mesh = i % 3 == 2 ? M::FlintC : quarry(c, vec2(at.x, at.z)) ? (i % 2 ? M::FlintB : M::BlockB) : M::FlintA;
            const vec2 p = vec2(at.x, at.z) + off;
            c.out.add(mesh, instance(moved(flat3(p, c.ground(p))) * tipped(tilt) * turned(yaw) * scaled(vec3(size))));
        };
        shard(0, {0, 0}, 0.42f + 0.38f * left, hash01(e.seed) * kTau, m ? m->from * -jolt : vec2(0));
        for (int i = 1; i < 6; ++i) {
            const auto h = e.seed + static_cast<uint32_t>(i) * 17u;
            const float a = static_cast<float>(i) * 1.26f + hash01(h) * 0.7f;
            const vec2 out(std::cos(a), std::sin(a));
            // Outer pieces are knocked off one by one and leave rubble behind.
            const float share = glm::clamp(left * 6 - static_cast<float>(5 - i), 0.0f, 1.0f);
            if (share > 0.05f)
                shard(i, out * 0.29f, (0.24f + 0.26f * hash01(h + 1)) * (0.45f + 0.55f * share), a, out * 0.28f);
            else
                shard(i, out * 0.4f, 0.1f, a, out * 0.5f);
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) {
                chips(c, at + flat3(m->from * 0.3f, 0.35f), m->from, 5, {0.62f, 0.63f, 0.62f, 1}, 0.045f);
                c.fx.spawn({.look = {at + flat3(m->from * 0.3f, 0.35f), 0.05f, {1.0f, 0.78f, 0.4f, 1}, Spark, 0, 0.5f, 0}, .life = 0.18f, .grow = 0.2f});
            }
        }
    }

    // --- fish ------------------------------------------------------------------------------------

    static void ripple(Ctx& c, vec2 p, float size, float life, float alpha) {
        c.fx.spawn({.look = {flat3(p, 0.012f), size, {0.50f, 0.58f, 0.60f, alpha * 0.6f}, Ripple, 0, Effects::random(), 1},
                    .life = life, .grow = size * 3.2f / life});
    }

    static void splash(Ctx& c, vec2 p) {
        ripple(c, p, 0.09f, 1.1f, 0.8f);
        ripple(c, p, 0.16f, 1.5f, 0.55f);
        for (int i = 0; i < 9; ++i) {
            const float a = Effects::random() * kTau;
            c.fx.spawn({.look = {flat3(p, 0.03f), Effects::random(0.022f, 0.045f), {0.86f, 0.90f, 0.84f, 0.95f}, Drop, 0, Effects::random(), 0},
                        .velocity = polar(a, Effects::random(0.2f, 0.7f), Effects::random(0.8f, 1.9f)), .gravity = 6, .life = 0.55f});
        }
    }

    void shoal(Ctx& c, const Entity& e, vec3 at) {
        Memory& m = remember(e);
        const vec2 mid(at.x, at.z);
        const float t = now(c) / kTicksPerSecond;
        const float since = (now(c) - m.hitAt) / kTicksPerSecond;
        const float fright = since < 2.0f ? smooth01(since / 0.18f) * (1 - smooth01((since - 0.7f) / 1.3f)) : 0;
        const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Shoal).amount, 0.0f, 1.0f);
        const int count = 5 + static_cast<int>(std::lround(left * 3));
        const float way = (e.seed & 1) ? 1.0f : -1.0f;

        auto fish = [&](vec3 p, float yaw, float pitch, float size) {
            c.out.add(M::Fish, instance(moved(p) * turned(yaw) * glm::rotate(mat4(1), pitch, vec3(1, 0, 0)) * scaled(vec3(size))));
        };
        for (int i = 0; i < count; ++i) {
            const auto h = e.seed + static_cast<uint32_t>(i) * 29u;
            const float pace = way * (0.45f + 0.35f * hash01(h));
            const float a = static_cast<float>(i) * kTau / static_cast<float>(count) + t * pace + 0.5f * std::sin(t * 0.7f + static_cast<float>(i));
            const float r = 0.26f + 0.5f * hash01(h + 1) + 0.06f * std::sin(t * 1.1f + static_cast<float>(i) * 2);
            const vec2 out(std::cos(a), std::sin(a)), swim = vec2(-out.y, out.x) * way;
            vec2 p = mid + out * (r + fright * (0.55f + 0.4f * hash01(h + 2)));
            const vec2 head = glm::normalize(glm::mix(swim, out * (since < 0.8f ? 1.0f : -1.0f) + swim * 0.2f, fright));
            for (int k = 0; k < 4 && c.ground(p) > -0.14f; ++k) p = glm::mix(p, mid, 0.35f);
            const float wiggle = 0.2f * std::sin(t * (7 + fright * 18) + static_cast<float>(i) * 1.7f);
            const float size = 1.25f + 0.45f * hash01(h + 4), yaw = std::atan2(head.x, head.y) + wiggle;
            // The backs all but break the surface; a smudge of shade around each carries the shape to the eye.
            fish(flat3(p, -0.042f - 0.022f * hash01(h + 3)), yaw, 0, size);
            const vec2 nose(std::sin(yaw), std::cos(yaw));
            // nose to tail: offset along the fish, half width, darkness
            for (const vec3 q : {vec3(0.11f, 0.06f, 0.6f), vec3(0.03f, 0.08f, 0.6f), vec3(-0.06f, 0.062f, 0.55f), vec3(-0.13f, 0.038f, 0.6f),
                                 vec3(-0.2f, 0.058f, 0.4f)})
                c.out.particles.push_back({flat3(p + nose * (q.x * size), 0.008f), q.y * size, {0.03f, 0.08f, 0.1f, q.z * 0.75f}, Puff, 0, hash01(h), 1});
        }

        if (c.dt > 0 && Effects::random() < c.dt * 0.35f)
            ripple(c, mid + vec2(Effects::random(-0.45f, 0.45f), Effects::random(-0.45f, 0.45f)), 0.05f, 1.6f, 0.5f);

        // Now and then one of them clears the water.
        const float period = 11 + 9 * hash01(e.seed + 7);
        const float clock = t + hash01(e.seed + 8) * period;
        const int turn = static_cast<int>(clock / period);
        const float u = (clock - static_cast<float>(turn) * period) / 0.85f;
        if (fright > 0 || u > 1.25f) return;
        const float a = hash01(e.seed + static_cast<uint32_t>(turn) * 41u) * kTau;
        const vec2 dir(std::cos(a), std::sin(a)), from = mid - dir * 0.35f, to = mid + dir * 0.35f;
        const int stage = turn * 2 + (u >= 1 ? 1 : 0);
        if (c.dt > 0 && m.leap != stage && (u < 0.25f || u >= 1)) {
            m.leap = stage;
            splash(c, u >= 1 ? to : from);
        }
        if (u < 1)
            fish(flat3(glm::mix(from, to, u), -0.08f + 2.4f * u * (1 - u)), std::atan2(dir.x, dir.y), -std::atan(2.4f * (1 - 2 * u) / 0.7f), 1.25f);
    }

    // --- ground cover ----------------------------------------------------------------------------

    void scatter(const Ctx& c) {
        constexpr int N = Map::N;
        const Map& map = c.w.map();
        first_.assign(static_cast<size_t>(N) * N + 1, 0);
        shore_.assign(static_cast<size_t>(N) * N, 0);
        std::vector<std::pair<int, Tuft>> all;
        uint32_t seed = 9001;
        auto r = [&] { return hash01(seed++); };
        auto add = [&](int tile, vec2 p, M mesh, float size) {
            const float yaw = r() * kTau;
            all.push_back({tile, {flat3(p, c.ground(p)), yaw, size, r(), mesh}});
        };
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                const int tile = Map::idx({x, y});
                seed = 9001u + static_cast<uint32_t>(tile) * 61u;
                const vec2 corner(x, y), mid = corner + 0.5f;
                const float h = c.ground(mid);
                const float slope = std::abs(c.ground(mid + vec2(0.5f, 0)) - c.ground(mid - vec2(0.5f, 0))) +
                                    std::abs(c.ground(mid + vec2(0, 0.5f)) - c.ground(mid - vec2(0, 0.5f)));
                auto anywhere = [&] { const float px = r(); return corner + vec2(px, r()); };
                auto near = [&](vec2 p, float d) { const float dx = r() - 0.5f; return p + vec2(dx, r() - 0.5f) * d; };
                const float forest = static_cast<float>(map.forest[static_cast<size_t>(tile)]) / 255;
                if (h < 0.12f) {
                    if (h > -0.28f) {
                        shore_[static_cast<size_t>(tile)] = 1;
                        if (noise(mid * 0.32f, 3) > 0.52f)
                            for (int i = 0; i < 2; ++i)
                                if (const vec2 p = anywhere(); c.ground(p) > -0.3f) add(tile, p, M::Reeds, 0.8f + 0.5f * r());
                        if (r() < 0.18f) add(tile, anywhere(), M::Pebbles, 0.7f + 0.6f * r());
                    }
                    continue;
                }
                // Broken rock: great blocks where the cliff stands, rubble under it, a lone boulder on the plain.
                const bool crag = !map.passableGround({x, y});
                bool under = false;
                for (int j = -2; j <= 0 && !crag; ++j)
                    for (int i = -2; i <= 0; ++i) under |= Map::inside({x + i, y + j}) && !map.passableGround({x + i, y + j}) && map.height(Tile{x + i, y + j}).toFloat() > h + 0.7f;
                if (crag && slope > 0.9f) {
                    if (r() < 0.34f) {  // still lying in its bed, square to the cliff
                        const float size = 0.7f + 0.8f * r();
                        add(tile, anywhere(), r() < 0.5f ? M::BlockA : M::BlockB, size);
                        all.back().second.yaw = glm::quarter_pi<float>() + (r() - 0.5f) * 0.35f + (r() < 0.5f ? glm::half_pi<float>() : 0.0f);
                        all.back().second.pos.y -= 0.28f * size;
                    }
                } else if (crag && r() < 0.10f) add(tile, anywhere(), M::BoulderA, 0.6f + 0.8f * r());
                if (under)
                    for (int i = 0; i < 3; ++i)
                        if (r() < 0.55f) add(tile, anywhere(), r() < 0.6f ? M::BlockA : M::BoulderA, 0.10f + 0.20f * r() * r());
                if (!crag && !under && r() < 0.018f) add(tile, anywhere(), M::BoulderA, 0.14f + 0.22f * r());
                if (slope > 0.45f || h > 3.4f) {
                    if (r() < 0.22f) add(tile, anywhere(), M::Pebbles, 0.9f + 1.1f * r());
                    continue;
                }
                const float meadow = noise(mid * 0.17f, 1) + 0.35f * noise(mid * 0.6f, 2) - 0.17f;
                const int tufts = meadow > 0.62f ? 3 : meadow > 0.42f ? 2 : r() < 0.45f ? 1 : 0;
                const vec2 clump = anywhere();
                const M grass = noise(mid * 0.09f, 4) > 0.55f ? M::GrassB : M::GrassA;
                for (int i = 0; i < tufts; ++i)
                    add(tile, i == 0 ? clump : near(clump, 0.7f), r() < 0.8f ? grass : M::GrassA, (0.75f + 0.55f * r()) * (1 - 0.35f * forest));
                if (forest > 0.25f && r() < forest * 0.6f) add(tile, anywhere(), M::Fern, 0.7f + 0.6f * r());
                if (const float bloom = noise(mid * 0.23f, 5); bloom > 0.74f && forest < 0.4f) {
                    const M flower = noise(mid * 0.07f, 6) > 0.5f ? M::FlowerRed : M::FlowerWhite;
                    for (int i = 0; i < (bloom > 0.82f ? 2 : 1); ++i) add(tile, anywhere(), flower, 0.8f + 0.4f * r());
                }
                if (r() < 0.05f) add(tile, anywhere(), M::Pebbles, 0.6f + 0.6f * r());
                if (r() < 0.003f) add(tile, anywhere(), M::Bones, 0.9f + 0.4f * r());
            }
        for (const Entity& e : c.w.entities()) {
            if (e.type != Type::Tree || hash01(e.seed + 21) > 0.12f) continue;
            const vec2 p = toVec(e.pos) + vec2(0.42f, 0.3f + 0.3f * hash01(e.seed + 22));
            const Tile t{static_cast<int>(p.x), static_cast<int>(p.y)};
            if (!Map::inside(t) || c.ground(p) < 0.12f) continue;
            seed = e.seed;
            add(Map::idx(t), p, M::Mushroom, 0.9f + 0.6f * r());
        }
        std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        cover_.reserve(all.size());
        for (const auto& [tile, tuft] : all) {
            ++first_[static_cast<size_t>(tile) + 1];
            cover_.push_back(tuft);
        }
        for (size_t i = 1; i < first_.size(); ++i) first_[i] += first_[i - 1];
    }

    void drawCover(Ctx& c) {
        vec2 lo(1e9f), hi(-1e9f);
        for (const vec2 px : {vec2(0, 0), vec2(c.cam.screen.x, 0), vec2(0, c.cam.screen.y), c.cam.screen})
            for (const float y : {-0.5f, 11.0f}) {
                const vec3 p = c.cam.atHeight(px, y);
                lo = glm::min(lo, vec2(p.x, p.z));
                hi = glm::max(hi, vec2(p.x, p.z));
            }
        const int x0 = std::max(static_cast<int>(lo.x) - 1, 0), x1 = std::min(static_cast<int>(hi.x) + 1, Map::N - 1);
        const int y0 = std::max(static_cast<int>(lo.y) - 1, 0), y1 = std::min(static_cast<int>(hi.y) + 1, Map::N - 1);
        // Zoomed far out the small things cannot be seen anyway, so most of them are left out.
        const float keep = std::min(1.0f, std::pow(19 / c.cam.height, 2.0f));
        const bool winter = c.snow > 0.4f, fireflies = c.night > 0.5f && c.snow < 0.3f;
        const float bright = 1 + 0.35f * c.snow;

        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const Tile t{x, y};
                const auto tile = static_cast<size_t>(Map::idx(t));
                const bool glow = fireflies && shore_[tile] && hash01(static_cast<uint32_t>(tile) * 5u + 1) < 0.12f;
                if (first_[tile] == first_[tile + 1] && !glow) continue;
                const vec2 mid(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                if (!c.onScreen(flat3(mid, c.ground(mid)), 1.6f) || !(c.view.revealAll || c.w.explored(c.view.player, t))) continue;
                if (glow) firefly(c, mid, static_cast<uint32_t>(tile));
                if (c.w.ground().worn[tile] > 40 * 256 || c.w.ground().ash[tile] > kAshes / 3 || c.w.occupantOf(t)) continue;
                for (uint32_t i = first_[tile]; i < first_[tile + 1]; ++i) {
                    const Tuft& f = cover_[i];
                    if (f.rank > keep) continue;
                    float size = f.size;
                    if (winter) {
                        if (f.mesh == M::FlowerWhite || f.mesh == M::FlowerRed || f.mesh == M::Mushroom) continue;
                        if (f.mesh == M::GrassA || f.mesh == M::GrassB || f.mesh == M::Fern) {
                            if (f.rank < 0.6f * keep) continue;
                            size *= 0.75f;
                        }
                    }
                    c.out.add(f.mesh, instance(place(f.pos, f.yaw, size), {1, 1, 1, 1}, {f.rank * kTau, 0, 1e6f, bright}));
                }
            }
    }

    static void firefly(Ctx& c, vec2 mid, uint32_t seed) {
        const float a = hash01(seed) * kTau, t = c.time;
        const vec2 p = mid + vec2(std::sin(t * 0.43f + a) + 0.4f * std::sin(t * 1.3f + a * 3), std::cos(t * 0.37f + a * 2)) * 0.45f;
        const float blink = smooth01(std::sin(t * 1.7f + a * 5) * 2);
        if (blink <= 0) return;
        const vec3 at = flat3(p, std::max(c.ground(p), 0.0f) + 0.45f + 0.2f * std::sin(t * 0.9f + a));
        c.out.particles.push_back({at, 0.028f, {0.75f, 0.85f, 0.3f, blink}, Spark, 0, hash01(seed + 2), 0});
    }
};
}  // namespace
std::unique_ptr<Part> makeNature() { return std::make_unique<Nature>(); }
}  // namespace game
