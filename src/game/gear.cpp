// What people carry and what they leave behind: tools with the marks of making still on them, a cairn, a grave, a carcass picked clean.
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "game/carving.h"
#include "game/models.h"

namespace game {
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();
float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }

void binding(MeshBuilder& b, float from, float to, float r, uint32_t color) {     // sinew wound round a haft
    b.of(Matter::Cord).color(color);
    const int turns = std::max(2, static_cast<int>((to - from) / 0.011f));
    for (int i = 0; i < turns; ++i) {
        const float y = glm::mix(from, to, (static_cast<float>(i) + 0.5f) / static_cast<float>(turns)), h = (to - from) / static_cast<float>(turns) * 0.46f;
        b.tube({{0, y - h, 0}, {0, y, 0}, {0, y + h, 0}}, {r, r * 1.14f, r}, 8);
    }
}

void axe(MeshBuilder& b) {      // a crooked haft and a knapped wedge lashed across it, edge towards +Z
    b.of(Matter::Wood).color(0x86694a).bough({{0.006f, -0.115f, 0.004f}, {0, -0.07f, 0}, {0.008f, 0.12f, -0.010f}, {-0.002f, 0.3f, 0.006f}, {0, 0.40f, 0}, {0, 0.475f, -0.006f}}, {0.025f, 0.018f, 0.018f, 0.020f, 0.029f, 0.019f}, 8, 3);
    biface(b, {{0, 0.396f, -0.078f}, {0, 0.396f, -0.02f}, {0, 0.394f, 0.05f}, {0, 0.389f, 0.112f}, {0, 0.386f, 0.150f}}, {0, 1, 0}, {0.020f, 0.036f, 0.044f, 0.050f, 0.030f}, 0.026f, 3);
    b.of(Matter::Hide).color(0x5c4230);
    for (float s : {-1.0f, 1.0f}) b.tube({{-0.030f, 0.350f, -0.034f * s}, {0.036f, 0.395f, 0}, {0.030f, 0.445f, 0.034f * s}, {-0.036f, 0.400f, 0.0f}, {-0.030f, 0.350f, -0.034f * s}}, {0.009f, 0.009f, 0.009f, 0.009f, 0.009f}, 6);
    binding(b, 0.315f, 0.360f, 0.026f, 0xa48a66);
    binding(b, -0.055f, 0.045f, 0.019f, 0x4f3a2b);
}

void spear(MeshBuilder& b) {    // a peeled shaft, a long leaf of flint, sinew, hide at the grip and feathers under the point
    b.of(Matter::Wood).color(0x82684c).bough({{0.004f, -0.56f, 0}, {-0.004f, -0.36f, 0.003f}, {0.005f, -0.1f, -0.002f}, {-0.003f, 0.2f, 0.003f}, {0.002f, 0.42f, 0}, {0, 0.62f, 0}}, {0.0105f, 0.0135f, 0.0150f, 0.0145f, 0.0135f, 0.0120f}, 8, 2);
    biface(b, {{0, 0.598f, 0}, {0, 0.650f, 0}, {0, 0.710f, 0}, {0, 0.768f, 0}, {0, 0.822f, 0}}, {1, 0, 0}, {0.013f, 0.031f, 0.037f, 0.026f, 0.001f}, 0.0115f, 8);
    binding(b, 0.560f, 0.632f, 0.0150f, 0xb59c76);
    binding(b, -0.075f, 0.075f, 0.0155f, 0x4a3628);
    b.of(Matter::Plain).color(0xa84222).tube({{0, 0.535f, 0}, {0, 0.552f, 0}}, {0.0165f, 0.0165f}, 8);
    for (int i = 0; i < 3; ++i) {
        const float k = static_cast<float>(i), side = i == 1 ? -1.0f : 1.0f;
        const vec3 root(0.012f * side, 0.545f - 0.012f * k, 0.006f * (k - 1)), tip = root + vec3(side * (0.030f + 0.012f * k), -0.115f - 0.020f * k, 0.022f * (k - 1));
        b.color(i == 1 ? 0xa84222 : 0xb3a68c).leaf(root, glm::mix(root, tip, 0.66f), 0.016f);
        b.color(0x2a2422).leaf(glm::mix(root, tip, 0.55f), tip, 0.014f);
    }
}

void pick(MeshBuilder& b) {     // a shed antler: the beam is the haft, the brow tine does the work, everything else is broken off
    b.of(Matter::Bone).color(0xa08b6c).bough({{0.010f, -0.13f, -0.034f}, {0.004f, -0.05f, -0.012f}, {0, 0.08f, 0}, {-0.004f, 0.21f, -0.006f}, {0, 0.32f, -0.018f}, {0, 0.392f, -0.044f}}, {0.013f, 0.016f, 0.017f, 0.019f, 0.022f, 0.027f}, 9, 3);
    b.color(0x8a765a).tube({{0, 0.386f, -0.044f}, {0, 0.402f, -0.049f}, {0, 0.414f, -0.053f}}, {0.029f, 0.036f, 0.024f}, 9);     // the burr
    b.color(0xb09c7c).bough({{0, 0.345f, -0.022f}, {0.004f, 0.372f, 0.050f}, {0.006f, 0.376f, 0.118f}, {0.003f, 0.352f, 0.176f}, {0, 0.318f, 0.214f}}, {0.021f, 0.019f, 0.016f, 0.011f, 0.003f}, 8, 2);
    b.color(0x93805f).bough({{0, 0.200f, 0.006f}, {0.018f, 0.212f, 0.030f}}, {0.013f, 0.009f}, 7, 1);      // the stump of the second one
    binding(b, -0.045f, 0.045f, 0.019f, 0x4f3a2b);
}

void diggingStick(MeshBuilder& b) {     // hard wood, the point charred in the fire
    b.of(Matter::Wood).color(0x7d6145).bough({{0.004f, -0.40f, 0.004f}, {-0.006f, -0.20f, 0}, {0.006f, 0.05f, -0.005f}, {-0.003f, 0.30f, 0.003f}, {0, 0.50f, 0}}, {0.015f, 0.018f, 0.020f, 0.019f, 0.017f}, 8, 2);
    b.color(0x2f2620).bough({{0, 0.50f, 0}, {0, 0.57f, 0.004f}, {0, 0.62f, 0.008f}}, {0.017f, 0.013f, 0.004f}, 8, 1);
}

void staff(MeshBuilder& b) {    // driftwood, polished by one hand for thirty years. An antler on top, and under it feathers, teeth and a rag of red hide
    b.of(Matter::Wood).color(0x8d7354).bough({{0.010f, -0.52f, 0.004f}, {-0.012f, -0.36f, 0}, {0.010f, -0.17f, 0.007f}, {-0.004f, 0, 0}, {-0.013f, 0.16f, -0.006f}, {0.012f, 0.30f, 0.004f}, {0, 0.40f, 0}},
                                             {0.0125f, 0.0160f, 0.0195f, 0.0170f, 0.0215f, 0.0185f, 0.0225f}, 9, 3);
    b.blob({0.010f, 0.115f, 0.010f}, {0.021f, 0.024f, 0.017f}, 0, 6, 9);        // where a branch was
    b.of(Matter::Bone).color(0xcdbb95);
    b.bough({{0, 0.365f, 0}, {0.030f, 0.440f, 0.004f}, {0.088f, 0.500f, 0.010f}, {0.108f, 0.570f, 0.004f}, {0.082f, 0.640f, -0.004f}}, {0.0175f, 0.0165f, 0.0140f, 0.0105f, 0.0020f}, 8, 3);
    b.bough({{0, 0.365f, 0}, {-0.036f, 0.430f, -0.004f}, {-0.082f, 0.470f, -0.008f}, {-0.100f, 0.530f, 0}, {-0.086f, 0.585f, 0.006f}}, {0.0170f, 0.0155f, 0.0130f, 0.0090f, 0.0020f}, 8, 3);
    b.bough({{0.068f, 0.482f, 0.008f}, {0.056f, 0.530f, 0.014f}, {0.030f, 0.565f, 0.016f}}, {0.0110f, 0.0085f, 0.0015f}, 7, 2);
    b.bough({{0.100f, 0.530f, 0.008f}, {0.140f, 0.556f, 0.006f}, {0.158f, 0.598f, 0}}, {0.0095f, 0.0070f, 0.0015f}, 7, 2);
    b.bough({{-0.064f, 0.456f, -0.006f}, {-0.110f, 0.452f, -0.004f}, {-0.142f, 0.478f, 0}}, {0.0095f, 0.0075f, 0.0015f}, 7, 2);
    binding(b, 0.335f, 0.405f, 0.0235f, 0xb59c76);
    binding(b, -0.065f, 0.065f, 0.0190f, 0x4a3628);
    b.of(Matter::Plain).color(0xa84222).tube({{0, 0.312f, 0}, {0, 0.334f, 0}}, {0.0245f, 0.0250f}, 9);
    b.leaf({0.018f, 0.322f, 0.012f}, {0.046f, 0.185f, 0.026f}, 0.021f);
    b.leaf({0.012f, 0.318f, 0.018f}, {0.012f, 0.150f, 0.040f}, 0.018f);
    for (int i = 0; i < 4; ++i) {                       // feathers and teeth, each on its own thread
        const float a = 2.1f + 1.15f * static_cast<float>(i), long_ = 0.055f + 0.030f * hash01(static_cast<uint32_t>(i) + 40);
        const vec3 root = polar(a, 0.024f, 0.322f), knot = root + polar(a, 0.016f, -long_);
        b.of(Matter::Cord).color(0x5c4632).tube({root, knot}, {0.0026f, 0.0026f}, 4);
        if (i & 1) longBone(b, knot, knot + vec3(0, -0.036f, 0), 0.0062f, 0xd9c9a4);
        else {
            const vec3 tip = knot + polar(a, 0.022f, -0.125f);
            b.of(Matter::Plain).color(0xd8d0bd).leaf(knot, glm::mix(knot, tip, 0.66f), 0.0165f);
            b.color(0x2a2422).leaf(glm::mix(knot, tip, 0.55f), tip, 0.0145f);
        }
    }
}

void basket(MeshBuilder& b) {   // coiled of grass, sewn with bast; a hoop to carry it by
    constexpr vec2 side[] = {{0.040f, -0.250f}, {0.078f, -0.244f}, {0.099f, -0.226f}, {0.111f, -0.204f}, {0.119f, -0.181f}, {0.124f, -0.158f}, {0.128f, -0.135f}, {0.131f, -0.113f}, {0.133f, -0.092f}};
    for (size_t k = 0; k < std::size(side); ++k) {
        std::vector<vec3> coil;
        for (int i = 0; i <= 18; ++i) coil.push_back(polar(kTau * static_cast<float>(i) / 18, side[k].x + jitter(static_cast<uint32_t>(k * 20) + static_cast<uint32_t>(i % 18), 0.0018f), side[k].y));
        b.of(Matter::Cord).color(k == 4 || k == 6 ? 0x6b3a26 : k % 2 ? 0x9a7c4c : 0x8a6d40).tube(coil, std::vector<float>(coil.size(), 0.0135f), 5);
    }
    b.of(Matter::Plain).color(0x2e2016).blob({0, -0.165f, 0}, {0.112f, 0.075f, 0.112f}, 0, 6, 14);
    b.of(Matter::Bark).color(0x6e553c).bough({{-0.130f, -0.115f, 0}, {-0.105f, -0.03f, 0}, {0, 0.010f, 0}, {0.105f, -0.03f, 0}, {0.130f, -0.115f, 0}}, {0.011f, 0.012f, 0.013f, 0.012f, 0.011f}, 6, 3);
    b.of(Matter::Berry);
    for (int i = 0; i < 26; ++i) {
        const float a = static_cast<float>(i) * 2.4f, r = 0.021f * std::sqrt(static_cast<float>(i));
        b.color(i % 3 ? 0x8e2430 : 0x5d2440).blob({std::cos(a) * r, -0.090f - r * 0.12f + jitter(static_cast<uint32_t>(i), 0.006f), std::sin(a) * r}, vec3(0.0185f), 0, 4, 7);
    }
}

void fish(MeshBuilder& b) {     // hung by the mouth: silver belly, dark back, forked tail
    b.transform(glm::scale(mat4(1), vec3(0.62f, 1, 1)));
    b.of(Matter::Berry).color(0x9aa096).bough({{0, 0, 0}, {0, 0.035f, 0}, {0, 0.115f, 0}, {0, 0.205f, 0}, {0, 0.265f, 0}}, {0.014f, 0.040f, 0.057f, 0.026f, 0.011f}, 11, 3);
    b.color(0x465046).bough({{0, 0.02f, -0.018f}, {0, 0.075f, -0.036f}, {0, 0.14f, -0.036f}, {0, 0.235f, -0.010f}}, {0.014f, 0.027f, 0.026f, 0.006f}, 8, 2);
    b.transform(mat4(1)).of(Matter::Leaf).color(0x6a6c5e);
    for (float s : {-1.0f, 1.0f}) b.leaflet({0, 0.252f, 0}, {0, 0.340f, 0.060f * s}, {0.006f, 0.010f, 0.018f * s});
    b.leaflet({0, 0.100f, -0.048f}, {0, 0.165f, -0.108f}, {0.004f, 0.018f, 0.010f});
    b.leaflet({0, 0.170f, 0.030f}, {0, 0.215f, 0.066f}, {0.004f, 0.012f, -0.008f});
    for (float s : {-1.0f, 1.0f}) {
        b.of(Matter::Berry).color(0xd8caa0).blob({0.0215f * s, 0.032f, 0.006f}, {0.004f, 0.010f, 0.010f}, 0, 4, 8);
        b.color(0x120d0a).blob({0.0245f * s, 0.032f, 0.007f}, {0.003f, 0.0055f, 0.0055f}, 0, 4, 7);
    }
}

void haunch(MeshBuilder& b) {   // long and dark, with a seam of fat and the hide left on at the shank
    b.of(Matter::Flesh).color(0x54291f).bough({{0, 0.0f, 0}, {0.004f, 0.07f, 0.004f}, {0.012f, 0.15f, 0.008f}, {0.008f, 0.23f, 0}, {0, 0.285f, -0.01f}}, {0.026f, 0.046f, 0.074f, 0.062f, 0.016f}, 11, 3);
    b.color(0x8f7460).bough({{0.02f, 0.05f, 0.036f}, {0.036f, 0.15f, 0.056f}, {0.026f, 0.245f, 0.034f}}, {0.006f, 0.017f, 0.006f}, 7, 3);
    b.of(Matter::Pelt).color(0x6b523a).bough({{0, -0.035f, 0}, {0, 0.02f, 0}, {0.003f, 0.065f, 0.003f}}, {0.026f, 0.033f, 0.043f}, 9, 2);
    longBone(b, {0, 0.03f, 0}, {0, -0.095f, 0}, 0.020f);
}

void logBundle(MeshBuilder& b) {
    const vec3 ends[] = {{0, -0.058f, 0.030f}, {0.010f, 0.050f, 0.040f}, {-0.012f, -0.012f, -0.066f}, {0.015f, 0.092f, -0.048f}, {0.0f, -0.108f, -0.046f}};
    for (size_t i = 0; i < std::size(ends); ++i) {
        const auto h = static_cast<uint32_t>(i);
        billet(b, ends[i] + vec3(-0.27f - 0.05f * hash01(h), 0.006f, 0.008f), ends[i] + vec3(0.25f + 0.06f * hash01(h + 5), -0.006f, -0.008f), 0.046f + 0.010f * hash01(h + 9), 0.043f + 0.010f * hash01(h + 13), 9, i % 2 ? 0x8a7560 : 0x6b5846);
    }
    for (float x : {-0.105f, 0.105f}) cord(b, {{x, -0.165f, -0.02f}, {x, -0.11f, 0.055f}, {x, 0.0f, 0.095f}, {x, 0.10f, 0.075f}, {x, 0.150f, -0.02f}, {x, 0.11f, -0.105f}, {x, 0.0f, -0.120f}, {x, -0.12f, -0.105f}, {x, -0.165f, -0.02f}}, 0.009f, 0x5c4632);
}

void strap(MeshBuilder& b) { cord(b, {{0, 0, 0}, {0.004f, 0.35f, 0}, {-0.004f, 0.70f, 0}, {0, 1, 0}}, 0.0095f); }

void torch(MeshBuilder& b) {    // birch bark and fat, wound round a stick
    b.of(Matter::Wood).color(0x7a6048).bough({{0, -0.16f, 0}, {0.008f, 0.08f, 0}, {0, 0.26f, 0}}, {0.012f, 0.016f, 0.021f}, 8, 3);
    b.of(Matter::Bark).color(0x342a24).bough({{0, 0.225f, 0}, {0, 0.262f, 0}, {0.002f, 0.310f, 0}, {0, 0.350f, 0}}, {0.026f, 0.037f, 0.036f, 0.018f}, 9, 2);
    b.of(Matter::Cord).color(0x8a7048).tube({{0, 0.236f, 0}, {0, 0.246f, 0}}, {0.033f, 0.034f}, 9);
    b.tube({{0, 0.288f, 0}, {0, 0.297f, 0}}, {0.041f, 0.041f}, 9);
}

void flute(MeshBuilder& b) {    // the wing bone of a vulture
    b.of(Matter::Bone).color(0xcfc0a0).bough({{0, -0.14f, 0}, {0.004f, -0.05f, 0}, {0.005f, 0.05f, 0}, {0, 0.14f, 0}}, {0.0145f, 0.0110f, 0.0105f, 0.0135f}, 9, 3);
    b.of(Matter::Plain).color(0x2a2018);
    for (int i = 0; i < 5; ++i) b.blob({0.004f, -0.09f + 0.036f * static_cast<float>(i), 0.0095f}, {0.0042f, 0.0052f, 0.0035f}, 0, 4, 7);
}

void strand(MeshBuilder& b) {   // beads of ivory, shell and the teeth of foxes
    std::vector<vec3> line;
    for (int i = 0; i <= 24; ++i) { const float a = kTau * static_cast<float>(i) / 24; line.push_back({std::sin(a) * 0.075f, -0.14f + std::cos(a) * 0.14f, 0}); }
    b.of(Matter::Cord).color(0x3a2a1e).tube(line, std::vector<float>(line.size(), 0.0035f), 4);
    for (int i = 0; i < 24; ++i) {
        const float a = kTau * static_cast<float>(i) / 24;
        const vec3 p(std::sin(a) * 0.075f, -0.14f + std::cos(a) * 0.14f, 0), way(std::cos(a) * 0.075f, -std::sin(a) * 0.14f, 0), d = glm::normalize(way) * 0.0085f;
        if (i % 4 == 2) b.of(Matter::Plain).color(0xa8432a).blob(p, vec3(0.0115f), 0, 4, 7);
        else b.of(Matter::Bone).color(i % 2 ? 0xe6dabc : 0xd2c29e).tube({p - d, p, p + d}, {0.010f, 0.0145f, 0.010f}, 7);
    }
    for (float s : {-1.0f, 0.0f, 1.0f}) b.of(Matter::Bone).color(0xe2d6b8).bough({{0.026f * s, -0.275f + 0.008f * std::abs(s), 0}, {0.030f * s, -0.305f, 0.004f}, {0.034f * s, -0.342f + 0.012f * std::abs(s), 0.010f}}, {0.009f, 0.0095f, 0.002f}, 6, 2);
}

void pelts(MeshBuilder& b) {    // three skins rolled up, hair in, and tied
    b.of(Matter::Pelt);
    for (const auto& [y, z, r, rgb] : {std::tuple{-0.030f, -0.020f, 0.078f, 0x6b4a30}, std::tuple{0.012f, 0.052f, 0.064f, 0x9a8468}, std::tuple{0.070f, -0.005f, 0.062f, 0x57483b}}) {
        b.color(static_cast<uint32_t>(rgb)).bough({{-0.215f, y, z}, {-0.09f, y + 0.008f, z}, {0.09f, y + 0.004f, z}, {0.215f, y - 0.006f, z}}, {r * 0.94f, r * 1.03f, r * 1.03f, r * 0.92f}, 11, 2);
        for (float s : {-1.0f, 1.0f})       // the roll, seen from its end
            for (int k = 0; k < 3; ++k) b.of(Matter::Hide).color(k % 2 ? 0x57422f : 0xa58c6a).tube({{0.214f * s, y, z}, {(0.218f + 0.002f * static_cast<float>(k)) * s, y, z}}, {r * (0.88f - 0.28f * static_cast<float>(k)), r * (0.86f - 0.28f * static_cast<float>(k))}, 10);
        b.of(Matter::Pelt);
    }
    for (const float x : {-0.10f, 0.10f}) cord(b, {{x, -0.112f, -0.02f}, {x, -0.03f, -0.104f}, {x, 0.072f, -0.072f}, {x, 0.137f, 0.0f}, {x, 0.075f, 0.096f}, {x, -0.02f, 0.120f}, {x, -0.09f, 0.062f}, {x, -0.112f, -0.02f}}, 0.0085f, 0x8a7048);
}

// --- what is left behind -------------------------------------------------------------------------

void slab(MeshBuilder& b, vec3 at, vec3 half, float yaw, float back, uint32_t seed, int hand) {      // set on edge, and somebody's hand on it
    const Stone s{at, half, yaw, -back, half.z * 0.18f, 12, 0, half.z * 0.10f, 0x9a9081, seed};
    const Rock rock(s);
    const vec3 reach(glm::length(half) * 1.1f + 0.03f), look = glm::normalize(vec3(std::sin(yaw), 0, std::cos(yaw)));
    b.of(Matter::Rock).color(s.color);
    carve(b, rock, at - reach, at + reach, glm::length(half) * 0.095f);
    painted(b, against(facing(at + look * (half.z + 0.25f), look), -look, rock), {0, half.y * 0.18f}, half.x * 1.45f, hand, 0.08f, 0.007f);
}

void cairn(MeshBuilder& b) {    // stones carried from the river, one by everyone who passed
    uint32_t h = 7;
    for (const auto& [ring, n, r, y, size] : {std::tuple{0, 10, 0.270f, 0.055f, 0.105f}, std::tuple{1, 7, 0.150f, 0.075f, 0.110f}, std::tuple{2, 8, 0.195f, 0.165f, 0.092f}, std::tuple{3, 6, 0.125f, 0.255f, 0.086f}, std::tuple{4, 4, 0.070f, 0.335f, 0.078f}, std::tuple{5, 3, 0.045f, 0.405f, 0.062f}})
        for (int k = 0; k < n; ++k, h += 7) {
            const float a = kTau * (static_cast<float>(k) + 0.4f * hash01(h)) / static_cast<float>(n) + 0.7f * static_cast<float>(ring);
            const vec3 half = vec3(1.28f, 0.66f, 1.0f) * size * (0.82f + 0.36f * hash01(h + 1));
            const vec3 at = polar(a, r * (1 + jitter(h + 2, 0.08f)), y + jitter(h + 3, 0.012f));
            constexpr uint32_t tones[] = {0x8a8276, 0x9b9181, 0x746d64, 0xa3937d};
            stone(b, {at, half, -a + kPi / 2 + jitter(h + 4, 0.3f), jitter(h + 5, 0.16f), half.y * 0.30f, 9, 0, half.y * 0.10f, tones[h % 4], h}, glm::length(half) * 0.20f);
        }
    rubble(b, {0.005f, 0.475f, 0.0f}, {0.052f, 0.040f, 0.046f}, 402);
    rubble(b, {0.012f, 0.535f, -0.004f}, {0.036f, 0.030f, 0.034f}, 403, 0xb0a48e);
    slab(b, {0.225f, 0.165f, 0.225f}, {0.150f, 0.205f, 0.040f}, kPi / 4, 0.20f, 13, engine::GlHand);
}

void heap(MeshBuilder& b, vec3 at, vec3 half, uint32_t seed, uint32_t rgb, float cell) {     // loose earth
    b.of(Matter::Earth).color(rgb);
    carve(b, [&](vec3 w) {
        const vec3 p = w - at;
        const float k = glm::length(p / half);
        return (k - 1) * std::min({half.x, half.y, half.z}) + 0.055f * half.y / 0.2f * lumps(p * 2.0f, seed) + 0.018f * lumps(p * 6.5f, seed + 3);
    }, at - half * vec3(1.25f, 0.4f, 1.25f) - vec3(0, 0.03f, 0), at + half * vec3(1.25f, 1.5f, 1.25f), cell);
}

void mound(MeshBuilder& b) {    // the grave of those who were carried home
    heap(b, {0, -0.01f, 0}, {0.80f, 0.17f, 0.42f}, 5, 0x5c4630, 0.045f);
    heap(b, {-0.04f, 0.045f, 0}, {0.50f, 0.145f, 0.24f}, 9, 0x8a3a24, 0.036f);        // red ochre, as nearly always
    for (uint32_t i = 0; i < 21; ++i) {
        const float a = (static_cast<float>(i) + 0.3f * hash01(i + 9)) / 21 * kTau;
        const vec3 half = vec3(0.098f, 0.066f, 0.082f) * (0.70f + 0.60f * hash01(i + 41));
        rubble(b, {std::cos(a) * 0.83f, 0.028f, std::sin(a) * 0.46f}, half, i + 60, i % 4 == 0 ? 0x746d64u : i % 4 == 1 ? 0x9b9181u : 0x8a8276u);
    }
    slab(b, {-0.74f, 0.235f, 0.02f}, {0.170f, 0.330f, 0.056f}, kPi / 4, 0.12f, 14, engine::GlHandPrint2);
    antler(b, glm::translate(glm::rotate(glm::translate(mat4(1), vec3(0.16f, 0.150f, 0.05f)), 1.35f, vec3(0, 0, 1)), vec3(0)), 1, 0.42f);
}

void earth(MeshBuilder& b) {
    heap(b, {0, 0, 0}, {0.56f, 0.24f, 0.26f}, 21, 0x5c4630, 0.045f);
    heap(b, {0.30f, 0.01f, 0.05f}, {0.28f, 0.16f, 0.20f}, 22, 0x6b5238, 0.040f);
    for (uint32_t k = 0; k < 9; ++k) rubble(b, polar(static_cast<float>(k) * 2.4f, 0.30f + 0.26f * hash01(k), 0.02f) * vec3(1.2f, 1, 0.7f), vec3(0.036f, 0.026f, 0.030f) * (0.7f + 0.8f * hash01(k + 5)), k + 800, 0x7a6248);
}

void ribcage(MeshBuilder& b) {  // what is left of a carcass once everyone has eaten
    b.of(Matter::Bone).color(0xc2b18c);
    for (int i = 0; i < 13; ++i) {
        const float u = static_cast<float>(i) / 12, z = -0.36f + 0.62f * u, y = 0.235f - 0.045f * std::pow(u * 2 - 1, 2.0f) + 0.012f * std::sin(u * 9);
        const vec3 at(0.012f * std::sin(u * 7), y, z);
        b.tube({at - vec3(0, 0, 0.019f), at, at + vec3(0, 0, 0.019f)}, {0.021f, 0.016f, 0.021f}, 7);
        const float spine = 0.045f + 0.075f * std::max(0.0f, 1 - std::abs(u - 0.78f) * 3.2f);        // tall over the shoulders
        b.bough({at + vec3(0, 0.010f, 0), at + vec3(0, 0.02f + spine * 0.6f, -0.012f), at + vec3(0, 0.02f + spine, -0.028f)}, {0.012f, 0.0085f, 0.004f}, 5, 2);
        for (float s : {-1.0f, 1.0f}) b.bough({at, at + vec3(s * 0.045f, 0.004f, -0.004f)}, {0.010f, 0.005f}, 5, 1);
    }
    for (int i = 0; i < 9; ++i)
        for (float s : {-1.0f, 1.0f}) {
            const uint32_t h = static_cast<uint32_t>(i) * 7 + (s > 0 ? 3u : 0u);
            const float u = static_cast<float>(i) / 8, z = -0.20f + 0.40f * u, w = 0.195f * (0.80f + 0.34f * std::sin((0.15f + 0.75f * (1 - u)) * kPi)), y = 0.232f;
            std::vector<vec3> rib{{s * 0.014f, y, z}, {s * w * 0.62f, y + 0.022f, z - 0.012f}, {s * w * 1.02f, y - 0.075f, z - 0.004f + jitter(h, 0.008f)}, {s * w * 0.94f, y - 0.165f, z + 0.022f}, {s * w * 0.58f, 0.012f, z + 0.045f + jitter(h + 1, 0.012f)}};
            std::vector<float> r{0.0125f, 0.0120f, 0.0110f, 0.0100f, 0.0070f};
            if (hash01(h + 2) < 0.22f) rib.resize(3), r = {0.0125f, 0.0115f, 0.005f};       // cracked off by something with strong jaws
            b.of(Matter::Bone).color(i % 3 ? 0xc9b994 : 0xb5a27c).bough(rib, r, 6, 3);
        }
    b.of(Matter::Flesh).color(0x52221a).bough({{0.01f, 0.222f, -0.22f}, {0, 0.214f, -0.05f}, {0.012f, 0.220f, 0.14f}}, {0.012f, 0.026f, 0.010f}, 7, 3);       // dried scraps
    b.bough({{0.10f, 0.225f, 0.02f}, {0.17f, 0.150f, 0.03f}, {0.175f, 0.090f, 0.04f}}, {0.006f, 0.013f, 0.003f}, 5, 2);
    const mat4 head = glm::rotate(glm::rotate(glm::translate(mat4(1), vec3(0.055f, 0.072f, 0.40f)), 0.45f, vec3(0, 1, 0)), 0.28f, vec3(0, 0, 1));
    skull(b, Head::Reindeer, glm::scale(head, vec3(0.80f)));
    for (float s : {-1.0f, 1.0f}) antler(b, glm::translate(head, vec3(s * 0.036f, 0.060f, -0.030f)), s, 0.34f);
    for (const vec4& p : {vec4(0.30f, -0.22f, 0.44f, -0.36f), vec4(-0.30f, 0.20f, -0.40f, 0.02f), vec4(-0.14f, -0.42f, 0.12f, -0.47f)}) longBone(b, {p.x, 0.022f, p.y}, {p.z, 0.022f, p.w}, 0.0165f, 0xc4b48e);
}

}  // namespace

void sculptGear(Models& m) {
    auto sculpt = [&](M id, void (*shape)(MeshBuilder&)) {
        shape(m.builder);
        m.range[static_cast<size_t>(id)] = m.builder.finish();
    };
    sculpt(M::Axe, axe);
    sculpt(M::Spear, spear);
    sculpt(M::Pick, pick);
    sculpt(M::DiggingStick, diggingStick);
    sculpt(M::Staff, staff);
    sculpt(M::Hammerstone, [](MeshBuilder& b) { stone(b, {{0, 0.015f, 0}, {0.060f, 0.052f, 0.068f}, 0.3f, 0.1f, 0.022f, 6, 0, 0.003f, 0x8d8478, 3}, 0.013f); });
    sculpt(M::Basket, basket);
    sculpt(M::FishInHand, fish);
    sculpt(M::MeatHaunch, haunch);
    sculpt(M::FlintLump, [](MeshBuilder& b) { nodule(b, {0, 0, 0}, 0.082f, {0.5f, 0.5f, 0.7f}, 11); });
    sculpt(M::LogBundle, logBundle);
    sculpt(M::Strap, strap);
    sculpt(M::Torch, torch);
    sculpt(M::Flute, flute);
    sculpt(M::Strand, strand);
    sculpt(M::Pelts, pelts);
    sculpt(M::Cairn, cairn);
    sculpt(M::Mound, mound);
    sculpt(M::Earth, earth);
    sculpt(M::Ribcage, ribcage);
}

}  // namespace game
