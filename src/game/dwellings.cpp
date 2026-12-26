// The shapes of the camp. Nothing here is sawn, nailed or woven: poles are leaned and lashed, skins are laid over them like
// shingles and held down with stones and the bones of mammoths, and everything that matters is marked with the hand of the tribe.
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "engine/hands.h"
#include "game/carving.h"
#include "game/models.h"

namespace game {
using engine::hash01, engine::Clay;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();
constexpr uint32_t kDark = 0x140d0a, kFlake = 0x4a4d55;
const vec3 kOut = glm::normalize(vec3(1, 0, 1)), kSide = glm::normalize(vec3(1, 0, -1));      // towards the eye, and to its right

float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }
vec3 polar(float a, float r, float y) { return {std::cos(a) * r, y, std::sin(a) * r}; }
float fromDoor(float a) { return std::abs(std::remainder(a - kPi / 4, kTau)); }                // doors look at whoever comes
mat4 stood(vec3 at, vec3 looks, float size = 1, float nod = 0) {                                  // a frame whose +Z looks that way
    const vec3 z = glm::normalize(looks), x = glm::normalize(glm::cross(vec3(0, 1, 0), z)), y = glm::cross(z, x);
    return glm::rotate(mat4(vec4(x * size, 0), vec4(y * size, 0), vec4(z * size, 0), vec4(at, 1)), nod, vec3(1, 0, 0));
}

void flakes(MeshBuilder& b, vec3 at, vec2 spread, int n, uint32_t seed) {       // what the knapper left: thin, sharp, everywhere
    for (int i = 0; i < n; ++i) {
        const uint32_t h = seed + static_cast<uint32_t>(i) * 5;
        const vec3 p = at + vec3(jitter(h, spread.x), 0.012f, jitter(h + 1, spread.y)), way = polar(hash01(h + 2) * kTau, 0.022f + 0.03f * hash01(h + 3), 0.01f);
        b.of(Matter::Flint).color(i % 3 ? kFlake : 0x8f897d).leaf(p - way * 0.5f, p + way * 0.5f, 0.012f + 0.010f * hash01(h + 4));
    }
}

void strip(MeshBuilder& b, vec3 top, vec3 end, float wide, uint32_t rgb, float dye) {     // of hide or fur, stirring in the wind
    b.of(Matter::Hide).color(rgb).team(dye).wind(0.7f, 0).leaf(top, end, wide);
    b.team(0).wind(0, 0);
}

// --- the fire ------------------------------------------------------------------------------------

void ring(MeshBuilder& b, int n, float r, vec3 size, uint32_t seed) {       // of stones, sooty on the side that faces the flames
    for (int k = 0; k < n; ++k) {
        const uint32_t h = seed + static_cast<uint32_t>(k) * 17;
        const float a = kTau * static_cast<float>(k) / static_cast<float>(n) + jitter(h, 0.10f);
        const vec3 half = size * vec3(0.80f + 0.42f * hash01(h + 1), 0.72f + 0.62f * hash01(h + 2), 0.80f + 0.36f * hash01(h + 3)), at = polar(a, r * (1 + jitter(h + 4, 0.05f)), half.y * 0.45f), in = -polar(a, 1, 0);
        const float least = std::min(half.x, half.y);
        const Rock rock({at, half, hash01(h + 5) * kTau, jitter(h + 6, 0.22f), least * 0.15f, 9, 0, least * 0.08f, 0, h + 7});
        const vec3 reach(glm::length(half) * 1.1f + 0.03f);
        b.of(Matter::Rock).color(k % 4 == 1 ? 0x9b9181 : k % 4 == 2 ? 0x7c756b : 0x8a8276);
        carve(b, rock, at - reach, at + reach, glm::length(half) * 0.17f, [&](vec3 p, vec3 up) {
            const float soot = glm::smoothstep(-0.1f, 0.7f, glm::dot(up, in) + (at.y - p.y) * 1.2f);
            return glm::mix(vec3(1), vec3(0.34f, 0.29f, 0.27f), soot);
        });
    }
}

void hearthStones(MeshBuilder& b) {
    b.of(Matter::Earth).color(0x3b322c).blob({0, -0.03f, 0}, {0.72f, 0.055f, 0.72f}, 0.10f, 4, 18, 4);
    b.color(0x716a63).blob({0.02f, -0.005f, -0.01f}, {0.50f, 0.055f, 0.50f}, 0.35f, 5, 20, 2);
    for (uint32_t k = 0; k < 9; ++k) rubble(b, polar(static_cast<float>(k) * 2.4f, 0.18f + 0.04f * static_cast<float>(k), 0.045f), {0.035f, 0.022f, 0.026f}, k + 500, 0x2a2422);
    ring(b, 15, 0.74f, {0.135f, 0.115f, 0.125f}, 3);
    for (uint32_t k = 0; k < 6; ++k) rubble(b, polar(static_cast<float>(k) * 1.1f + 0.5f, 0.93f + 0.05f * hash01(k + 40), 0.02f), vec3(0.055f, 0.036f, 0.045f) * (0.8f + 0.5f * hash01(k + 50)), k + 60);
    // forked sticks carry the spit across the flames, side on to the eye
    for (float side : {-1.0f, 1.0f}) {
        const vec3 fork = kSide * (side * 0.74f) + vec3(0, 0.98f, 0);
        pole(b, kSide * (side * 0.86f) - vec3(0, 0.12f, 0), fork, 0.040f, 0.030f);
        pole(b, fork, fork + kSide * (side * 0.07f) + kOut * 0.05f + vec3(0, 0.17f, 0), 0.026f, 0.014f);
        pole(b, fork, fork - kSide * (side * 0.05f) - kOut * 0.07f + vec3(0, 0.16f, 0), 0.026f, 0.014f);
    }
    pole(b, -kSide * 0.95f + vec3(0, 1.035f, 0), kSide * 0.95f + vec3(0, 1.045f, 0), 0.022f, 0.018f, true);
    // where people sit: two logs worn smooth, a fur, the knapper's place, gnawed bones
    billet(b, {-1.32f, 0.08f, 0.02f}, {-1.16f, 0.09f, 0.98f}, 0.125f, 0.112f);
    billet(b, {0.06f, 0.08f, 1.32f}, {0.97f, 0.085f, 1.12f}, 0.120f, 0.106f);
    pelt(b, lying({1.22f, 0.02f, 0.22f}, 1.2f), {{0, 0}, {0.27f, 0.40f}, 0, 0.022f, 0x7d6a54, 12, 0, true});
    nodule(b, {1.02f, 0.07f, 0.86f}, 0.085f, {0.4f, 0.7f, 0.6f}, 5);
    flakes(b, {1.05f, 0, 0.95f}, {0.26f, 0.22f}, 16, 700);
    longBone(b, {-0.78f, 0.035f, 1.00f}, {-0.56f, 0.035f, 0.92f}, 0.020f);
    longBone(b, {-0.50f, 0.035f, 1.10f}, {-0.36f, 0.035f, 1.26f}, 0.016f, 0xbfb08c);
    longBone(b, {-0.66f, 0.035f, 1.16f}, {-0.68f, 0.035f, 1.30f}, 0.014f);
}

void hearthLogs(MeshBuilder& b) {       // laid like the spokes of a wheel and pushed in as they burn
    for (uint32_t k = 0; k < 7; ++k) {
        const uint32_t h = k * 29 + 1;
        const vec3 d = polar(kTau * static_cast<float>(k) / 7 + jitter(h, 0.25f), 1, 0), tip = -d * 0.06f + vec3(0, 0.28f + hash01(h) * 0.14f, 0), end = d * (0.56f + jitter(h + 1, 0.06f)) + vec3(0, 0.07f, 0);
        const float r = 0.050f + 0.022f * hash01(h + 2);
        billet(b, end, glm::mix(end, tip, 0.52f), r, r * 0.96f);
        b.of(Matter::Bark).color(0x241e1c).bough({glm::mix(end, tip, 0.46f), glm::mix(end, tip, 0.75f), tip}, {r * 0.98f, r * 0.86f, r * 0.45f}, 8, 2);
    }
}

void campStones(MeshBuilder& b) {
    b.of(Matter::Earth).color(0x3b322c).blob({0, -0.02f, 0}, {0.36f, 0.04f, 0.36f}, 0.12f, 4, 14, 6);
    b.color(0x716a63).blob({0, 0.0f, 0}, {0.23f, 0.040f, 0.23f}, 0.35f, 4, 14, 7);
    ring(b, 9, 0.36f, {0.085f, 0.072f, 0.080f}, 90);
    for (uint32_t k = 0; k < 5; ++k) {
        const vec3 d = polar(kTau * static_cast<float>(k) / 5 + 0.4f, 1, 0), end = d * 0.34f + vec3(0, 0.05f, 0), tip = -d * 0.04f + vec3(0, 0.22f, 0);
        billet(b, end, glm::mix(end, tip, 0.5f), 0.036f, 0.034f, 8);
        b.of(Matter::Bark).color(0x241e1c).tube({glm::mix(end, tip, 0.45f), tip}, {0.035f, 0.018f}, 7);
    }
}

void flame(MeshBuilder& b) {        // see mesh.frag
    b.color(0xffa030).team(1);
    b.tube({{0, 0, 0}, {0.01f, 0.13f, 0}, {-0.05f, 0.4f, 0.02f}, {0.07f, 0.68f, -0.01f}, {-0.03f, 1.0f, 0}}, {0.12f, 0.27f, 0.17f, 0.075f, 0.0f}, 11);
    b.tube({{0.1f, 0.1f, 0.02f}, {0.24f, 0.3f, 0.03f}, {0.21f, 0.6f, 0}}, {0.11f, 0.08f, 0.0f}, 8);
    b.tube({{-0.08f, 0.12f, -0.02f}, {-0.22f, 0.27f, 0}, {-0.21f, 0.47f, 0.02f}}, {0.09f, 0.06f, 0.0f}, 8);
}

// The heart of the camp: a standing stone raised by many hands, between the tusks of a mammoth.
void totem(MeshBuilder& b) {
    const vec3 o(-1.15f, 0, -1.15f);
    auto at = [&](float across, float y, float out) { return o + kSide * across + vec3(0, y, 0) + kOut * out; };
    const Stone slab{at(0, 1.06f, 0), {0.46f, 1.66f, 0.21f}, kPi / 4, 0.02f, 0.016f, 13, 0.012f, 0.022f, 0x7f786e, 403};
    const Rock rock(slab);
    b.of(Matter::Rock).color(slab.color);
    carve(b, rock, at(0, 1.1f, 0) - vec3(0.70f, 1.85f, 0.70f), at(0, 1.1f, 0) + vec3(0.70f, 1.95f, 0.70f), 0.060f);
    const Chart face = against(facing(at(0, 0, 0.8f), kOut), -kOut, rock);
    painted(b, face, {0.00f, 1.92f}, 0.50f, engine::GlMammoth, 0.05f, 0.016f);
    painted(b, face, {-0.17f, 1.38f}, 0.32f, engine::GlHand, 0.15f, 0.016f);
    painted(b, face, {0.17f, 1.44f}, 0.30f, engine::GlHandPrint2, -0.12f, 0.016f);
    painted(b, face, {0.00f, 1.08f}, 0.31f, engine::GlHand, -0.05f, 0.016f);
    painted(b, face, {-0.22f, 0.84f}, 0.28f, engine::GlHandPrint2, 0.22f, 0.016f);
    painted(b, face, {0.22f, 0.90f}, 0.29f, engine::GlHand, -0.25f, 0.016f);
    // two great tusks planted before it, bowing to each other over the fire's back
    for (float side : {-1.0f, 1.0f}) {
        tusk(b, {at(side * 0.84f, -0.25f, 0.08f), at(side * 1.04f, 0.45f, 0.12f), at(side * 1.08f, 1.15f, 0.18f), at(side * 0.90f, 1.82f, 0.28f), at(side * 0.52f, 2.32f, 0.38f), at(side * 0.10f, 2.50f, 0.44f)}, 0.128f);
        for (float y : {0.62f, 0.71f, 1.42f}) b.of(Matter::Cord).color(0x3e2c20).tube({at(side * (y > 1 ? 1.045f : 1.065f), y - 0.035f, 0.14f + y * 0.03f), at(side * (y > 1 ? 1.035f : 1.07f), y + 0.035f, 0.145f + y * 0.03f)}, {0.136f, 0.136f}, 13);
        for (int k = 0; k < 5; ++k) {
            const vec3 p = at(side * 1.06f, 0.66f, 0.28f) + kSide * (0.055f * static_cast<float>(k - 2)) - kOut * (0.012f * static_cast<float>(std::abs(k - 2)));
            strip(b, p, p - vec3(0.02f, 0.26f + 0.16f * hash01(static_cast<uint32_t>(k) + 9), 0), 0.026f, k % 2 ? 0x6f5a45 : 0x9c3a22, k % 2 ? 0.0f : 1.0f);
        }
        rubble(b, at(side * 0.86f, 0.03f, 0.22f), {0.20f, 0.14f, 0.17f}, side > 0 ? 91u : 92u, 0x7f786e);
        rubble(b, at(side * 1.02f, 0.02f, -0.06f), {0.14f, 0.11f, 0.13f}, side > 0 ? 93u : 94u, 0x8d8579);
    }
    for (uint32_t k = 0; k < 10; ++k) {
        const vec3 half = vec3(0.150f, 0.105f, 0.130f) * (0.6f + 0.6f * hash01(k + 70));
        rubble(b, o + polar(static_cast<float>(k) * 0.66f, 0.47f + 0.12f * hash01(k + 60), 0.02f), half, k + 40, k % 3 ? 0x857d72 : 0x9a9082);
    }
    skull(b, Head::Bear, stood(at(0.0f, 0.13f, 0.46f), kOut, 0.95f, -0.1f));     // what they brought it
    longBone(b, at(-0.26f, 0.05f, 0.50f), at(-0.12f, 0.05f, 0.66f), 0.020f);
}

// A skin thrown over a bar, tails to the ground.
Chart draped(vec3 bar0, vec3 bar1, vec3 foot0, vec3 foot1, float sag) {     // x along the bar -0.5..0.5, y 0 at the ground, 1 at the bar
    return [=](vec2 p) {
        const float u = p.x + 0.5f, v = p.y;
        const vec3 low = glm::mix(foot0, foot1, u), high = glm::mix(bar0, bar1, u), in = glm::normalize(glm::cross(bar1 - bar0, low - high));
        return glm::mix(low, high, v) + in * (sag * 4 * v * (1 - v) * (0.7f + 0.3f * std::sin(u * 9))) - vec3(0, 0.03f * std::sin(u * kPi) * v, 0);
    };
}

void leanTo(MeshBuilder& b) {
    const vec3 c(0.98f, 0, -1.02f), a0 = c + vec3(-0.46f, 0.84f, 0.14f), a1 = c + vec3(0.42f, 0.94f, 0.22f), g0 = c + vec3(-0.50f, -0.02f, -0.44f), g1 = c + vec3(0.50f, -0.02f, -0.38f);
    const Chart roof = draped(a0, a1, g0, g1, 0.05f);
    auto far = [=](vec2 p) { return roof({p.x / 0.92f, p.y / 1.03f}); };       // back to tiles, so that skins keep their shape
    pelt(b, far, {{-0.25f, 0.46f}, {0.30f, 0.52f}, 0.04f, 0.010f, hideTone(1), 1});
    pelt(b, far, {{0.26f, 0.50f}, {0.31f, 0.54f}, -0.06f, 0.026f, hideTone(5), 2, 0.75f});
    pelt(b, far, {{0.02f, 0.70f}, {0.27f, 0.40f}, 0.10f, 0.044f, furTone(2), 3, 0, true});
    painted(b, far, {0.30f, 0.52f}, 0.30f, engine::GlHand, 0.1f, 0.060f);
    pole(b, c + vec3(-0.48f, -0.12f, 0.20f), a0 + vec3(-0.02f, 0.15f, -0.01f), 0.040f, 0.026f);
    pole(b, c + vec3(0.44f, -0.12f, 0.28f), a1 + vec3(0.02f, 0.15f, -0.01f), 0.040f, 0.026f);
    pole(b, a0 + vec3(-0.12f, 0.02f, -0.01f), a1 + vec3(0.12f, 0.02f, 0.01f), 0.028f, 0.024f);
    lashing(b, a0, {0, 1, 0}, 0.044f);
    lashing(b, a1, {0, 1, 0}, 0.044f);
    for (uint32_t k = 0; k < 4; ++k) rubble(b, glm::mix(g0, g1, 0.1f + 0.27f * static_cast<float>(k)) + vec3(0, 0.05f, -0.03f), {0.10f, 0.07f, 0.08f}, k + 210);
    pelt(b, lying(c + vec3(0, 0.02f, 0.0f), 0.1f), {{0, 0}, {0.40f, 0.26f}, 0, 0.03f, furTone(4), 8, 0, true});         // a sleeping fur under it
}

// Where people sleep in the open: a hide with the hair up, and another over them.
void sleepFur(MeshBuilder& b) {
    pelt(b, [](vec2 p) { return vec3(p.y, 0.015f, p.x); }, {{0.02f, -0.02f}, {0.36f, 0.64f}, 0.06f, 0.012f, furTone(3), 311, 0, true});
}
void sleepCover(MeshBuilder& b, float side) {                // high over the shoulder, lower at the feet, and drawn up over the bent knees, which are towards +Z
    const Chart over = [=](vec2 p) {
        const float along = p.y, z = side * p.x + 0.07f, high = glm::mix(0.42f, 0.28f, glm::smoothstep(-0.15f, 0.55f, along)) + 0.02f * std::sin(along * 17 + z * 6);
        const float s = z < 0 ? -z / 0.31f : z / (0.44f - 0.10f * glm::smoothstep(0.30f, 0.60f, std::abs(along - 0.12f)));
        return vec3(side * along, 0.03f + high * (1 - glm::smoothstep(z < 0 ? 0.45f : 0.62f, 1.0f, s)), z);
    };
    pelt(b, over, {{0, 0.15f}, {0.40f, 0.44f}, -0.05f, 0.012f, furTone(9), 317, 0, true, 16});
}
void sleepCoverR(MeshBuilder& b) { sleepCover(b, 1); }
void sleepCoverL(MeshBuilder& b) { sleepCover(b, -1); }

// --- the shelters --------------------------------------------------------------------------------

struct Dome { float wide, tall, squat, length; int ribs; };        // length: from the ground to the crown along the skin
Chart dome(const Dome& d, float a0) {       // round the direction a0; y runs up the skin
    return [=](vec2 p) {
        const float phi = glm::clamp(p.y / d.length, -0.05f, 1.0f) * kPi / 2, r = d.wide * std::pow(std::max(std::cos(phi), 0.0f), d.squat);
        const float a = a0 - p.x / std::max(r, d.wide * 0.25f);
        const float sag = 1 - 0.040f * (0.5f - 0.5f * std::cos(a * static_cast<float>(d.ribs))) * std::sin(std::min(phi * 1.4f, kPi / 2)) * std::cos(phi * 0.8f);
        return polar(a, r * sag, d.tall * std::sin(phi) * (0.97f + 0.03f * sag));
    };
}

void lining(MeshBuilder& b, const Dome& d, float door, float doorTop, float hole) {      // the first layer, whole but for the doorway and the smoke hole
    const float low = doorTop / d.length;
    auto at = [&](float a, float t) { return dome(d, a)({0, t * d.length}); };
    auto look = [](float u, float v) { return vec4(vec3(0.78f + 0.2f * hash01(static_cast<uint32_t>(u * 24) * 5 + static_cast<uint32_t>(v * 6))), 0); };
    b.of(Matter::Hide).color(0x6a543e);
    sheet(b, 34, 7, [&](float u, float v) { return at(kPi / 4 - door - u * (kTau - 2 * door), glm::mix(-0.05f, low, v)); }, look, 0.02f);
    sheet(b, 38, 6, [&](float u, float v) { return at(kPi / 4 - u * kTau, glm::mix(low, 1 - hole, v)); }, look, 0.02f);
    b.of(Matter::Plain).color(kDark).blob({0, d.tall * 0.25f, 0}, {d.wide * 0.80f, d.tall * 0.58f, d.wide * 0.80f}, 0, 7, 18);
}

void hem(MeshBuilder& b, float r, int n, float door, uint32_t seed) {       // what holds the skins down when the wind gets up
    for (int k = 0; k < n; ++k) {
        const uint32_t h = seed + static_cast<uint32_t>(k) * 7;
        const float a = kTau * (static_cast<float>(k) + 0.3f * hash01(h)) / static_cast<float>(n) + 0.2f;
        if (fromDoor(a) < door) continue;
        const vec3 p = polar(a, r * (1 + jitter(h + 1, 0.03f)), 0.05f), along = polar(a + kPi / 2, 1, 0);
        if (k % 5 == 2) longBone(b, p - along * 0.19f, p + along * 0.19f + vec3(0, 0.02f, 0), 0.036f);
        else if (k % 5 == 4) jaw(b, glm::rotate(stood(p + vec3(0, 0.02f, 0), polar(a, 1, 0), 0.72f), -1.35f, vec3(1, 0, 0)));
        else rubble(b, p, vec3(0.115f, 0.080f, 0.095f) * (0.75f + 0.5f * hash01(h + 2)), h);
    }
}

void hut(MeshBuilder& b) {
    const Dome d{0.95f, 1.42f, 0.70f, 1.74f, 9};
    constexpr float kDoor = 0.40f;
    lining(b, d, kDoor, 0.92f, 0.14f);
    // three rows of skins, each hanging over the one below
    uint32_t seed = 11;
    struct Row { float y, half; int n; float wide, lift; };
    for (const Row& r : {Row{0.34f, 0.40f, 9, 0.36f, 0.014f}, Row{0.86f, 0.38f, 8, 0.36f, 0.044f}, Row{1.28f, 0.30f, 6, 0.33f, 0.074f}})
        for (int k = 0; k < r.n; ++k, seed += 3) {
            const float a = kTau * (static_cast<float>(k) + 0.5f * hash01(seed)) / static_cast<float>(r.n) + r.y;
            if (fromDoor(a) < kDoor + 0.26f && r.y < 0.5f) continue;
            if (fromDoor(a) < 0.30f && r.y < 1.0f) continue;
            const bool fur = hash01(seed + 1) < 0.28f, dyed = !fur && (seed % 5 == 1 || seed % 7 == 3);
            pelt(b, dome(d, a), {{0, r.y}, {r.wide * (0.9f + 0.2f * hash01(seed + 2)), r.half}, jitter(seed, 0.14f), r.lift + 0.012f * static_cast<float>(k % 2), fur ? furTone(seed) : hideTone(seed), seed, dyed ? 0.70f : 0.0f, fur});
        }
    pelt(b, dome(d, kPi / 4 + 0.62f), {{0, 0.46f}, {0.24f, 0.50f}, 0.10f, 0.100f, hideTone(3), 77, 0.55f});        // the door, thrown back
    // the hand of the house on either side, and what its people hunt
    painted(b, dome(d, kPi / 4 + 1.32f), {0, 0.72f}, 0.34f, engine::GlHand, 0.1f, 0.078f);
    painted(b, dome(d, kPi / 4 - 0.86f), {0, 0.70f}, 0.50f, engine::GlDeer, -0.06f, 0.078f);
    painted(b, dome(d, kPi / 4 - 0.10f), {0, 1.24f}, 0.36f, engine::GlSpiral, 0, 0.106f);
    // the frame pokes out of the smoke hole
    for (uint32_t k = 0; k < 9; ++k) {
        const uint32_t h = k * 13 + 2;
        const vec3 way = polar(kTau * static_cast<float>(k) / 9 + jitter(h, 0.2f), 1, 0);
        pole(b, way * 0.30f + vec3(0, 1.26f, 0), -way * (0.13f + hash01(h) * 0.14f) + vec3(jitter(h, 0.02f), 1.66f + hash01(h + 1) * 0.24f, 0), 0.026f, 0.013f, k % 3 == 0, 6);
    }
    lashing(b, {0, 1.47f, 0}, {0, 1, 0}, 0.085f);
    for (uint32_t k = 0; k < 5; ++k) {      // thongs over the roof, a stone at each end
        const float a = kPi / 4 + 0.75f + static_cast<float>(k) * (kTau - 1.5f) / 4;
        const Chart c = dome(d, a);
        std::vector<vec3> line;
        for (int i = 0; i <= 5; ++i) { const vec2 p(jitter(k * 7 + static_cast<uint32_t>(i), 0.02f), glm::mix(1.45f, 0.24f, static_cast<float>(i) / 5)); line.push_back(c(p) + outward(c, p) * 0.112f); }
        cord(b, line, 0.0095f);
        rubble(b, line.back() + polar(a, 0.03f, -0.05f), {0.055f, 0.065f, 0.045f}, k + 330);
    }
    // mammoth tusks arch over the door
    for (float side : {-1.0f, 1.0f})
        tusk(b, {kOut * 1.02f + kSide * (side * 0.36f) - vec3(0, 0.1f, 0), kOut * 1.10f + kSide * (side * 0.44f) + vec3(0, 0.38f, 0), kOut * 1.05f + kSide * (side * 0.36f) + vec3(0, 0.80f, 0), kOut * 0.90f + kSide * (side * 0.12f) + vec3(0, 1.10f, 0), kOut * 0.78f - kSide * (side * 0.12f) + vec3(0, 1.20f, 0)}, 0.072f);
    lashing(b, kOut * 0.86f + vec3(0, 1.15f, 0), kSide, 0.062f);
    skull(b, Head::Reindeer, stood(kOut * 0.98f + vec3(0, 1.20f, 0), kOut + vec3(0, 0.15f, 0), 0.85f, 0.25f));
    hem(b, 1.02f, 17, 0.55f, 40);
}

void lodge(MeshBuilder& b) {
    constexpr float kBack = -1.30f, kFront = 1.05f, kSlope = 2.12f;
    auto ridge = [](float x) { const float u = (x - kBack) / (kFront - kBack); return 1.80f - 0.17f * std::sin(u * kPi) + 0.10f * u; };
    auto wall = [&](float side) -> Chart {      // x to the right as one looks at it, y up the slope
        return [=](vec2 p) {
            const float x = side > 0 ? p.x : -p.x, t = p.y / kSlope, sag = 0.030f * (0.5f - 0.5f * std::cos((x - kBack) / (kFront - kBack) * kTau * 5)) * std::sin(glm::clamp(t, 0.0f, 1.0f) * kPi);
            return vec3(x, ridge(glm::clamp(x, kBack, kFront)) * t - sag, side * (1.18f * (1 - t) * (1 + 0.42f * t) - sag));
        };
    };
    auto look = [](float u, float v) { return vec4(vec3(0.78f + 0.2f * hash01(static_cast<uint32_t>(u * 20) * 5 + static_cast<uint32_t>(v * 6))), 0); };
    uint32_t seed = 401;
    for (float side : {1.0f, -1.0f}) {
        const Chart c = wall(side);
        const float from = side > 0 ? kBack : -kFront;
        b.of(Matter::Hide).color(0x6a543e);
        sheet(b, 20, 10, [&](float u, float v) { return c({from + u * (kFront - kBack), glm::mix(-0.06f, kSlope, v)}); }, look, 0.02f);
        for (const auto& [y, n, lift] : {std::tuple{0.38f, 5, 0.014f}, std::tuple{0.98f, 5, 0.044f}, std::tuple{1.62f, 4, 0.074f}})
            for (int k = 0; k < n; ++k, seed += 3) {
                const float x = from + (kFront - kBack) * (static_cast<float>(k) + 0.5f + jitter(seed, 0.14f)) / static_cast<float>(n);
                const bool fur = hash01(seed + 1) < 0.28f, dyed = !fur && seed % 4 == 1;
                pelt(b, c, {{x, y}, {0.33f * (n == 4 ? 1.18f : 1.0f), 0.46f}, jitter(seed + 2, 0.12f), lift + 0.012f * static_cast<float>(k % 2), fur ? furTone(seed) : hideTone(seed), seed, dyed ? 0.65f : 0.0f, fur});
            }
    }
    for (float end : {1.0f, -1.0f}) {       // the gables
        const float x = end > 0 ? kFront : kBack, top = ridge(x);
        const Chart c = [=](vec2 p) { return vec3(x + end * (0.05f * std::sin(p.y * 2)), p.y, -end * p.x); };
        b.of(Matter::Hide).color(0x5f4b38);
        sheet(b, 10, 8, [&](float u, float v) { const float t = v; return c({(u * 2 - 1) * 1.16f * (1 - t) * (1 + 0.42f * t), glm::mix(-0.06f, top, t)}); }, look, 0.02f);
        for (const auto& [px, py, hx, hy] : {std::tuple{-0.70f, 0.40f, 0.30f, 0.44f}, std::tuple{0.70f, 0.40f, 0.30f, 0.44f}, std::tuple{0.0f, 1.26f, 0.36f, 0.36f}}) {
            pelt(b, c, {{px, py}, {hx, hy}, -px * 0.35f, py > 1 ? 0.045f : 0.020f, hideTone(seed), seed, py > 1 ? 0.7f : 0.0f});
            seed += 3;
        }
        if (end < 0) pelt(b, c, {{0, 0.42f}, {0.40f, 0.48f}, 0, 0.032f, furTone(seed), seed, 0, true});
    }
    // ridge beam, crossed gable poles, poles laid on the skins against the wind
    std::vector<vec3> spine;
    for (int i = 0; i <= 6; ++i) { const float x = glm::mix(kBack - 0.18f, kFront + 0.18f, static_cast<float>(i) / 6); spine.push_back({x, ridge(glm::clamp(x, kBack, kFront)) + 0.06f, 0}); }
    b.of(Matter::Bark).color(0x6b5848).bough(spine, std::vector<float>(spine.size(), 0.052f), 9, 2);
    for (float x : {kBack - 0.06f, kFront + 0.06f})
        for (float side : {1.0f, -1.0f}) pole(b, {x, -0.12f, side * 1.24f}, {x + side * 0.05f, ridge(x) + 0.52f, -side * 0.34f}, 0.050f, 0.024f);
    lashing(b, {kFront + 0.06f, ridge(kFront) + 0.10f, 0}, {1, 0, 0}, 0.085f);
    lashing(b, {kBack - 0.06f, ridge(kBack) + 0.10f, 0}, {1, 0, 0}, 0.085f);
    for (const float x : {-0.95f, -0.45f, 0.08f, 0.62f})
        for (float side : {1.0f, -1.0f}) {
            const Chart c = wall(side);
            const vec2 low(side * (x + 0.05f), 0.04f), high(side * (x - 0.02f), kSlope * 1.12f);
            pole(b, c(low) + outward(c, low) * 0.13f, c(high) + outward(c, {high.x, kSlope * 0.9f}) * 0.12f, 0.028f, 0.014f, false, 6);
        }
    // the door
    const float x = kFront + 0.07f;
    b.of(Matter::Plain).color(kDark).flat(true);
    b.quad({x, -0.1f, 0.40f}, {x, -0.1f, -0.40f}, {x, 0.76f, -0.29f}, {x, 0.76f, 0.29f});
    b.tri({x, 0.76f, 0.29f}, {x, 0.76f, -0.29f}, {x, 1.00f, 0});
    b.flat(false);
    for (float side : {-1.0f, 1.0f})
        tusk(b, {{x + 0.06f, -0.12f, side * 0.50f}, {x + 0.16f, 0.36f, side * 0.60f}, {x + 0.18f, 0.80f, side * 0.48f}, {x + 0.14f, 1.10f, side * 0.18f}, {x + 0.10f, 1.18f, -side * 0.12f}}, 0.082f);
    lashing(b, {x + 0.12f, 1.15f, 0}, {0, 0, 1}, 0.070f);
    const Chart front = [=](vec2 p) { return vec3(x + 0.02f, p.y, -p.x); };
    pelt(b, front, {{-0.40f, 0.42f}, {0.17f, 0.46f}, 0.10f, 0.05f, hideTone(9), 91, 0.6f});
    painted(b, front, {0.70f, 0.56f}, 0.34f, engine::GlHand, -0.15f, 0.045f);
    painted(b, front, {-0.74f, 0.52f}, 0.32f, engine::GlHandPrint2, 0.15f, 0.045f);
    painted(b, wall(1), {0.42f, 0.86f}, 0.64f, engine::GlMammoth, 0.02f, 0.078f);
    painted(b, wall(1), {-0.52f, 0.92f}, 0.60f, engine::GlBison, -0.03f, 0.078f);
    painted(b, wall(1), {-0.05f, 0.40f}, 0.32f, engine::GlHand, 0.1f, 0.050f);
    // the giant of the herd watches who goes in
    const mat4 head = stood({x + 0.14f, 1.40f, 0}, {1, 0.10f, 0}, 1.10f, 0.35f);
    skull(b, Head::Reindeer, head);
    for (float side : {-1.0f, 1.0f}) antler(b, glm::translate(head, vec3(side * 0.045f, 0.075f, -0.03f)), side, 0.92f);
    for (uint32_t k = 0; k < 9; ++k) {
        const vec3 p(glm::mix(kBack, kFront, (static_cast<float>(k) + 0.5f) / 9), 0.04f, 1.25f + jitter(k + 3, 0.04f));
        if (k % 4 == 2) longBone(b, p - vec3(0.17f, 0, 0), p + vec3(0.17f, 0.02f, 0.03f), 0.034f);
        else rubble(b, p, vec3(0.12f, 0.085f, 0.10f) * (0.7f + 0.5f * hash01(k + 9)), k + 450);
        if (k % 2) rubble(b, {p.x, p.y, -p.z}, {0.12f, 0.085f, 0.10f}, k + 470);
    }
    pole(b, {1.32f, -0.1f, -0.92f}, {1.22f, 1.28f, -0.80f}, 0.016f, 0.013f, true, 6);      // a spear left by the door
    b.of(Matter::Flint).color(kFlake).tube({{1.22f, 1.27f, -0.80f}, {1.215f, 1.35f, -0.795f}, {1.205f, 1.48f, -0.785f}}, {0.012f, 0.036f, 0.002f}, 6);
    lashing(b, {1.222f, 1.26f, -0.802f}, {-0.07f, 1, 0.08f}, 0.018f);
}

void smokehouse(MeshBuilder& b) {
    constexpr float kLength = 2.0f;
    auto cone = [](float a0) -> Chart {
        return [=](vec2 p) {
            const float t = p.y / kLength, r = 0.84f - 0.64f * t - 0.05f * std::sin(glm::clamp(t, 0.0f, 1.0f) * kPi), a = a0 - p.x / std::max(r, 0.18f);
            return polar(a, r * (1 - 0.035f * (0.5f - 0.5f * std::cos(a * 8))), 1.88f * t);
        };
    };
    auto look = [](float, float v) { return vec4(vec3(1 - 0.72f * v * v), 0); };        // black with smoke towards the top
    b.of(Matter::Hide).color(0x6a543e);
    sheet(b, 30, 9, [&](float u, float v) { return cone(kPi / 4 - 0.42f - u * (kTau - 0.84f))({0, glm::mix(-0.06f, 0.78f, v)}); }, [](float, float) { return vec4(0.9f, 0.9f, 0.9f, 0); }, 0.02f);
    sheet(b, 32, 7, [&](float u, float v) { return cone(kPi / 4 - u * kTau)({0, glm::mix(0.78f, 1.90f, v)}); }, look, 0.02f);
    b.of(Matter::Plain).color(kDark).tube({{0, -0.1f, 0}, {0, 0.7f, 0}, {0, 1.5f, 0}}, {0.72f, 0.48f, 0.14f}, 16);
    uint32_t seed = 801;
    for (const auto& [y, n, half, lift] : {std::tuple{0.34f, 7, 0.42f, 0.014f}, std::tuple{0.94f, 6, 0.42f, 0.044f}, std::tuple{1.46f, 5, 0.34f, 0.074f}})
        for (int k = 0; k < n; ++k, seed += 3) {
            const float a = kTau * (static_cast<float>(k) + 0.4f * hash01(seed)) / static_cast<float>(n) + y * 2;
            if (fromDoor(a) < 0.72f && y < 0.5f) continue;
            uint32_t tone = hideTone(seed);
            if (y > 1) tone = 0x4a3b30;
            pelt(b, cone(a), {{0, y}, {0.33f - 0.05f * y, half}, jitter(seed, 0.1f), lift + 0.012f * static_cast<float>(k % 2), tone, seed, y < 1.2f && k == 1 ? 0.65f : 0.0f});
        }
    painted(b, cone(kPi / 4 + 0.95f), {0, 0.74f}, 0.36f, engine::GlFish, 0, 0.078f);
    painted(b, cone(kPi / 4 - 0.80f), {0, 0.72f}, 0.32f, engine::GlHand, 0, 0.078f);
    for (uint32_t k = 0; k < 8; ++k) {
        const vec3 d = polar(kTau * static_cast<float>(k) / 8 + jitter(k, 0.1f), 1, 0);
        pole(b, d * 0.25f + vec3(0, 1.70f, 0), -d * 0.10f + vec3(0, 2.10f + 0.16f * hash01(k + 5), 0), 0.024f, 0.013f, false, 6);
    }
    lashing(b, {0, 1.96f, 0}, {0, 1, 0}, 0.075f);
    hem(b, 0.90f, 13, 0.7f, 840);
    // meat waiting its turn on a low bar
    pole(b, {0.15f, -0.12f, 0.98f}, {0.15f, 0.90f, 0.95f}, 0.030f, 0.024f);
    pole(b, {0.98f, -0.12f, 0.15f}, {0.95f, 0.90f, 0.15f}, 0.030f, 0.024f);
    pole(b, {0.07f, 0.84f, 1.02f}, {1.02f, 0.84f, 0.07f}, 0.019f, 0.017f, true, 6);
    for (int k = 0; k < 5; ++k) {
        const vec3 top = glm::mix(vec3(0.15f, 0.84f, 0.95f), vec3(0.95f, 0.84f, 0.15f), 0.14f + 0.18f * static_cast<float>(k));
        const float l = 0.30f + 0.12f * hash01(static_cast<uint32_t>(k) + 3);
        b.transform(glm::scale(glm::rotate(glm::translate(mat4(1), top), kPi / 4, vec3(0, 1, 0)), vec3(1, 1, 0.34f)));
        b.of(Matter::Flesh).color(k % 2 ? 0x5e261e : 0x74352a).bough({{0, 0.02f, 0}, {0.01f, -l * 0.4f, 0}, {-0.01f, -l, 0}}, {0.030f, 0.056f, 0.018f}, 8, 3);
        b.transform(mat4(1));
    }
}

// Walls of jawbones set chin down into one another, as at Mezhyrich; a roof of skins held by tusks.
void boneHouse(MeshBuilder& b) {
    const Dome d{1.22f, 1.62f, 0.62f, 2.10f, 11};
    lining(b, d, 0.36f, 1.0f, 0.06f);
    uint32_t seed = 1201;
    for (const auto& [y, n, lift] : {std::tuple{1.05f, 9, 0.014f}, std::tuple{1.62f, 6, 0.046f}})
        for (int k = 0; k < n; ++k, seed += 3) {
            const float a = kTau * (static_cast<float>(k) + 0.4f * hash01(seed)) / static_cast<float>(n) + y;
            const bool fur = hash01(seed + 1) < 0.4f;
            pelt(b, dome(d, a), {{0, y}, {0.42f, 0.44f}, jitter(seed, 0.12f), lift + 0.008f * static_cast<float>(k % 2), fur ? furTone(seed) : hideTone(seed), seed, !fur && k % 3 == 1 ? 0.75f : 0.0f, fur});
        }
    for (int row = 0; row < 4; ++row)
        for (int k = 0; k < 21; ++k) {
            const uint32_t h = static_cast<uint32_t>(row * 31 + k * 3);
            const float a = kTau * (static_cast<float>(k) + 0.5f * static_cast<float>(row % 2) + jitter(h, 0.06f)) / 21, y = -0.04f + 0.200f * static_cast<float>(row), r = 1.40f - 0.035f * static_cast<float>(row);
            if (fromDoor(a) < 0.40f) continue;
            constexpr uint32_t tones[] = {0xc9bc9c, 0xb8a986, 0xd2c7ab, 0xa89a7a};
            jaw(b, glm::rotate(stood(polar(a, r, y), polar(a, 1, 0), 1.02f + jitter(h + 1, 0.08f), -0.10f), jitter(h + 2, 0.10f), vec3(0, 0, 1)), tones[h % 4]);
        }
    for (int k = 0; k < 8; ++k) {       // tusks and long bones weigh the roof down
        const float a = kPi / 4 + 0.62f + static_cast<float>(k) * (kTau - 1.24f) / 7;
        const Chart c = dome(d, a);
        std::vector<vec3> line;
        for (const float y : {0.72f, 1.02f, 1.34f, 1.66f, 1.92f}) { const vec2 p(0.10f * std::sin(y * 2.4f) * (k % 2 ? 1.0f : -1.0f), y); line.push_back(c(p) + outward(c, p) * 0.10f); }
        tusk(b, line, 0.064f);
    }
    for (uint32_t k = 0; k < 5; ++k) { const vec3 p = polar(static_cast<float>(k) * 1.3f, 0.26f, 1.66f); longBone(b, p - polar(static_cast<float>(k) * 1.3f + 1.2f, 0.24f, 0), p + polar(static_cast<float>(k) * 1.3f + 1.2f, 0.24f, 0), 0.034f); }
    // a doorway of two great tusks, a skull at either foot and one above
    b.of(Matter::Plain).color(kDark).flat(true);
    b.quad(kOut * 1.26f - kSide * 0.42f - vec3(0, 0.1f, 0), kOut * 1.26f + kSide * 0.42f - vec3(0, 0.1f, 0), kOut * 1.20f + kSide * 0.36f + vec3(0, 0.95f, 0), kOut * 1.20f - kSide * 0.36f + vec3(0, 0.95f, 0));
    b.flat(false);
    for (float side : {-1.0f, 1.0f}) {
        tusk(b, {kOut * 1.40f + kSide * (side * 0.44f) - vec3(0, 0.12f, 0), kOut * 1.56f + kSide * (side * 0.62f) + vec3(0, 0.38f, 0), kOut * 1.56f + kSide * (side * 0.58f) + vec3(0, 0.88f, 0), kOut * 1.42f + kSide * (side * 0.28f) + vec3(0, 1.24f, 0), kOut * 1.32f - kSide * (side * 0.10f) + vec3(0, 1.36f, 0)}, 0.098f);
        skull(b, Head::Mammoth, stood(kOut * 1.38f + kSide * (side * 0.86f) + vec3(0, 0.26f, 0), kOut + kSide * (side * 0.35f), 0.86f));
    }
    skull(b, Head::Mammoth, stood(kOut * 1.18f + vec3(0, 1.42f, 0), kOut + vec3(0, 0.1f, 0), 0.80f, 0.10f));
    painted(b, dome(d, kPi / 4 + 1.00f), {0, 1.16f}, 0.46f, engine::GlHand, 0.1f, 0.062f);
    painted(b, dome(d, kPi / 4 - 1.00f), {0, 1.16f}, 0.60f, engine::GlMammoth, 0, 0.062f);
}

// --- work ----------------------------------------------------------------------------------------

void rack(MeshBuilder& b) {
    for (float x : {-0.82f, 0.82f}) {
        const vec3 top(x, kRackBar + 0.05f, 0);
        for (float z : {-0.66f, 0.66f}) pole(b, {x * 1.06f, -0.15f, z}, top + vec3(jitter(static_cast<uint32_t>(x * 7 + z * 19 + 40), 0.05f), 0.30f, -z * 0.20f), 0.044f, 0.024f);
        lashing(b, top + vec3(0, 0.04f, 0), {1, 0, 0}, 0.060f);
        pole(b, {x, kRackBar, -0.52f}, {x, kRackBar, 0.52f}, 0.027f, 0.024f, true);
    }
    for (float z : {-0.42f, 0.0f, 0.42f}) {
        pole(b, {-0.99f, kRackBar + 0.02f, z}, {1.01f, kRackBar + 0.03f, z}, 0.024f, 0.019f);
        for (float x : {-0.82f, 0.82f}) lashing(b, {x, kRackBar + 0.01f, z}, {1, 0, 0}, 0.030f);
    }
    for (int k = 0; k < 3; ++k) strip(b, {0.86f + 0.04f * static_cast<float>(k), kRackBar + 0.26f, 0.02f}, {1.02f + 0.08f * static_cast<float>(k), kRackBar - 0.16f + 0.06f * static_cast<float>(k), 0.06f}, 0.034f, k == 1 ? 0x6f5a45 : 0x9c3a22, k == 1 ? 0.0f : 1.0f);
    pelt(b, lying({0.05f, 0.01f, 0.95f}, 0.2f), {{0, 0}, {0.30f, 0.20f}, 0.0f, 0.015f, hideTone(4), 61, 0.7f});
    rubble(b, {-0.7f, 0.04f, 0.72f}, {0.14f, 0.09f, 0.12f}, 61);
    rubble(b, {0.45f, 0.02f, -0.75f}, {0.11f, 0.08f, 0.10f}, 62);
}

// Half a bar of food: strips of meat and two split fish, hung at kRackBar around the origin's x.
void rackFood(MeshBuilder& b) {
    for (uint32_t k = 0; k < 5; ++k) {
        const uint32_t h = k * 31 + 4;
        const float x = -0.34f + 0.17f * static_cast<float>(k) + jitter(h, 0.02f), len = 0.32f + hash01(h + 1) * 0.22f;
        const vec3 top(x, kRackBar + 0.02f, 0);
        b.wind(0.5f, 0);
        if (k == 1 || k == 3) {
            const vec3 head = top - vec3(0, 0.09f, 0), tail = head - vec3(0.01f, len * 0.78f, 0);
            b.of(Matter::Cord).color(0x4a3626).tube({top, head}, {0.006f, 0.006f}, 4);
            b.of(Matter::Berry).color(0x9c9a86).bough({head, glm::mix(head, tail, 0.18f), glm::mix(head, tail, 0.45f), glm::mix(head, tail, 0.8f), tail}, {0.018f, 0.044f, 0.054f, 0.026f, 0.010f}, 8, 2);
            b.of(Matter::Leaf).color(0x7d7a68).leaflet(tail + vec3(0, 0.01f, 0), tail + vec3(0.06f, -0.10f, 0.01f), {0.016f, 0.012f, 0});
            b.leaflet(tail + vec3(0, 0.01f, 0), tail + vec3(-0.06f, -0.10f, -0.01f), {0.016f, -0.012f, 0});
        } else {
            b.transform(glm::scale(glm::rotate(glm::translate(mat4(1), top), jitter(h + 5, 0.5f), vec3(0, 1, 0)), vec3(1, 1, 0.32f)));
            b.of(Matter::Flesh).color(k == 2 ? 0x5e261e : 0x74352a).bough({{0, 0.025f, 0}, {jitter(h + 2, 0.02f), -len * 0.35f, 0}, {jitter(h + 3, 0.04f), -len * 0.75f, 0.02f}, {jitter(h + 4, 0.05f), -len, 0}}, {0.030f, 0.056f, 0.048f, 0.012f}, 8, 2);
            b.transform(mat4(1));
        }
        b.wind(0, 0);
    }
}

void stockpile(MeshBuilder& b) {
    // a low fence round the back and sides, open towards the eye
    const vec2 posts[] = {{0.9f, 0.55f}, {0.92f, -0.3f}, {0.9f, -0.9f}, {0.1f, -0.93f}, {-0.9f, -0.9f}, {-0.93f, 0}, {-0.9f, 0.9f}, {-0.2f, 0.93f}};
    for (size_t i = 0; i < std::size(posts); ++i) {
        const vec3 p(posts[i].x, 0, posts[i].y);
        const auto h = static_cast<uint32_t>(i);
        pole(b, p - vec3(0, 0.2f, 0), p + vec3(jitter(h + 5, 0.04f), 0.50f + hash01(h + 70) * 0.20f, jitter(h + 6, 0.04f)), 0.050f, 0.034f);
        if (!i) continue;
        const vec3 q(posts[i - 1].x, 0, posts[i - 1].y), way = glm::normalize(p - q) * 0.09f;
        for (float y : {0.17f, 0.38f}) pole(b, q - way + vec3(0, y, 0), p + way + vec3(0, y + 0.03f, 0), 0.022f, 0.018f, false, 6);
        lashing(b, p + vec3(0, 0.40f, 0), {0, 1, 0}, 0.046f);
    }
    for (uint32_t i = 0; i < 5; ++i) {      // split logs that keep the wood dry
        const float z = -0.58f + 0.22f * static_cast<float>(i);
        billet(b, {-0.82f, 0.03f, z + jitter(i, 0.02f)}, {-0.02f + jitter(i + 5, 0.04f), 0.035f, z + 0.03f}, 0.060f, 0.055f, 8);
    }
    pelt(b, lying({0.45f, 0.01f, 0.1f}, 0.15f), {{0, 0}, {0.46f, 0.54f}, 0, 0.015f, hideTone(8), 71, 0.7f});        // a hide for the flint
    pole(b, {-0.92f, -0.2f, 0.92f}, {-0.88f, 1.16f, 0.88f}, 0.030f, 0.016f, true);
    for (int k = 0; k < 4; ++k) strip(b, {-0.885f, 1.08f - 0.04f * static_cast<float>(k), 0.885f}, {-0.76f + 0.07f * static_cast<float>(k), 0.70f - 0.05f * static_cast<float>(k % 2), 0.90f + 0.02f * static_cast<float>(k)}, 0.030f, k % 2 ? 0x6f5a45 : 0x9c3a22, k % 2 ? 0.0f : 1.0f);
    lashing(b, {-0.885f, 1.06f, 0.885f}, {0, 1, 0}, 0.026f);
}

// Contents, centred on their own spot so they can grow with the store.
void pileWood(MeshBuilder& b) {
    constexpr float at[][2] = {{-0.33f, 0.11f}, {-0.11f, 0.10f}, {0.12f, 0.12f}, {0.34f, 0.10f}, {-0.21f, 0.30f}, {0.02f, 0.31f}, {0.24f, 0.30f}, {-0.09f, 0.49f}, {0.13f, 0.50f}};
    for (uint32_t i = 0; i < 9; ++i) {
        const uint32_t h = i * 19 + 80;
        billet(b, {at[i][0] + jitter(h, 0.03f), at[i][1], -0.5f + jitter(h + 1, 0.10f)}, {at[i][0] + jitter(h + 4, 0.03f), at[i][1] + jitter(h + 2, 0.02f), 0.46f + jitter(h + 3, 0.10f)}, 0.098f + 0.016f * hash01(h + 5), 0.090f + 0.016f * hash01(h + 6), 9, i % 3 == 1 ? 0x786552 : 0x5f4e3e);
    }
}

void pileStone(MeshBuilder& b) {
    constexpr float at[][3] = {{-0.20f, 0.08f, 0.20f}, {0.20f, 0.08f, 0.16f}, {0.02f, 0.08f, -0.22f}, {-0.02f, 0.22f, 0.04f}, {0.20f, 0.18f, -0.12f}, {-0.22f, 0.18f, -0.08f}};
    for (uint32_t i = 0; i < 6; ++i) {
        const vec3 p(at[i][0], at[i][1], at[i][2]);
        if (i % 2) nodule(b, p, 0.115f + 0.025f * hash01(i), glm::normalize(vec3(0.6f + jitter(i, 0.5f), 0.7f, 0.6f + jitter(i + 7, 0.5f))), i * 3 + 90);
        else rubble(b, p, {0.17f, 0.12f, 0.15f}, i + 90, 0x9a9182);
    }
    flakes(b, {0, 0.02f, 0.12f}, {0.34f, 0.30f}, 12, 960);
}

// 1x1x1: scaled to whatever is going up.
void scaffold(MeshBuilder& b) {
    constexpr float h = 0.5f;
    const vec3 corners[] = {{h, 0, h}, {h, 0, -h}, {-h, 0, -h}, {-h, 0, h}};
    for (uint32_t i = 0; i < 4; ++i) {
        const vec3 p = corners[i], q = corners[(i + 1) % 4];
        pole(b, p - vec3(0, 0.15f, 0), p * 0.93f + vec3(0, 1.0f + 0.08f * hash01(i + 100), 0), 0.018f, 0.011f, false, 6);
        for (float y : {0.42f, 0.86f}) {
            pole(b, p * 1.02f + vec3(0, y, 0), q * 1.01f + vec3(0, y + 0.03f, 0), 0.010f, 0.009f, true, 5);
            lashing(b, p * 0.96f + vec3(0, y, 0), {0, 1, 0}, 0.018f);
        }
        pole(b, p + vec3(0, 0.05f, 0), q * 0.96f + vec3(0, 0.42f, 0), 0.008f, 0.008f, false, 5);
    }
}

void hideFrame(MeshBuilder& b) {
    const vec3 o = kOut * -0.25f;
    auto at = [&](float x, float y) { return o + kSide * x + vec3(0, y, 0) - kOut * (y * 0.16f); };
    for (float x : {-0.85f, 0.85f}) {
        pole(b, at(x, -0.15f), at(x * 0.97f, 1.64f), 0.046f, 0.030f);
        pole(b, at(x * 1.02f, 1.36f), at(x * 0.95f, -0.05f) - kOut * 0.72f, 0.030f, 0.036f);
        lashing(b, at(x * 0.98f, 1.46f), {0, 1, 0}, 0.054f);
        lashing(b, at(x, 0.21f), {0, 1, 0}, 0.054f);
    }
    pole(b, at(-1.02f, 1.46f), at(1.02f, 1.48f), 0.034f, 0.028f);
    pole(b, at(-0.98f, 0.21f), at(0.98f, 0.20f), 0.032f, 0.026f);
    // the hide itself, its legs and neck pulled out to the poles
    const Chart c = [=](vec2 p) { return o + kSide * p.x + vec3(0, p.y, 0) - kOut * (p.y * 0.16f - 0.03f * std::cos(p.x * 2.2f)); };
    pelt(b, c, {{0, 0.84f}, {0.60f, 0.50f}, 0, 0.0f, 0xb49a74, 17, 0, false, 11});
    painted(b, c, {0.02f, 0.88f}, 0.56f, engine::GlDeer, 0.03f, 0.020f);
    painted(b, c, {-0.30f, 0.52f}, 0.22f, engine::GlHand, 0.2f, 0.020f);
    for (const vec4 l : {vec4(-0.52f, 1.22f, -0.60f, 1.46f), vec4(0.52f, 1.22f, 0.60f, 1.46f), vec4(-0.58f, 1.10f, -0.84f, 1.18f), vec4(0.58f, 1.10f, 0.84f, 1.18f), vec4(-0.12f, 1.34f, -0.16f, 1.46f), vec4(0.12f, 1.34f, 0.16f, 1.46f),
                         vec4(-0.52f, 0.44f, -0.60f, 0.21f), vec4(0.52f, 0.44f, 0.60f, 0.21f), vec4(-0.58f, 0.56f, -0.84f, 0.48f), vec4(0.58f, 0.56f, 0.84f, 0.48f), vec4(-0.44f, 0.84f, -0.84f, 0.84f), vec4(0.44f, 0.84f, 0.84f, 0.84f), vec4(-0.10f, 0.36f, -0.14f, 0.21f), vec4(0.14f, 0.36f, 0.20f, 0.21f)})
        cord(b, {at(l.x, l.y), at((l.x + l.z) * 0.5f, (l.y + l.w) * 0.5f), at(l.z, l.w)}, 0.0075f, 0x6b543e);
    // one more pegged out on the ground, hair down, and the scraper left on it
    const vec3 g = kOut * 0.55f + kSide * 0.1f;
    pelt(b, lying(g + vec3(0, 0.01f, 0), -kPi / 4), {{0, 0}, {0.46f, 0.34f}, 0, 0.015f, 0xa98e6c, 31});
    for (uint32_t k = 0; k < 8; ++k) {
        const vec3 p = g + polar(kTau * static_cast<float>(k) / 8 + 0.3f, 0.45f, 0);
        b.of(Matter::Bone).color(0xcfc3a4).tube({p - vec3(0, 0.05f, 0), p + vec3(0.012f, 0.085f, 0)}, {0.010f, 0.015f}, 6);
    }
    nodule(b, g + vec3(0.06f, 0.05f, 0.02f), 0.048f, {0, 1, 0.2f}, 33);
}

void workshop(MeshBuilder& b) {
    // a windbreak of skins leaning over the knapper, open towards the eye
    const vec3 a0(-0.95f, 1.32f, 0.45f), a1(0.45f, 1.32f, -0.95f), g0(-1.02f, -0.02f, 0.12f), g1(0.12f, -0.02f, -1.02f);
    const Chart unit = draped(a0, a1, g0, g1, -0.05f), c = [=](vec2 p) { return unit({p.x / 1.80f, p.y / 1.38f}); };
    for (int k = 0; k < 4; ++k) pelt(b, c, {{-0.62f + 0.42f * static_cast<float>(k), 0.52f}, {0.29f, 0.54f}, 0.05f * static_cast<float>(k % 2 ? 1 : -1), 0.010f * static_cast<float>(k % 2), hideTone(static_cast<uint32_t>(k) + 20), static_cast<uint32_t>(k) + 21, k == 2 ? 0.8f : 0.0f});
    for (int k = 0; k < 3; ++k) pelt(b, c, {{-0.52f + 0.52f * static_cast<float>(k), 1.02f}, {0.32f, 0.36f}, 0.08f * static_cast<float>(k - 1), 0.034f + 0.008f * static_cast<float>(k % 2), k == 1 ? furTone(3) : hideTone(static_cast<uint32_t>(k) + 31), static_cast<uint32_t>(k) + 41, k == 0 ? 0.7f : 0.0f, k == 1});
    painted(b, c, {-0.30f, 0.62f}, 0.40f, engine::GlHand, 0.1f, 0.055f);
    painted(b, c, {0.36f, 0.58f}, 0.46f, engine::GlBison, -0.05f, 0.055f);
    pole(b, {-0.90f, -0.12f, 0.52f}, a0 + vec3(0, 0.24f, 0), 0.040f, 0.026f);
    pole(b, {0.52f, -0.12f, -0.90f}, a1 + vec3(0, 0.24f, 0), 0.040f, 0.026f);
    pole(b, a0 - vec3(0.12f, -0.03f, -0.12f), a1 + vec3(0.12f, 0.03f, -0.12f), 0.030f, 0.026f);
    lashing(b, a0 + vec3(0, 0.03f, 0), {0, 1, 0}, 0.046f);
    lashing(b, a1 + vec3(0, 0.03f, 0), {0, 1, 0}, 0.046f);
    // the anvil stone, a core, and a hundred years of chips
    stone(b, {{0.05f, 0.09f, 0.05f}, {0.32f, 0.19f, 0.27f}, 0.5f, 0.05f, 0.020f, 10, 0, 0.012f, 0x978d7f, 41}, 0.045f);
    nodule(b, {0.03f, 0.34f, 0.04f}, 0.100f, {0.5f, 0.6f, 0.6f}, 42);
    nodule(b, {0.48f, 0.06f, 0.22f}, 0.095f, {0.2f, 0.9f, 0.3f}, 43);
    nodule(b, {0.30f, 0.05f, 0.62f}, 0.075f, {0.8f, 0.5f, 0.3f}, 44);
    rubble(b, {-0.12f, 0.30f, 0.12f}, {0.050f, 0.040f, 0.045f}, 45, 0xa59a88);
    flakes(b, {0.36f, 0, 0.42f}, {0.44f, 0.42f}, 34, 300);
    // heaped bones and antlers
    for (uint32_t k = 0; k < 7; ++k) {
        const uint32_t h = k * 13 + 400;
        const vec3 at(-0.50f + jitter(h, 0.18f), 0.04f + 0.045f * static_cast<float>(k % 3), 0.72f + jitter(h + 1, 0.14f)), d = polar(static_cast<float>(k) * 1.1f, 0.19f, 0.01f);
        longBone(b, at - d, at + d, 0.027f + 0.010f * hash01(h + 2), k % 3 ? 0xcfc3a4 : 0xb3a482);
    }
    antler(b, stood({0.78f, 0.02f, -0.36f}, kOut, 0.80f), 1, 1);
    antler(b, glm::rotate(stood({0.74f, 0.06f, -0.12f}, kSide, 0.72f), 1.2f, vec3(0, 0, 1)), -1, 1);
    skull(b, Head::Horse, stood({-0.22f, 0.09f, 0.86f}, kOut + vec3(0.6f, 0, -0.2f), 0.9f, 0.15f));
}

void spiritPole(MeshBuilder& b) {
    b.of(Matter::Wood).color(0x7a6654).bough({{0, -0.3f, 0}, {0.02f, 0.5f, 0}, {-0.01f, 1.1f, 0}, {0, 1.78f, 0}}, {0.118f, 0.102f, 0.090f, 0.066f}, 11, 4);
    for (float y : {0.36f, 0.66f, 0.96f, 1.26f}) b.of(Matter::Cord).color(0x9c3a22).team(1).tube({{0.008f, y - 0.03f, 0}, {0.008f, y, 0}, {0.006f, y + 0.03f, 0}}, {0.110f - 0.014f * y, 0.118f - 0.014f * y, 0.108f - 0.014f * y}, 13);
    b.team(0);
    const vec3 head(0, 1.88f, 0);
    skull(b, Head::Bear, stood(head, kOut, 1.35f, 0.10f));      // the bear watches
    for (float side : {-1.0f, 1.0f}) {
        antler(b, stood(head + kSide * (side * 0.09f) + vec3(0, 0.05f, 0) - kOut * 0.08f, kOut, 0.80f), side, 1);
        const vec3 t = kSide * (side * 0.10f) + vec3(0, 1.62f, 0);      // a fur hangs at either side
        const Chart c = facing(t + kSide * (side * 0.10f) - vec3(0, 0.30f, 0) + kOut * 0.03f, kOut);
        pelt(b, c, {{0, 0}, {0.115f, 0.34f}, side * 0.10f, 0.01f, side > 0 ? 0x6e5b49u : 0x9d9486u, side > 0 ? 5u : 6u, 0, true, 6});
        for (int k = 0; k < 3; ++k) strip(b, t + kSide * (side * (0.02f + 0.05f * static_cast<float>(k))) + kOut * 0.10f, t + kSide * (side * (0.06f + 0.08f * static_cast<float>(k))) + kOut * 0.13f - vec3(0, 0.34f + 0.08f * static_cast<float>(k), 0), 0.022f, k == 1 ? 0xd8ceb6 : 0x9c3a22, k == 1 ? 0.0f : 1.0f);
    }
    lashing(b, {0, 1.66f, 0}, {0, 1, 0}, 0.086f);
    ring(b, 9, 0.33f, {0.085f, 0.070f, 0.080f}, 1200);
    skull(b, Head::Horse, stood(kOut * 0.44f + kSide * 0.12f + vec3(0, 0.07f, 0), kOut + kSide * 0.3f, 0.85f, 0.15f));
    longBone(b, kOut * 0.46f - kSide * 0.22f + vec3(0, 0.03f, 0), kOut * 0.60f - kSide * 0.06f + vec3(0, 0.03f, 0), 0.020f);
}

// A sapling bent down over a hare's path, held by a peg, with a loop of sinew hanging from its tip.
void snareFrame(MeshBuilder& b) {
    b.of(Matter::Bark).color(0x7a6450).bough({{-0.38f, -0.2f, -0.3f}, {-0.42f, 0.4f, -0.33f}, {-0.32f, 0.80f, -0.23f}, {-0.06f, 0.96f, 0}, {0.18f, 0.86f, 0.18f}}, {0.030f, 0.026f, 0.020f, 0.013f, 0.007f}, 7, 4);
    for (float d : {-1.0f, 1.0f}) pole(b, {0.2f + d * 0.17f, -0.12f, 0.2f - d * 0.17f}, {0.2f + d * 0.16f, 0.44f, 0.2f - d * 0.16f}, 0.019f, 0.013f, false, 6);
    pole(b, {0.02f, 0.4f, 0.38f}, {0.38f, 0.4f, 0.02f}, 0.011f, 0.010f, true, 5);
    b.of(Matter::Cord).color(0xc4b088).tube({{0.18f, 0.86f, 0.18f}, {0.2f, 0.4f, 0.2f}}, {0.006f, 0.006f}, 4);
    std::vector<vec3> loop;
    for (int i = 0; i <= 16; ++i) {
        const float a = kTau * static_cast<float>(i) / 16, r = 0.12f * std::sin(a);
        loop.push_back({0.2f + r * 0.7071f, 0.27f + 0.13f * std::cos(a), 0.2f - r * 0.7071f});
    }
    b.tube(loop, std::vector<float>(loop.size(), 0.0065f), 4);
    strip(b, {-0.32f, 0.80f, -0.23f}, {-0.42f, 0.54f, -0.12f}, 0.030f, 0x9c3a22, 1);
    lashing(b, {-0.32f, 0.80f, -0.23f}, {0.5f, 0.6f, 0.4f}, 0.021f);
}

void hare(MeshBuilder& b) {         // hanging by the neck: long, limp, ears back
    Clay k;
    k.melt(0.035f);
    k.color(vec3(1)), k.ball({0, -0.33f, -0.005f}, {0.066f, 0.150f, 0.075f});
    k.ball({0, -0.45f, -0.02f}, {0.074f, 0.095f, 0.080f});
    k.ball({0, -0.215f, 0.005f}, {0.050f, 0.070f, 0.055f});
    k.limb({0, -0.17f, 0.0f}, {0, -0.09f, 0.01f}, 0.032f, 0.030f);
    k.ball({0, -0.060f, 0.030f}, {0.036f, 0.042f, 0.058f});
    k.melt(0.018f);
    k.both([&] {
        k.limb({0.020f, -0.030f, 0.0f}, {0.034f, 0.090f, -0.055f}, 0.013f, 0.010f);
        k.limb({0.036f, -0.22f, 0.035f}, {0.040f, -0.40f, 0.070f}, 0.021f, 0.013f);
        k.limb({0.046f, -0.48f, 0.0f}, {0.052f, -0.62f, 0.045f}, 0.034f, 0.018f), k.limb({0.052f, -0.62f, 0.045f}, {0.050f, -0.76f, 0.030f}, 0.018f, 0.014f);
    });
    k.ball({0, -0.52f, -0.085f}, {0.030f, 0.034f, 0.030f});
    b.of(Matter::Pelt).color(0xa88c68);
    carve(b, [&](vec3 p) { return k.dist(p); }, {-0.13f, -0.80f, -0.16f}, {0.13f, 0.13f, 0.16f}, 0.0145f, [](vec3 p, vec3) {
        const float pale = std::max(glm::smoothstep(0.02f, 0.06f, p.z) * glm::smoothstep(-0.20f, -0.30f, p.y) * glm::smoothstep(0.05f, 0.02f, std::abs(p.x)), glm::smoothstep(-0.085f, -0.105f, p.z) * glm::smoothstep(-0.45f, -0.50f, p.y));
        return glm::mix(vec3(1), vec3(1.42f, 1.55f, 1.85f), pale) * (p.y > 0.055f ? 0.45f : 1.0f);
    });
}

// --- the cave ------------------------------------------------------------------------------------

// A shoulder of rock with a hole in it. Local axes: f out of the mouth, s along the face.
vec3 inCave(float f, float s, float y) { return kOut * f + kSide * s + vec3(0, y, 0); }

struct Shoulder {
    std::vector<Rock> rocks;
    Shoulder() {
        const Stone all[] = {{inCave(-0.70f, 0.05f, 0.50f), {1.28f, 1.60f, 1.30f}, 0.5f, 0.04f, 0.030f, 13, 0.045f, 0.040f, 0, 71},
                             {inCave(-0.10f, -1.18f, 0.35f), {0.72f, 1.02f, 0.80f}, 0.9f, 0.06f, 0.024f, 11, 0.036f, 0.030f, 0, 72},
                             {inCave(-0.02f, 1.20f, 0.45f), {0.74f, 1.20f, 0.78f}, 0.2f, -0.05f, 0.024f, 11, 0.036f, 0.030f, 0, 73},
                             {inCave(0.34f, 0.02f, 1.52f), {0.62f, 0.40f, 1.00f}, kPi / 4 + 0.05f, 0.06f, 0.020f, 10, 0.024f, 0.020f, 0, 74},        // the brow
                             {inCave(-0.55f, 0.35f, 2.02f), {0.70f, 0.34f, 0.80f}, 0.7f, 0.10f, 0.020f, 10, 0.024f, 0.022f, 0, 75}};
        for (const Stone& s : all) rocks.emplace_back(s);
    }
    static float hollow(vec3 p) {       // below 0 inside the passage: an arch, narrowing as it goes in
        const float f = glm::dot(p, kOut), s = glm::dot(p, kSide), in = glm::clamp((1.1f - f) / 1.4f, 0.0f, 1.0f);
        const vec2 half(0.76f - 0.22f * in, 1.22f - 0.30f * in);
        const float arch = (glm::length(vec2(s + 0.06f * std::sin(p.y * 5), std::max(p.y - 0.10f, 0.0f)) / half) - 1) * half.x;
        return std::max(arch + 0.05f * lumps(p * 1.6f, 7), -(f + 0.45f));
    }
    float operator()(vec3 p) const {
        float hard = 1e3f, sum = 0;
        float d[5];
        for (size_t i = 0; i < rocks.size(); ++i) hard = std::min(hard, d[i] = rocks[i](p));
        for (const float e : d) sum += std::exp((hard - e) / 0.045f);
        const float body = hard - std::log(sum) * 0.045f, gap = -hollow(p), k = 0.05f, h = std::max(k - std::abs(body - gap), 0.0f) / k;
        return std::max(body, gap) + h * h * k * 0.25f;
    }
};

void cave(MeshBuilder& b) {
    const Shoulder rock;
    b.of(Matter::Rock).color(0x877f73);
    carve(b, rock, {-2.0f, -0.35f, -2.0f}, {2.0f, 2.5f, 2.0f}, 0.072f, [](vec3 p, vec3) {
        const float f = glm::dot(p, kOut), inside = glm::smoothstep(0.10f, -0.06f, Shoulder::hollow(p)) ;
        const float soot = inside * glm::smoothstep(0.7f, 1.3f, p.y);
        return glm::mix(vec3(1), vec3(0.10f, 0.075f, 0.060f), glm::clamp(inside * glm::smoothstep(1.05f, 0.35f, f) + 0.45f * soot, 0.0f, 1.0f));
    });
    b.of(Matter::Earth).color(0x33271f);        // trodden black by all who lived here
    sheet(b, 8, 8, [](float u, float v) { return inCave(glm::mix(-0.5f, 1.28f, v), (u * 2 - 1) * glm::mix(0.6f, 0.92f, v), 0.035f - 0.05f * v * v); }, [](float, float v) { return vec4(vec3(0.12f + 0.88f * v * v), 0); }, 0.02f);
    for (uint32_t i = 0; i < 7; ++i) {      // stone teeth
        const float s = -0.52f + 0.17f * static_cast<float>(i) + jitter(i, 0.05f), top = 1.24f - 0.42f * s * s, l = 0.10f + 0.22f * hash01(i + 3);
        b.of(Matter::Rock).color(0x6f665b).bough({inCave(0.62f + 0.1f * hash01(i + 9), s, top + 0.10f), inCave(0.62f + 0.1f * hash01(i + 9), s + 0.01f, top - l * 0.4f), inCave(0.63f + 0.1f * hash01(i + 9), s, top - l)}, {0.050f, 0.026f, 0.004f}, 7, 2);
    }
    stone(b, {inCave(1.28f, -1.00f, 0.06f), {0.26f, 0.19f, 0.24f}, 0.4f, 0.1f, 0.020f, 10, 0.008f, 0.012f, 0x928a7d, 78}, 0.046f);
    stone(b, {inCave(1.34f, 1.06f, 0.07f), {0.30f, 0.22f, 0.25f}, 1.1f, -0.1f, 0.020f, 10, 0.008f, 0.012f, 0x857d71, 79}, 0.046f);
    rubble(b, inCave(1.48f, 0.72f, 0.02f), {0.15f, 0.11f, 0.13f}, 80);
    rubble(b, inCave(1.10f, -0.74f, 0.02f), {0.11f, 0.08f, 0.10f}, 81, 0x9a9082);
    rubble(b, inCave(1.56f, -0.55f, 0.01f), {0.08f, 0.05f, 0.07f}, 82);
    longBone(b, inCave(1.20f, -0.46f, 0.04f), inCave(1.30f, -0.20f, 0.045f), 0.026f);
    longBone(b, inCave(1.36f, 0.20f, 0.035f), inCave(1.20f, 0.40f, 0.04f), 0.022f, 0xb3a482);
    skull(b, Head::Bear, stood(inCave(1.12f, 0.58f, 0.10f), kOut - kSide * 0.5f, 0.95f, 0.1f));
}

void cavePaint(MeshBuilder& b) {
    const Shoulder rock;
    const Chart face = against(facing(kOut * 1.9f, kOut + vec3(0, 0.02f, 0)), -kOut, rock);
    struct Mark { float x, y, size; int glyph; float turn; };
    for (const Mark& k : {Mark{-1.16f, 0.98f, 0.46f, engine::GlHand, 0.1f}, Mark{-1.22f, 0.50f, 0.42f, engine::GlHandPrint2, -0.15f}, Mark{1.18f, 1.10f, 0.48f, engine::GlHand, -0.1f}, Mark{1.28f, 0.60f, 0.40f, engine::GlHandPrint2, 0.2f},
                          Mark{-0.46f, 1.62f, 0.62f, engine::GlMammoth, 0.06f}, Mark{0.18f, 1.66f, 0.54f, engine::GlBison, -0.05f}, Mark{0.72f, 1.54f, 0.40f, engine::GlHand, -0.2f}})
        painted(b, face, {k.x, k.y}, k.size, k.glyph, k.turn, 0.022f);
}

}  // namespace

void sculptCamp(Models& m) {
    struct Shape { M id; void (*sculpt)(MeshBuilder&); };
    constexpr Shape shapes[] = {
        {M::HearthStones, hearthStones}, {M::HearthLogs, hearthLogs}, {M::HearthTotem, totem}, {M::HearthTent, leanTo}, {M::Hut, hut},
        {M::Rack, rack}, {M::RackFood, rackFood}, {M::Stockpile, stockpile}, {M::PileWood, pileWood}, {M::PileStone, pileStone}, {M::Lodge, lodge},
        {M::CampStones, campStones}, {M::Flame, flame}, {M::Cave, cave}, {M::CavePaint, cavePaint}, {M::HideFrame, hideFrame},
        {M::Workshop, workshop}, {M::Smokehouse, smokehouse}, {M::BoneHouse, boneHouse}, {M::SpiritPole, spiritPole}, {M::SnareFrame, snareFrame},
        {M::Hare, hare}, {M::Scaffold, scaffold}, {M::SleepFur, sleepFur}, {M::SleepCoverR, sleepCoverR}, {M::SleepCoverL, sleepCoverL}};
    std::array<MeshBuilder, std::size(shapes)> made;
    std::array<engine::MeshRange, std::size(shapes)> range;
    engine::manyHands(made.size(), [&](size_t i) { shapes[i].sculpt(made[i]), range[i] = made[i].finish(); });
    for (size_t i = 0; i < made.size(); ++i) range[i].first += m.builder.append(made[i]), m.range[static_cast<size_t>(shapes[i].id)] = range[i];
}

}  // namespace game
