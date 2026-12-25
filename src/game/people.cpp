// The people of the tribe: their sculpture, every way they move, and the things they hold.
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <string_view>
#include <unordered_map>
#include "game/parts.h"

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();

constexpr uint32_t kHideDark = 0x6e4a30, kFur = 0x60442f, kBone = 0xe6dabb, kWood = 0x85603a, kStone = 0x8a8378,
                   kStoneDark = 0x655f58, kFlint = 0x55545c, kInk = 0x1c120d, kEye = 0xf2e9cf, kOchre = 0xa84222;

// Parts painted pure "dye" take the instance's colour: each person's own skin, hide, hair or tribe pigment.
constexpr uint32_t kDye = 0xffffff;
// Dark skin, dark hair and brown eyes: so the oldest genomes of our kind in Europe have it, see docs/HISTORY.md. What is red in the hair is ochre.
constexpr uint32_t kSkinTones[] = {0x633c27, 0x563321, 0x684129, 0x46291a, 0x5e3a26, 0x4e3022};
constexpr uint32_t kHideTones[] = {0x8f7350, 0xa3906c, 0x7c5238, 0x86694a};
constexpr uint32_t kPeltTones[] = {0x5b4634, 0x463a31, 0x6d5338, 0x3b322d, 0x77644e};
constexpr uint32_t kHairTones[] = {0x33241b, 0x2a1d17, 0x3d2a1e, 0x241b18, 0x50281a, 0x30221b};
constexpr uint32_t kGreyTones[] = {0x77726b, 0x8b867e, 0x5c5751};
constexpr uint32_t kEyeTones[] = {0x452811, 0x38200e, 0x523318, 0x2c190c};
constexpr float kBigness = 1.04f;  // people are drawn a little larger than life so they read first
constexpr float kTall = 1.22f;     // poses are struck in a stocky frame, then drawn out to a grown body's height

vec4 dye(uint32_t rgb) { return {static_cast<float>(rgb >> 16 & 255) / 255, static_cast<float>(rgb >> 8 & 255) / 255, static_cast<float>(rgb & 255) / 255, 1}; }
template <size_t N> vec4 pick(const uint32_t (&tones)[N], uint32_t seed) { return dye(tones[static_cast<size_t>(engine::hash01(seed) * N)]); }

// --- posture ---------------------------------------------------------------------------------

enum Side { R = 0, L = 1 };  // facing +Z, the right hand is at -x

// Joint positions in body space, plus the one tool that may be in the hands.
struct Pose {
    vec3 hips{0, 0.39f, 0};
    float lean = 0.06f, twist = 0, roll = 0;            // the trunk: forwards, turned, sideways
    float nod = 0, look = 0, tilt = 0;                  // the head: down, turned, cocked
    vec3 hand[2] = {{-0.17f, 0.36f, 0.04f}, {0.17f, 0.36f, 0.04f}};
    vec3 foot[2] = {{-0.085f, 0.05f, 0}, {0.085f, 0.05f, 0}};
    vec3 grip{0}, shaft{0, 1, 0}, edge{0, 0, 1};        // where the tool is held and how
    vec3 root{0};                                       // the whole body stepped towards its work
    float curl[2] = {0.12f, 0.12f};                     // the fingers: -1 a flat hand, 0 at rest, 1 a fist
};

Pose blendPose(const Pose& a, const Pose& b, float t) {
    auto v = [t](vec3 x, vec3 y) { return glm::mix(x, y, t); };
    auto f = [t](float x, float y) { return glm::mix(x, y, t); };
    Pose p;
    p.hips = v(a.hips, b.hips);
    p.lean = f(a.lean, b.lean), p.twist = f(a.twist, b.twist), p.roll = f(a.roll, b.roll);
    p.nod = f(a.nod, b.nod), p.look = f(a.look, b.look), p.tilt = f(a.tilt, b.tilt);
    for (int s = 0; s < 2; ++s) p.hand[s] = v(a.hand[s], b.hand[s]), p.foot[s] = v(a.foot[s], b.foot[s]), p.curl[s] = f(a.curl[s], b.curl[s]);
    p.grip = v(a.grip, b.grip), p.shaft = v(a.shaft, b.shaft), p.edge = v(a.edge, b.edge);
    p.root = v(a.root, b.root);
    return p;
}

// One drawing in an action: where things are at a given tick, and how to get there.
struct Key {
    float t;
    float ease;  // < 0 settles in, 0 smooth, > 0 winds up and snaps
    Pose p;
};

Pose sample(const std::vector<Key>& keys, float t) {
    size_t i = 1;
    while (i + 1 < keys.size() && keys[i].t < t) ++i;
    const Key &a = keys[i - 1], &b = keys[i];
    float u = glm::clamp((t - a.t) / std::max(b.t - a.t, 1e-3f), 0.0f, 1.0f);
    u = b.ease > 0 ? std::pow(u, 1 + 2 * b.ease) : b.ease < 0 ? 1 - std::pow(1 - u, 1 - 2 * b.ease) : smooth01(u);
    return blendPose(a.p, b.p, u);
}

void squat(Pose& p, float hipY, float spread = 0.11f, float stagger = 0.07f) {
    p.hips.y = hipY;
    p.foot[R] = {-spread, 0.05f, -stagger};
    p.foot[L] = {spread, 0.05f, stagger};
}

void kneel(Pose& p) {
    p.hips = {0, 0.23f, -0.04f};
    p.foot[R] = {-0.1f, 0.04f, -0.27f};
    p.foot[L] = {0.12f, 0.05f, 0.14f};
}

// A sideways felling stroke. `hit` is where the blade must bite, `u` the tick within the stroke.
Pose chopTree(float u, float s, float c, vec3 hit) {
    Pose rest;
    squat(rest, 0.37f, 0.13f, 0.11f);
    rest.lean = 0.16f;
    rest.grip = {-0.1f, 0.46f, 0.2f};
    rest.shaft = {-0.2f, 0.55f, 0.75f};
    rest.edge = {1, 0, 0};
    Pose wind = rest;
    wind.twist = -0.85f, wind.lean = -0.04f, wind.look = 0.55f, wind.root = {0, 0, -0.04f};
    wind.grip = {-0.27f, 0.6f, -0.02f};
    wind.shaft = {-0.75f, 0.4f, -0.55f};
    wind.edge = {0.55f, 0, -0.75f};
    Pose coil = wind;
    coil.twist = -1.0f, coil.lean = -0.1f, coil.hips.y = 0.385f;
    coil.grip = {-0.29f, 0.63f, -0.05f};
    coil.shaft = {-0.6f, 0.45f, -0.7f};
    Pose bite = rest;
    bite.twist = 0.3f, bite.lean = 0.46f, bite.look = -0.1f, bite.nod = 0.12f, bite.root = {0, 0, 0.05f};
    squat(bite, 0.3f, 0.13f, 0.13f);
    bite.shaft = glm::normalize(vec3(0.12f, -0.03f, 1));
    bite.edge = {1, 0, -0.12f};
    bite.grip = hit - bite.shaft * 0.385f - vec3(0.1f, 0, 0) - bite.root;
    Pose deeper = bite;
    deeper.twist = 0.38f, deeper.lean = 0.5f, deeper.grip += vec3(0.02f, -0.012f, 0);
    Pose wrench = bite;
    wrench.twist = -0.05f, wrench.lean = 0.1f, wrench.nod = 0;
    wrench.grip = glm::mix(bite.grip, rest.grip, 0.6f) + vec3(-0.08f, 0.03f, -0.03f);
    wrench.shaft = {-0.25f, 0.2f, 0.95f};
    Pose p = sample({{0, 0, rest}, {s - 6, -0.4f, wind}, {s - 3, 0, coil}, {s, 0.7f, bite}, {s + 1.5f, -1, deeper},
                     {s + 4, 0, bite}, {s + 7, 0.3f, wrench}, {c, 0, rest}}, u);
    if (u > s && u < s + 4) {  // the haft rings in the hands
        const float k = std::sin(u * 9) * 0.014f * (1 - (u - s) / 4);
        p.grip.y += k, p.lean += k * 1.5f, p.tilt += k * 3;
    }
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip + p.shaft * 0.1f;
    p.hand[L] = p.grip - p.shaft * 0.04f;
    return p;
}

// Splitting and lopping the fallen trunk: up over the head and down.
Pose chopLog(float u, float s, float c, vec3 hit) {
    Pose rest;
    squat(rest, 0.36f, 0.14f, 0.08f);
    rest.lean = 0.2f, rest.nod = 0.2f;
    rest.grip = {0, 0.43f, 0.22f};
    rest.shaft = {0, 0.4f, 0.9f};
    rest.edge = {0, -0.9f, 0.4f};
    Pose high = rest;
    high.lean = -0.24f, high.nod = -0.15f, high.hips.y = 0.4f;
    high.grip = {-0.13f, 0.96f, -0.02f};
    high.shaft = {-0.45f, 0.3f, -0.85f};
    high.edge = {0, 0.97f, 0.25f};
    Pose top = high;
    top.lean = -0.32f, top.grip.z = -0.07f, top.shaft = {-0.5f, -0.05f, -0.87f};
    Pose bite = rest;
    squat(bite, 0.29f, 0.15f, 0.08f);
    bite.lean = 0.55f, bite.nod = 0.25f;
    bite.shaft = glm::normalize(vec3(0, -0.45f, 0.9f));
    bite.edge = {0, -0.9f, -0.45f};
    bite.grip = hit + vec3(0, 0.13f, 0) - bite.shaft * 0.39f;
    Pose follow = bite;
    follow.lean = 0.62f, follow.hips.y = 0.27f;
    Pose p = sample({{0, 0, rest}, {s - 6, -0.4f, high}, {s - 3, 0, top}, {s, 0.8f, bite}, {s + 1.5f, -1, follow},
                     {s + 5, 0, bite}, {c, 0, rest}}, u);
    if (u > s && u < s + 3) p.grip.y += std::sin(u * 9) * 0.01f;
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip + p.shaft * 0.08f;
    p.hand[L] = p.grip - p.shaft * 0.04f;
    return p;
}

// Both hands busy in the bush in turn, each fistful dropped into the basket at the belly.
Pose pickBerries(float u, float s, float c, float near) {
    Pose p;
    squat(p, 0.35f, 0.11f, 0.06f);
    p.lean = 0.26f, p.nod = 0.18f;
    const vec3 basket(0.02f, 0.45f, 0.2f);
    for (int h = 0; h < 2; ++h) {
        const float phase = glm::fract((u - s) / c + (h == R ? 0.0f : 0.5f));
        const float out = smooth01(1 - std::abs(phase > 0.5f ? phase - 1 : phase) * 2.6f);
        const float x = h == R ? -1.0f : 1.0f;
        const vec3 bush(0.13f * x + 0.03f * std::sin(u * 0.7f), 0.44f + 0.08f * x * std::sin(u * 0.24f), near);
        p.hand[h] = glm::mix(basket + vec3(0.07f * x, 0.03f, 0), bush, out);
        p.hand[h].y += std::sin(out * kPi) * 0.06f - (out > 0.96f ? 0.025f : 0.0f);
        p.twist += -0.22f * x * out;
        p.lean += 0.08f * out;
    }
    p.look = p.twist * 0.6f;
    p.grip = basket;
    return p;
}

// Kneeling over the core: the hammerstone rises and cracks down.
Pose knap(float u, float s, float c) {
    Pose rest;
    kneel(rest);
    rest.lean = 0.3f, rest.nod = 0.35f;
    rest.hand[L] = {0.08f, 0.21f, 0.27f};
    rest.hand[R] = {-0.12f, 0.33f, 0.2f};
    Pose up = rest;
    up.lean = 0.14f, up.twist = -0.3f, up.nod = 0.2f;
    up.hand[R] = {-0.27f, 0.66f, 0.04f};
    Pose hit = rest;
    hit.lean = 0.44f, hit.twist = 0.12f, hit.nod = 0.45f;
    hit.hand[R] = {0.03f, 0.27f, 0.3f};
    Pose bounce = hit;
    bounce.hand[R] = {-0.03f, 0.33f, 0.27f};
    Pose turn = rest;  // turns the lump to find the next edge
    turn.hand[L] = {0.05f, 0.3f, 0.23f};
    turn.tilt = 0.2f, turn.nod = 0.3f;
    return sample({{0, 0, rest}, {s - 4, -0.3f, up}, {s - 2, 0, up}, {s, 0.7f, hit}, {s + 3, -1, bounce}, {s + 7, 0, turn}, {c, 0, rest}}, u);
}

// Kneeling to take the carcass apart with a flake, long sawing pulls.
Pose butcher(float u, float s, float c) {
    Pose p;
    kneel(p);
    const float w = std::sin((u - s) / c * kTau), saw = w * 0.085f;
    p.lean = 0.5f - w * 0.1f, p.nod = 0.25f, p.twist = w * 0.2f;
    p.hand[R] = {-0.05f, 0.19f, 0.32f - saw};
    p.hand[L] = {0.11f, 0.17f + std::max(0.0f, w) * 0.03f, 0.36f + saw * 0.25f};
    return p;
}

// The patient hunter of the shallows: stock still, coil, strike, and hold the prize high.
// `water` is where the fish is, relative to the body.
Pose fish(float u, float s, float c, vec3 water, bool hit, float time) {
    const vec3 aim = glm::normalize(water - vec3(-0.15f, 0.85f, 0.0f));
    Pose ready;
    squat(ready, 0.33f, 0.14f, 0.12f);
    ready.lean = 0.3f, ready.nod = 0.1f, ready.twist = -0.25f, ready.look = 0.25f;
    ready.shaft = aim;
    ready.grip = {-0.26f, 0.83f, 0.0f};
    ready.hand[L] = {0.19f, 0.47f, 0.24f};
    Pose coil = ready;
    coil.lean = 0.2f, coil.twist = -0.7f, coil.look = 0.6f, coil.hips = {0, 0.35f, -0.04f};
    coil.grip = ready.grip - aim * 0.2f + vec3(-0.04f, 0.09f, 0);
    coil.hand[L] = {0.14f, 0.55f, 0.36f};
    Pose stab = ready;
    squat(stab, 0.26f, 0.15f, 0.17f);
    stab.lean = 0.8f, stab.twist = 0.35f, stab.look = -0.2f, stab.nod = 0.05f;
    stab.root = {0, 0, 0.05f};
    stab.grip = water - aim * 0.66f - stab.root;
    stab.hand[L] = {0.3f, 0.44f, -0.08f};
    std::vector<Key> keys{{0, 0, ready}, {s - 12, 0, ready}, {s - 3, -0.5f, coil}, {s, 1, stab}, {s + 4, 0, stab}};
    if (hit) {
        Pose high;
        squat(high, 0.41f, 0.13f, 0.04f);
        high.lean = -0.16f, high.nod = -0.38f, high.look = 0.1f;
        high.grip = {-0.21f, 1.02f, 0.06f};
        high.shaft = glm::normalize(vec3(0.08f, 0.82f, 0.56f));
        high.hand[L] = {0.3f, 0.82f, 0.02f};
        Pose over = high;
        over.lean = -0.22f, over.grip.y += 0.05f, over.hips.y = 0.42f;
        keys.insert(keys.end(), {{s + 13, 0, over}, {s + 17, 0, high}, {c - 9, 0, high}, {c, 0, ready}});
    } else {
        Pose slump;
        slump.lean = 0.5f, slump.nod = 0.65f, slump.hips.y = 0.36f;
        slump.grip = {-0.22f, 0.36f, 0.12f};
        slump.shaft = glm::normalize(vec3(0.1f, -0.45f, 0.85f));
        slump.hand[L] = {0.13f, 0.22f, 0.12f};
        Pose shake = slump;
        shake.look = 0.4f, shake.tilt = 0.2f;
        keys.insert(keys.end(), {{s + 14, -0.6f, slump}, {s + 21, 0, shake}, {s + 28, 0, slump}, {c, 0, ready}});
    }
    Pose p = sample(keys, u);
    const float still = 1 - smooth01((u - (s - 14)) / 4) * (u < s ? 1.0f : 0.0f);
    p.grip.x += std::sin(time * 1.3f) * 0.006f * still;
    p.grip.y += std::sin(time * 2.1f) * 0.007f * still;
    p.shaft = glm::normalize(p.shaft);
    if (u > s && u < s + 4) p.grip += p.shaft * std::sin(u * 8) * 0.014f;
    p.hand[R] = p.grip;
    return p;
}

Pose hammer(float u, float s, float c) {
    Pose rest;
    squat(rest, 0.31f, 0.13f, 0.09f);
    rest.lean = 0.34f, rest.nod = 0.15f;
    rest.hand[L] = {0.11f, 0.42f, 0.32f};
    rest.hand[R] = {-0.16f, 0.46f, 0.2f};
    Pose up = rest;
    up.lean = 0.12f, up.twist = -0.45f;
    up.hand[R] = {-0.27f, 0.82f, -0.05f};
    Pose hit = rest;
    hit.lean = 0.48f, hit.twist = 0.18f, hit.nod = 0.28f;
    hit.hand[R] = {-0.01f, 0.42f, 0.4f};
    Pose back = hit;
    back.hand[R] = {-0.07f, 0.5f, 0.34f};
    return sample({{0, 0, rest}, {s - 4, -0.4f, up}, {s - 2.5f, 0, up}, {s, 0.7f, hit}, {s + 3, -1, back}, {c, 0, rest}}, u);
}

// The digging stick: driven in with both hands and the weight of the body, then the clod is levered up.
Pose delve(float u, float s, float c, vec3 hit) {
    const vec3 down = glm::normalize(vec3(0.05f, -0.90f, 0.40f));
    Pose rest;
    squat(rest, 0.35f, 0.13f, 0.10f);
    rest.lean = 0.34f, rest.nod = 0.25f;
    rest.shaft = down;
    rest.grip = hit - down * 0.56f + vec3(0, 0.06f, -0.03f);
    Pose up = rest;
    up.lean = 0.10f, up.nod = 0.30f, up.hips.y = 0.38f;
    up.grip = rest.grip + vec3(0, 0.20f, -0.04f);
    Pose stab = rest;
    squat(stab, 0.29f, 0.14f, 0.13f);
    stab.lean = 0.58f, stab.nod = 0.15f, stab.root = {0, 0, 0.03f};
    stab.grip = hit - down * 0.50f - stab.root;
    Pose lever = stab;                                      // the handle down and back, the point comes up
    squat(lever, 0.26f, 0.14f, 0.13f);
    lever.lean = 0.46f, lever.nod = 0.28f;
    lever.shaft = glm::normalize(vec3(0.05f, -0.60f, 0.80f));
    lever.grip = hit - lever.shaft * 0.53f - lever.root + vec3(0, 0.03f, 0);
    Pose p = sample({{0, 0, rest}, {s - 4, -0.4f, up}, {s - 2.5f, 0, up}, {s, 0.7f, stab}, {s + 2, 0, stab}, {s + 7, 0, lever}, {c, 0, rest}}, u);
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip + p.shaft * 0.06f;
    p.hand[L] = p.grip - p.shaft * 0.19f;
    return p;
}

// Shoulder to a boulder: both palms on the stone, the legs driving in slow surges.
Pose heave(float u, float r) {
    const float push = 0.5f - 0.5f * std::cos(u / 22 * kTau);
    Pose p;
    p.hips = {0, 0.33f - 0.03f * push, -0.10f + 0.07f * push};
    p.lean = 0.62f + 0.14f * push, p.nod = 0.1f + 0.25f * push, p.roll = 0.03f * std::sin(u * 0.9f) * push;
    p.hand[R] = {-0.13f, r * 1.25f, 0.33f + 0.03f * push};
    p.hand[L] = {0.13f, r * 1.32f, 0.33f + 0.03f * push};
    p.foot[R] = {-0.11f, 0.05f, -0.36f};
    p.foot[L] = {0.10f, 0.05f, 0.02f};
    return p;
}

// Spear drill before the lodge: draw back, lunge, recover.
Pose practise(float u) {
    Pose guard;
    squat(guard, 0.34f, 0.12f, 0.13f);
    guard.lean = 0.14f, guard.twist = -0.4f, guard.look = 0.35f;
    guard.grip = {-0.16f, 0.46f, 0.06f};
    guard.shaft = {0.05f, 0.1f, 1};
    Pose draw = guard;
    draw.twist = -0.7f, draw.grip = {-0.2f, 0.5f, -0.16f}, draw.lean = 0.04f;
    Pose lunge = guard;
    squat(lunge, 0.3f, 0.13f, 0.2f);
    lunge.lean = 0.42f, lunge.twist = 0.15f, lunge.look = 0, lunge.root = {0, 0, 0.1f};
    lunge.grip = {-0.08f, 0.47f, 0.28f};
    Pose p = sample({{0, 0, guard}, {10, 0, draw}, {14, 0.8f, lunge}, {20, 0, lunge}, {30, 0, guard}}, u);
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip;
    p.hand[L] = p.grip + p.shaft * 0.24f;
    return p;
}

// The teller on their feet: the hands show how big it was, and how it came.
Pose tell(float t) {
    Pose p;
    squat(p, 0.37f, 0.12f, 0.06f);
    const float big = 0.5f + 0.5f * std::sin(t * 1.7f), quick = std::sin(t * 4.3f) * (std::sin(t * 0.6f) > 0 ? 1.0f : 0.2f);
    p.lean = 0.16f - 0.2f * big, p.twist = 0.35f * std::sin(t * 1.1f), p.look = -0.3f * std::sin(t * 0.9f), p.nod = -0.08f + 0.1f * big;
    p.hand[R] = {-0.2f - 0.13f * big, 0.5f + 0.3f * big + 0.05f * quick, 0.2f - 0.06f * big};
    p.hand[L] = {0.2f + 0.13f * big, 0.48f + 0.26f * big - 0.05f * quick, 0.2f - 0.06f * big};
    return p;
}

// Stamping on the beat, arms up on every other bar.
Pose dance(float t, float own) {
    Pose p;
    const float beat = t * kTau / 0.9f + own, left = std::max(0.0f, std::sin(beat)), right = std::max(0.0f, -std::sin(beat));
    const float up = 0.5f + 0.5f * std::sin(beat * 0.25f);
    p.hips = {0.03f * std::sin(beat), 0.35f + 0.025f * std::abs(std::cos(beat)), 0};
    p.foot[R] = {-0.1f, 0.05f + 0.13f * right, 0.07f * right}, p.foot[L] = {0.1f, 0.05f + 0.13f * left, 0.07f * left};
    p.lean = 0.2f - 0.25f * up, p.roll = 0.1f * std::sin(beat), p.twist = 0.3f * std::sin(beat * 0.5f), p.nod = 0.15f * std::cos(beat);
    p.hand[R] = {-0.27f, 0.42f + 0.36f * up + 0.05f * right, 0.13f};
    p.hand[L] = {0.27f, 0.42f + 0.36f * up + 0.05f * left, 0.13f};
    return p;
}

Pose play(float t) {
    Pose p;
    squat(p, 0.24f, 0.11f, 0.05f);
    p.lean = 0.12f + 0.05f * std::sin(t * 1.4f), p.nod = 0.12f, p.roll = 0.05f * std::sin(t * 0.7f);
    p.hand[R] = {-0.03f, 0.47f + 0.006f * std::sin(t * 9), 0.27f};
    p.hand[L] = {0.03f, 0.53f + 0.006f * std::sin(t * 11), 0.21f};
    return p;
}

// Held out in both hands, with a bow.
Pose offer(float t) {
    Pose p;
    const float bow = smooth01(std::min(t / 1.2f, 1.0f)) * (1 - 0.6f * smooth01(std::clamp((t - 2.8f) / 1.0f, 0.0f, 1.0f)));
    p.hips = {0, 0.37f, 0};
    p.lean = 0.08f + 0.34f * bow, p.nod = 0.1f + 0.15f * bow;
    p.hand[R] = {-0.08f, 0.52f + 0.03f * bow, 0.3f}, p.hand[L] = {0.08f, 0.52f + 0.03f * bow, 0.3f};
    return p;
}

// Bead after bead on the sinew.
Pose thread(float t) {
    Pose p;
    squat(p, 0.24f, 0.11f, 0.05f);
    const float u = std::fmod(t * 0.55f, 1.0f), pull = smooth01(std::clamp((u - 0.45f) * 3, 0.0f, 1.0f)) * (1 - smooth01(std::clamp((u - 0.85f) * 7, 0.0f, 1.0f)));
    p.lean = 0.24f, p.nod = 0.34f - 0.08f * pull, p.look = -0.1f * pull;
    p.hand[L] = {0.05f, 0.44f, 0.24f};
    p.hand[R] = {-0.03f - 0.2f * pull, 0.44f + 0.12f * pull, 0.25f - 0.03f * pull};
    return p;
}

// One hand flat on the rock, the other draws.
Pose dab(float t) {
    Pose p;
    squat(p, 0.36f, 0.1f, 0.12f);
    p.lean = 0.1f, p.nod = -0.12f, p.look = 0.15f * std::sin(t * 0.8f);
    p.hand[L] = {0.17f, 0.6f, 0.3f};
    p.hand[R] = {-0.08f + 0.14f * std::sin(t * 1.1f), 0.62f + 0.12f * std::sin(t * 1.7f) + 0.01f * std::sin(t * 13), 0.32f};
    return p;
}

// Ways of standing about, none of them at attention. The weight is on one leg, the other is only parked.
Pose idle(int way, float side, float breathe) {
    Pose p;
    const int free = side > 0 ? L : R, on = 1 - free;          // the leg that rests
    const float f = side > 0 ? 1.0f : -1.0f;
    p.hips = {-0.026f * f, 0.385f + breathe * 0.003f, 0.004f};
    p.roll = 0.055f * f, p.twist = 0.10f * f, p.lean = 0.02f + breathe * 0.012f;
    p.foot[on] = {-0.070f * f, 0.05f, -0.012f};
    p.foot[free] = {0.135f * f, 0.05f, 0.060f};
    for (int h = 0; h < 2; ++h) p.hand[h] = {(h == R ? -1.0f : 1.0f) * 0.190f + p.hips.x * 0.5f, 0.378f + breathe * 0.005f, 0.045f + (h == free ? 0.02f : -0.01f)};
    switch (way) {
        case 1:         // a fist on the hip
            p.hand[on] = {-0.150f * f, 0.468f, 0.035f}, p.curl[on] = 0.75f, p.roll *= 1.3f;
            break;
        case 2:         // arms folded
            p.hand[R] = {0.118f, 0.590f + breathe * 0.004f, 0.098f}, p.hand[L] = {-0.112f, 0.560f + breathe * 0.004f, 0.128f};
            p.curl[R] = 0.35f, p.curl[L] = 0.30f, p.lean = -0.03f, p.nod = 0.04f;
            break;
        case 3:         // one hand holding the other wrist, low in front
            p.hand[R] = {0.004f, 0.462f, 0.150f}, p.hand[L] = {-0.026f, 0.484f, 0.148f};
            p.curl[R] = 0.1f, p.curl[L] = 0.6f, p.lean = 0.05f, p.nod = 0.06f;
            break;
        case 4:         // looking out from under a hand
            p.hand[free] = {0.055f * f, 0.875f, 0.160f}, p.curl[free] = -0.7f, p.lean = -0.02f, p.nod = -0.06f;
            break;
        case 5:         // the hand at the chin, the other under the elbow
            p.hand[free] = {0.034f * f, 0.808f, 0.118f}, p.hand[on] = {0.095f * f, 0.555f, 0.125f};
            p.curl[free] = 0.55f, p.curl[on] = 0.4f, p.nod = 0.12f, p.tilt = 0.06f * f;
            break;
        default: break;
    }
    return p;
}

// Low behind the spear, its butt in the ground: whatever comes brings its own weight.
Pose plant(float breathe) {
    Pose p;
    squat(p, 0.27f, 0.13f, 0.17f);
    p.lean = 0.3f + breathe * 0.015f, p.twist = -0.2f, p.look = 0.18f, p.nod = -0.1f;
    p.grip = {-0.13f, 0.27f, 0.02f};
    p.shaft = glm::normalize(vec3(0.06f, 0.46f, 1));
    p.hand[R] = p.grip;
    p.hand[L] = p.grip + p.shaft * 0.26f;
    return p;
}

// --- for tableaux

// On the ground by the fire, arms round the knees; `own` tells one sitter from the next.
Pose sit(float t, float own) {
    Pose p;
    p.hips = {0, 0.105f, -0.06f};
    p.foot[R] = {-0.10f, 0.05f, 0.27f + 0.05f * own}, p.foot[L] = {0.09f, 0.05f, 0.31f - 0.06f * own};
    p.lean = 0.30f + 0.02f * std::sin(t * 1.1f + own * 9), p.nod = 0.02f + 0.10f * own, p.look = 0.22f * std::sin(t * 0.23f + own * 17), p.roll = 0.04f * (own - 0.5f);
    p.hand[R] = {-0.07f, 0.30f, 0.27f}, p.hand[L] = {0.06f, 0.27f + 0.03f * own, 0.29f};
    return p;
}

// Upright beside the planted spear, looking far away.
Pose gaze(float t, float own) {
    Pose p;
    const float breathe = std::sin(t * 1.7f + own * 11);
    p.hips = {0.022f, 0.392f, 0};
    p.foot[R] = {-0.10f, 0.05f, 0.035f}, p.foot[L] = {0.10f, 0.05f, -0.03f};
    p.lean = -0.01f + 0.012f * breathe, p.roll = -0.035f, p.nod = -0.06f, p.look = 0.10f * std::sin(t * 0.17f + own * 7);
    p.grip = {-0.27f, 0.52f, 0.09f}, p.shaft = glm::normalize(vec3(-0.03f, 1, 0.02f));
    p.hand[R] = p.grip;
    p.hand[L] = {0.20f, 0.37f, 0.01f};
    return p;
}

// The spear thrust at the sky, again and again.
Pose raise(float t, float own) {
    Pose p;
    const float beat = std::pow(0.5f + 0.5f * std::sin(t * 4.6f + own * 0.9f), 0.6f);
    squat(p, 0.365f + 0.02f * beat, 0.145f, 0.05f);
    p.lean = -0.10f - 0.08f * beat, p.nod = -0.30f, p.twist = -0.22f + 0.12f * beat;
    p.grip = {-0.215f, 0.80f + 0.17f * beat, 0.05f}, p.shaft = glm::normalize(vec3(-0.10f + 0.12f * own, 1, 0.10f));
    p.hand[R] = p.grip;
    p.hand[L] = {0.25f, 0.42f + 0.05f * beat, 0.12f};
    return p;
}

Pose bow(float t, float own) {
    Pose p;
    p.hips = {0, 0.382f, 0};
    p.lean = 0.17f + 0.012f * std::sin(t * 1.3f + own * 9), p.nod = 0.52f, p.look = 0.10f * (own - 0.5f), p.roll = 0.03f * (own - 0.5f);
    p.hand[R] = {-0.025f, 0.39f, 0.15f}, p.hand[L] = {0.03f, 0.375f, 0.155f};
    return p;
}

Pose point(float t) {
    Pose p;
    squat(p, 0.385f, 0.11f, 0.07f);
    p.lean = 0.05f, p.nod = -0.08f, p.twist = 0.18f, p.look = -0.12f;
    p.hand[L] = {0.10f, 0.66f + 0.008f * std::sin(t * 1.9f), 0.44f};
    p.hand[R] = {-0.19f, 0.38f, 0.05f};
    p.grip = {-0.25f, 0.50f, 0.07f}, p.shaft = glm::normalize(vec3(-0.05f, 1, 0.03f));
    return p;
}

// 18 ticks: cock the arm, whip through, let go on tick 9, follow through.
Pose throwSpear(float u) {
    Pose stand;
    squat(stand, 0.38f, 0.1f, 0.1f);
    stand.grip = {-0.2f, 0.5f, 0.05f};
    stand.shaft = {0, 0.8f, 0.6f};
    stand.hand[L] = {0.18f, 0.44f, 0.1f};
    Pose cock = stand;
    squat(cock, 0.35f, 0.1f, 0.18f);
    cock.lean = -0.2f, cock.twist = -0.95f, cock.look = 0.75f, cock.root = {0, 0, -0.06f};
    cock.grip = {-0.21f, 0.8f, -0.24f};
    cock.shaft = {0.05f, 0.18f, 1};
    cock.hand[L] = {0.1f, 0.66f, 0.38f};
    Pose loose = cock;
    loose.lean = 0.24f, loose.twist = 0.2f, loose.look = 0, loose.root = {0, 0, 0.07f};
    loose.grip = {-0.13f, 0.88f, 0.26f};
    loose.hand[L] = {0.25f, 0.45f, -0.08f};
    Pose through = loose;
    through.lean = 0.55f, through.twist = 0.55f, through.hips.y = 0.33f;
    through.grip = {0.1f, 0.34f, 0.3f};
    Pose p = sample({{0, 0, stand}, {6, -0.3f, cock}, {9, 0.6f, loose}, {12, -1, through}, {18, 0, stand}}, u);
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip;
    return p;
}

// --- the specialist --------------------------------------------------------------------------

enum class Held : uint8_t { None, Axe, Pick, Stick, Spear, Hammerstone, Basket };

struct Memory {
    Pose from, shown;
    Act act = Act::Stand;
    float blend = 1;
    float odometer = 0, yaw = 0, stroke = 0, breath = 0, seenAt = 0;
    vec2 last{0};
    bool fresh = true;
};

bool digs(const Entity& b) { return isBuilding(b.type) && !b.built() && (isDug(b.type) || b.progress < 0); }     // a building site where the earth is moved

vec2 flat2(Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }

mat4 frameAt(vec3 origin, vec3 y, vec3 zHint) {
    y = glm::normalize(y);
    vec3 z = zHint - y * glm::dot(zHint, y);
    if (glm::length(z) < 1e-3f) z = vec3(1, 0, 0) - y * y.x;
    z = glm::normalize(z);
    return mat4(vec4(glm::cross(y, z), 0), vec4(y, 0), vec4(z, 0), vec4(origin, 1));
}

mat4 euler(float yaw, float pitch, float roll) {
    mat4 m = glm::rotate(mat4(1), yaw, vec3(0, 1, 0));
    m = glm::rotate(m, pitch, vec3(1, 0, 0));
    return glm::rotate(m, roll, vec3(0, 0, 1));
}

float noise1(float t, uint32_t seed) {  // smooth wandering in -1..1
    const float i = std::floor(t), f = t - i;
    const auto at = [&](float k) { return engine::hash01(seed * 31u + static_cast<uint32_t>(static_cast<int>(k))) * 2 - 1; };
    return glm::mix(at(i), at(i + 1), smooth01(f * 2.5f - 0.75f));
}

class People : public Part {
    std::unordered_map<uint32_t, Memory> mem_;
    std::vector<Event> pending_;
    std::vector<Vec2> fires_;
    int torchLights_ = 0;
    float swept_ = 0;
    static inline bool dead_ = false;                     // drawing one of the dead
    int posing_ = -1;                       // studio and tableaux: the act to strike, whatever the world says
    static inline const Figures* figures_ = nullptr;

public:
    explicit People(const Figures& f) { figures_ = &f; }

private:

    bool owns(Type t) const override { return isHuman(t) || t == Type::Grave; }

    void onEvent(const World&, const Event& e) override {
        if (e.kind == Event::Strike || e.kind == Event::FishCaught || e.kind == Event::FishMissed) pending_.push_back(e);
    }

    void begin(Ctx& c) override {
        if (c.view.lineUp) lineUp(c);
        torchLights_ = 0;
        for (const Event& e : pending_) effects(c, e);
        pending_.clear();
        fires_.clear();
        for (const Entity& b : c.w.entities())
            if ((b.type == Type::Hearth || b.type == Type::Campfire) && b.lit()) fires_.push_back(b.pos);
        if (c.time - swept_ > 2) {
            std::erase_if(mem_, [&](const auto& m) { return c.time - m.second.seenAt > 2; });
            swept_ = c.time;
        }
    }



    static void burst(Ctx& c, vec3 at, int n, Shape shape, vec4 color, float size, float speed, float up, float life, float gravity,
                      bool settle) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random() * kTau, v = speed * Effects::random(0.4f, 1.0f);
            Effects::Spec s;
            s.look = {at, size * Effects::random(0.6f, 1.3f), color, static_cast<float>(shape), a, Effects::random(), 0};
            s.velocity = {std::cos(a) * v, up * Effects::random(0.5f, 1.2f), std::sin(a) * v};
            s.gravity = gravity, s.drag = 1.2f, s.life = life * Effects::random(0.7f, 1.3f);
            s.spin = Effects::random(-9, 9), s.settle = settle;
            c.fx.spawn(s);
        }
    }

    static void ripple(Ctx& c, vec3 at, float size, float grow, float life) {
        Effects::Spec s;
        s.look = {{at.x, 0.03f, at.z}, size, {0.86f, 0.9f, 0.84f, 0.85f}, Ripple, 0, Effects::random(), 1};
        s.grow = grow, s.life = life;
        c.fx.spawn(s);
    }

    void effects(Ctx& c, const Event& e) {
        const Entity* who = c.w.find(e.who);
        if (!who || !isHuman(who->type)) return;
        const vec2 from = flat2(who->pos), to = flat2(e.at);
        if (!c.seen(from)) return;
        const vec2 dir = glm::length(to - from) > 0.05f ? glm::normalize(to - from) : glm::normalize(flat2(who->facing));
        auto spot = [&](float dist, float h) {
            const vec2 p = from + dir * dist;
            return vec3(p.x, std::max(c.ground(p), 0.0f) + h, p.y);
        };
        const float reach = glm::distance(from, to);
        if (e.kind == Event::FishCaught || e.kind == Event::FishMissed) {
            vec3 at = spot(std::min(reach, 1.0f), 0);
            at.y = 0.05f;
            burst(c, at, e.kind == Event::FishCaught ? 18 : 10, Drop, {0.82f, 0.9f, 0.9f, 0.95f}, 0.035f, 0.9f, 1.8f, 0.55f, 6, false);
            ripple(c, at, 0.08f, 0.75f, 0.9f);
            ripple(c, at, 0.03f, 0.45f, 1.3f);
        } else if (e.type == Type::Tree) {
            const Entity* t = c.w.find(e.target);
            const bool down = t && t->felled();
            burst(c, spot(std::max(reach - 0.13f, 0.3f), down ? 0.22f : 0.36f), 8, Chip, {0.86f, 0.68f, 0.42f, 1}, 0.035f, 1.3f, 1.6f, 0.9f, 7, true);
        } else if (e.type == Type::Flint) {
            burst(c, spot(0.32f, 0.24f), 7, Spark, {1.0f, 0.72f, 0.25f, 1}, 0.018f, 1.4f, 1.2f, 0.3f, 5, false);
            burst(c, spot(0.32f, 0.2f), 3, Chip, {0.42f, 0.41f, 0.43f, 1}, 0.025f, 0.6f, 1.0f, 0.6f, 7, true);
        } else if (e.type == Type::BerryBush || e.type == Type::Hazel) {
            burst(c, spot(0.45f, 0.5f), 3, Leaf, {0.32f, 0.38f, 0.18f, 0.95f}, 0.03f, 0.5f, 0.5f, 0.8f, 2, true);
        } else if (e.type == Type::Carcass) {
            burst(c, spot(0.34f, 0.17f), 2, Drop, {0.42f, 0.08f, 0.05f, 0.85f}, 0.022f, 0.35f, 0.6f, 0.4f, 5, true);
        } else if (const Entity* t = c.w.find(e.target); t && digs(*t)) {      // clods, and a little dust when it is dry
            const bool hard = c.w.frozen(tileOf(t->pos));
            burst(c, spot(0.60f, 0.05f), hard ? 4 : 8, Chip, hard ? vec4(0.40f, 0.36f, 0.33f, 1) : vec4(0.27f, 0.19f, 0.12f, 1), hard ? 0.022f : 0.036f, 0.9f, 1.5f, 0.8f, 7, true);
            if (!hard) burst(c, spot(0.60f, 0.04f), 1, Puff, {0.42f, 0.33f, 0.23f, 0.35f}, 0.09f, 0.3f, 0.3f, 0.7f, 0, false);
        } else {
            burst(c, spot(0.42f, 0.42f), 4, Chip, {0.62f, 0.52f, 0.36f, 1}, 0.025f, 0.8f, 1.0f, 0.6f, 7, true);
        }
    }

    // Walking and running: the feet are planted for as long as the body passes over them.
    static void gait(Pose& p, float odometer, bool run, bool limp, bool skip) {
        const float duty = run ? 0.4f : 0.56f, stride = run ? 0.44f : 0.4f;
        const float cycle = stride / duty, phase = glm::fract(odometer / cycle);
        for (int h = 0; h < 2; ++h) {
            const float q = glm::fract(phase + (h == R ? 0.0f : 0.5f));
            float z, y = 0.05f;
            if (q < duty) {
                z = stride * (0.5f - q / duty);
            } else {
                const float w = (q - duty) / (1 - duty);
                z = stride * (smooth01(w) - 0.5f);
                y += std::sin(w * kPi) * (run ? 0.17f : 0.09f) * (limp && h == L ? 0.3f : 1.0f);
            }
            p.foot[h] = {h == R ? -0.08f : 0.08f, y, z};
        }
        const float swing = std::sin(phase * kTau), beat = std::cos(phase * 2 * kTau);
        p.hips.y = run ? 0.355f - beat * 0.035f : 0.368f + std::abs(std::sin(phase * kTau)) * 0.022f;
        p.lean = run ? 0.34f : 0.14f;
        p.twist = swing * (run ? 0.24f : 0.13f);
        p.look = -p.twist * 0.7f;
        p.nod = run ? -0.14f : 0.02f * beat;
        const float amp = run ? 0.2f : 0.13f;
        for (int h = 0; h < 2; ++h) {
            const float k = h == R ? swing : -swing, x = h == R ? -1.0f : 1.0f;
            p.hand[h] = {x * 0.18f, (run ? 0.5f : 0.37f) + std::max(0.0f, k) * 0.07f, 0.03f + k * amp};
        }
        if (skip) p.hips.y += std::abs(std::sin(phase * kTau)) * 0.08f, p.tilt = swing * 0.14f;
        if (limp) {
            const float hurtStep = std::max(0.0f, std::sin((phase + 0.5f) * kTau));
            p.hips.y -= hurtStep * 0.055f;
            p.roll = hurtStep * 0.2f, p.lean += 0.12f, p.nod += 0.15f;
            p.hand[L] = {0.1f, 0.3f, 0.08f};
        }
    }

    static Pose lying(float breathe) {
        Pose p;
        p.lean = 0.3f + breathe * 0.04f, p.nod = 0.25f;
        p.hips = {0, 0.37f, -0.02f};
        p.foot[R] = {-0.05f, 0.16f, 0.17f};
        p.foot[L] = {0.08f, 0.12f, 0.09f};
        p.hand[R] = {-0.1f, 0.5f, 0.24f};
        p.hand[L] = {0.08f, 0.56f, 0.2f};
        return p;
    }

    // One of the dead, on the ground or in somebody's arms.
    void body(Ctx& c, const Entity& grave, vec3 at, float yaw) {
        Entity e = grave;
        e.type = grave.was == Type::Hunter ? Type::Hunter : Type::Gatherer;
        e.task = Task::Down, e.work = Work::None, e.target = {}, e.prev = e.pos, e.hp = def(e.type).hp, e.warmth = kWarm;
        dead_ = true;
        draw(c, e, at, yaw);
        dead_ = false;
        mem_[e.id.v].yaw = yaw;
        mem_[e.id.v].blend = 1;
    }

    void tomb(Ctx& c, const Entity& e, vec3 at, float yaw) {
        const vec4 pigment(tribeColor(e.owner), 1), plain(1);
        const float seed = engine::hash01(e.seed);
        switch (e.rite) {
            case Rite::Cairn: c.out.add(M::Cairn, instance(place(at, 0), pigment)); return;
            case Rite::Lying: body(c, e, at, yaw); return;
            case Rite::Carried: return;                      // whoever carries them draws them
            case Rite::Left: c.out.add(M::Ribcage, instance(place(at, yaw, 0.62f), {1, 1, 1, 1})); return;
            case Rite::Buried:
                c.out.add(M::Mound, instance(place(at, 0), pigment));
                if (e.goods & kWithSpear) c.out.add(M::Spear, instance(frameAt(at + vec3(-0.86f, 0.62f, -0.1f), {-0.1f, 1, 0.04f}, {0, 0, 1}), plain));
                if (e.goods & kWithBeads) c.out.add(M::Strand, instance(place(at + vec3(-0.62f, 0.5f, 0.17f), kPi / 4, 1.15f), plain));
                return;
            case Rite::Open: break;
        }
        const float dug = glm::clamp(static_cast<float>(e.progress) / kGraveDug, 0.0f, 1.0f);
        const float closing = glm::clamp(static_cast<float>(e.progress - kGraveDug) / static_cast<float>(kGraveClosed - kGraveDug), 0.0f, 1.0f);
        for (int i = -2; i <= 2; ++i)                        // the pit
            c.out.decals.push_back({at + vec3(static_cast<float>(i) * 0.24f, 0.03f + 0.001f * static_cast<float>(i), 0), 0.42f * std::sqrt(dug), {0.07f, 0.045f, 0.03f, 0.85f}, Puff, static_cast<float>(i), seed, 1});
        c.out.add(M::Earth, instance(glm::scale(place(at + vec3(1.0f, 0, -0.62f), 0), vec3(0.4f + 0.6f * dug) * (1 - 0.8f * std::max(0.0f, closing * 2 - 1))), plain));
        if (closing <= 0) { body(c, e, at + vec3(0.25f, 0, 0.95f), 0); return; }
        const float ochre = glm::clamp(closing * 3, 0.0f, 1.0f), cover = glm::clamp(closing * 2 - 1, 0.0f, 1.0f);
        if (cover < 0.8f) body(c, e, at - vec3(0, 0.06f, 0), 0);
        for (int i = -2; i <= 2; ++i)
            c.out.decals.push_back({at + vec3(static_cast<float>(i) * 0.24f, 0.05f, 0.0f), 0.36f * ochre, {0.55f, 0.13f, 0.06f, 0.75f * ochre}, Puff, static_cast<float>(i) * 1.7f, seed, 1});
        if (e.goods & kWithBeads) c.out.add(M::Strand, instance(place(at + vec3(-0.3f, 0.46f, 0.2f), 0.3f), plain));
        if (e.goods & kWithSpear) c.out.add(M::Spear, instance(frameAt(at + vec3(0, 0.16f, 0.42f), {1, 0.03f, 0}, {0, 0, 1}), plain));
        if (cover > 0) c.out.add(M::Mound, instance(glm::scale(place(at - vec3(0, 0.3f * (1 - cover), 0), 0), vec3(1)), pigment));
    }

    void strike(Ctx& c, const Entity& e, vec3 at, float yaw, Act act, float walked) override {
        posing_ = static_cast<int>(act);
        if (Memory& m = mem_[e.id.v]; act == Act::Walk || act == Act::March) m.odometer = walked - (m.fresh ? 0 : std::min(glm::distance(vec2(at.x, at.z), m.last), 1.0f));
        draw(c, e, at, yaw);
        posing_ = -1;
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        const vec4 pigment(tribeColor(e.owner), 1);
        if (e.type == Type::Grave) {
            tomb(c, e, at, yaw);
            return;
        }
        Memory& m = mem_[e.id.v];
        const vec2 here(at.x, at.z);
        if (m.fresh || c.time - m.seenAt > 0.5f) {
            m = {};
            m.yaw = yaw, m.last = here, m.odometer = engine::hash01(e.seed) * 3;
        }
        const float moved = glm::distance(here, m.last);
        if (moved < 1) m.odometer += moved;
        m.last = here;
        m.seenAt = c.time;

        const bool child = c.w.child(e), hunter = e.type == Type::Hunter;
        const Def& d = def(e.type);
        const float scale = kBigness * (child ? 0.64f : 0.96f + 0.08f * engine::hash01(e.seed + 3));
        const float speed = glm::distance(flat2(e.pos), flat2(e.prev)) * kTicksPerSecond;
        const bool moving = speed > 0.1f, wading = at.y < -0.06f;
        const bool limp = e.hp * 5 < d.hp * 2 && e.task != Task::Down;
        const bool cold = e.warmth < 300, sick = e.sick > 0;
        const bool grieving = c.w.player(e.owner).grief > 0;
        const float breathe = dead_ ? 0.0f : std::sin(c.time * (cold ? 3.4f : 2.1f) + static_cast<float>(e.seed % 100));

        const Entity* target = e.target ? c.w.find(e.target) : nullptr;
        const bool working = e.work == Work::Swing && !moving;

        // --- choose the action and strike its pose
        Act act = moving ? (wading ? Act::Wade : Act::Walk) : Act::Stand;
        if (e.task == Task::Down || e.airborne) act = Act::Down;
        else if (!moving && e.task == Task::Rest) act = Act::Rest;
        else if (!moving && e.task == Task::Supper && c.w.player(e.owner).tale >= 0) act = evening(c.w, e);
        else if (working && e.task == Task::Paint) act = Act::Paint;
        else if (working && e.task == Task::Visit) act = Act::Offer;
        else if (working && e.task == Task::Beads) act = Act::Thread;
        else if (working && e.task == Task::Bury && target) act = target->rite == Rite::Open && target->progress < kGraveDug ? Act::Butcher : Act::Tend;
        else if (!moving && (e.task == Task::Warm || e.task == Task::Supper)) act = Act::Warm;
        else if (!moving && e.task == Task::Gather && e.lastWork == Type::Snare && e.spell > c.w.now()) act = Act::Sit;     // between two rounds
        else if (e.work == Work::Throw) act = Act::Throw;
        else if (!moving && !child && e.work == Work::Brace) act = Act::Brace;
        else if (target && !moving && target->type == Type::Tree && target->falling()) act = Act::Watch;
        else if (working && e.task == Task::Build) act = !target || !digs(*target) ? Act::Build : child || !c.w.player(e.owner).has(Tech::BonePicks) ? Act::Delve : Act::Hack;
        else if (working && e.task == Task::Tend) act = Act::Tend;
        else if (working && e.task == Task::Learn) act = Act::Practise;
        else if (working && e.task == Task::Push) act = Act::Heave;
        else if (working && target && isHuman(target->type)) act = Act::Practise;     // the drill, in earnest
        else if (working && target) {
            switch (target->type) {
                case Type::Tree: act = target->felled() ? Act::Split : Act::Chop; break;
                case Type::BerryBush: case Type::Hazel: act = Act::Pick; break;
                case Type::Reeds: act = Act::Butcher; break;     // on their knees in the mud
                case Type::Snare: act = target->built() ? Act::Butcher : Act::Tend; break;
                case Type::Flint: act = Act::Knap; break;
                case Type::Shoal: act = Act::Fish; break;
                case Type::Carcass: act = Act::Butcher; break;
                default: if (isBuilding(target->type)) act = Act::Tend; break;  // rummaging through somebody else's stores
            }
        }

        if (posing_ >= 0) act = static_cast<Act>(posing_), target = &e;

        // Face the work squarely, turning quickly rather than jumping.
        const bool facesTarget = posing_ < 0 && target && ((act >= Act::Throw && act <= Act::Watch) || act == Act::Heave) && (act != Act::Practise || isHuman(target->type));
        float want = yaw, reach = 0.8f;
        if (facesTarget) {
            vec2 aim = flat2(target->workPos());
            if (isBuilding(target->type)) {  // work at at the nearest side, not the far-off middle
                const float half = static_cast<float>(def(target->type).footprint) * 0.47f;
                aim = glm::clamp(here, aim - half, aim + half);
            }
            const vec2 to = aim - here;
            reach = glm::length(to) / scale;
            if (reach > 0.05f) want = std::atan2(to.x, to.y);
        }
        m.yaw += std::remainder(want - m.yaw, kTau) * std::min(1.0f, c.dt * 14);

        // Position within the stroke; never step backwards when the sim slows a tired arm.
        float u = static_cast<float>(e.workTick) + c.alpha;
        if (u < m.stroke && m.stroke - u < 1.5f && act == m.act) u = m.stroke;
        m.stroke = u;

        Pose p;
        Held held = Held::None;
        float step = 0;  // how far the body closes in on its work
        const Stroke stroke = target ? strokeFor(target->type) : Stroke{20, 10, 0};
        const float s = static_cast<float>(stroke.strike), cyc = static_cast<float>(stroke.cycle);
        u = act == Act::Practise ? std::fmod(u, 30.0f) : u;
        switch (act) {
            case Act::Chop: {
                step = glm::clamp(reach - 0.78f, -0.15f, 0.45f);
                const float tree = treeSize(target->seed) / scale;  // the notch: 0.49 up, 0.15 out from the axis
                const float ground = (c.ground(flat2(target->pos)) - at.y) / scale;
                p = chopTree(std::min(u, cyc), s, cyc, {0, (ground + 0.49f * tree) / kTall, reach - step - 0.15f * tree});
                held = Held::Axe;
                break;
            }
            case Act::Split:
                step = glm::clamp(reach - 0.66f, -0.15f, 0.5f);
                {  // the trunk may lie above or below the woodcutter's feet
                    const float lie = glm::clamp((c.ground(flat2(target->workPos())) - at.y) / scale, -0.4f, 0.4f);
                    p = chopLog(std::min(u, cyc), s, cyc, {0, (lie + 0.14f) / kTall, reach - step - 0.04f});
                }
                held = Held::Axe;
                break;
            case Act::Pick:
                step = glm::clamp(reach - 0.74f, -0.1f, 0.35f);
                p = pickBerries(u, s, cyc, glm::clamp(reach - step - 0.34f / scale, 0.34f, 0.5f));
                held = Held::Basket;
                break;
            case Act::Knap:
                step = glm::clamp(reach - 0.7f, -0.1f, 0.35f);
                p = knap(u, s, cyc);
                break;
            case Act::Butcher:
                step = glm::clamp(reach - 0.52f, -0.1f, 0.3f);
                p = butcher(u, s, cyc);
                break;
            case Act::Fish: {
                const vec3 water(0, (0.02f - at.y) / scale / kTall, glm::clamp(reach, 0.75f, 1.05f));
                p = fish(std::min(u, cyc), s, cyc, water, e.lastStrikeHit, c.time);
                held = Held::Spear;
                break;
            }
            case Act::Build:
                step = glm::clamp(reach - 0.42f, -0.2f, 0.3f);
                p = hammer(std::min(u, 24.0f), 13, 24);
                held = Held::Hammerstone;
                break;
            case Act::Hack: case Act::Delve: {
                step = glm::clamp(reach - 0.62f, -0.2f, 0.4f);
                const vec2 way(std::sin(m.yaw), std::cos(m.yaw));
                const float lie = glm::clamp((c.ground(here + way * (reach - step) * scale) - at.y) / scale, -0.30f, 0.35f) / kTall;
                const vec3 hit(0, lie, glm::max(reach - step, 0.45f));
                p = act == Act::Hack ? chopLog(std::min(u, 24.0f), 13, 24, hit + vec3(0, 0.05f, 0)) : delve(std::min(u, 24.0f), 13, 24, hit);
                held = act == Act::Hack ? Held::Pick : Held::Stick;
                break;
            }
            case Act::Heave:
                step = glm::clamp(reach - boulderRadius(target->seed).toFloat() / scale - 0.30f, -0.3f, 0.4f);
                p = heave(static_cast<float>(e.workTick) + c.alpha, boulderRadius(target->seed).toFloat() / scale);
                break;
            case Act::Practise: p = practise(u); held = Held::Spear; break;
            case Act::Tell: p = tell(c.time); break;
            case Act::Dance: p = dance(c.time, static_cast<float>(e.seed % 2) * kPi); break;
            case Act::Play: p = play(c.time); break;
            case Act::Paint: p = dab(c.time); break;
            case Act::Offer: p = offer(static_cast<float>(e.workTick) / kTicksPerSecond); break;
            case Act::Thread: p = thread(c.time + static_cast<float>(e.seed % 7)); break;
            case Act::Brace: p = plant(breathe); held = Held::Spear; break;
            case Act::Sit: p = sit(c.time, engine::hash01(e.seed + 5)); break;
            case Act::Gaze: p = gaze(c.time, engine::hash01(e.seed + 5)); held = hunter ? Held::Spear : Held::None; break;
            case Act::Raise: p = raise(c.time, engine::hash01(e.seed + 5)); held = Held::Spear; break;
            case Act::Bow: p = bow(c.time, engine::hash01(e.seed + 5)); break;
            case Act::Point: p = point(c.time); held = hunter ? Held::Spear : Held::None; break;
            case Act::March: {                      // bent into the wind, the spear for a staff, the other hand holding the furs shut
                gait(p, m.odometer / scale, false, false, child);
                const float reach_ = std::sin(m.odometer / scale / 0.71f * kTau * 0.5f);
                p.lean += 0.16f, p.nod += 0.12f;
                p.hand[L] = {-0.01f, 0.50f, 0.17f};
                p.grip = {-0.24f, 0.55f + 0.02f * reach_, 0.17f + 0.05f * reach_}, p.shaft = glm::normalize(vec3(-0.04f, 1, 0.16f - 0.10f * reach_));
                if (hunter) p.hand[R] = p.grip, held = Held::Spear;
                break;
            }
            case Act::Tend: {
                step = glm::clamp(reach - 0.45f, -0.1f, 0.3f);
                kneel(p);
                const float press = std::sin(u / 30 * kTau * 2);
                p.lean = 0.55f + press * 0.07f, p.nod = 0.2f;
                p.hand[R] = {-0.04f, 0.2f - press * 0.035f, 0.36f};
                p.hand[L] = {0.07f, 0.23f - press * 0.035f, 0.33f};
                break;
            }
            case Act::Throw: p = throwSpear(std::min(u, 18.0f)); held = u < 9 || u > 15 ? Held::Spear : Held::None; break;
            case Act::Watch:
                squat(p, 0.39f, 0.13f, 0.1f);
                p.lean = -0.22f, p.nod = -0.45f, p.root = {0, 0, -0.22f};
                p.hand[R] = {-0.3f, 0.8f + breathe * 0.02f, 0.16f};
                p.hand[L] = {0.3f, 0.86f - breathe * 0.02f, 0.12f};
                break;
            case Act::Warm: {
                squat(p, 0.24f, 0.11f, 0.05f);
                p.lean = 0.28f, p.nod = 0.05f;
                const float rub = std::sin(c.time * 5) * 0.02f * (cold ? 1.0f : 0.3f);
                p.hand[R] = {-0.09f + rub, 0.38f, 0.33f};
                p.hand[L] = {0.09f - rub, 0.38f, 0.33f};
                if (cold) p.hand[R] = {0.02f + rub, 0.42f, 0.16f}, p.hand[L] = {-0.02f - rub, 0.4f, 0.17f}, p.nod = 0.3f;
                break;
            }
            case Act::Rest:
            case Act::Down: p = lying(act == Act::Rest ? breathe : breathe * 0.3f); break;
            case Act::Walk:
                gait(p, m.odometer / scale, (speed > 1.85f && !limp && !sick) || e.task == Task::Flee, limp, child);
                break;
            case Act::Wade:
                gait(p, m.odometer / scale * 1.3f, false, limp, false);
                p.hips.y = 0.33f, p.lean = 0.22f;
                p.hand[R] = {-0.29f, 0.45f, 0.05f}, p.hand[L] = {0.29f, 0.45f, 0.08f};
                break;
            case Act::Stand: {
                const float t = c.time * 0.28f + static_cast<float>(e.seed % 1000) * 0.13f;
                const float turns = c.time * 0.085f + engine::hash01(e.seed + 9) * 40, since = turns - std::floor(turns);
                const auto spell = [&](int back) {              // now one way of standing, after a while another
                    const uint32_t k = e.seed * 13u + static_cast<uint32_t>(static_cast<int>(turns) + back) * 7u;
                    const float r = engine::hash01(k), side = engine::hash01(k + 1) < 0.5f ? -1.0f : 1.0f;
                    if (hunter || child) return idle(r < 0.35f ? 1 : 0, 1, breathe);        // the spear is in the other hand
                    return idle(r < 0.30f ? 0 : r < 0.50f ? 1 : r < 0.66f ? 2 : r < 0.82f ? 3 : r < 0.90f ? 4 : 5, side, breathe);
                };
                p = blendPose(spell(0), spell(1), smooth01(std::clamp((since - 0.88f) / 0.12f, 0.0f, 1.0f)));
                p.look += noise1(t, e.seed) * 0.70f, p.tilt += noise1(t * 0.7f, e.seed + 2) * 0.12f;
                p.nod += noise1(t * 0.6f, e.seed + 3) * 0.12f;
                if (grieving || e.task == Task::Mourn) p.nod = 0.6f, p.look *= 0.15f, p.lean = 0.2f;
                if (cold) p.hand[R] = {0.07f, 0.52f, 0.14f}, p.hand[L] = {-0.07f, 0.49f, 0.15f}, p.lean = 0.22f;
                break;
            }
        }
        p.root.z += step;

        const bool afoot = act == Act::Stand || act == Act::Walk || act == Act::Wade;
        if (sick && act != Act::Rest && act != Act::Down) p.lean += 0.2f, p.nod += 0.22f;

        // --- what they carry while going about
        const bool bears = e.task == Task::Bury && target && target->rite == Rite::Carried;
        const int load = e.cargo > 0 && (afoot) ? e.cargo : 0;
        const Type goods = !e.hasLoot() ? e.cargoFrom : e.cargoRes == Res::Food ? Type::Carcass : e.cargoRes == Res::Wood ? Type::Tree : Type::Flint;
        const bool logs = load && goods == Type::Tree, haunch = e.cargo > 0 && goods == Type::Carcass && (afoot || act == Act::Throw);  // stays slung while they throw
        const bool torch = afoot && !child && !wading && (posing_ < 0 ? c.night > 0.6f && !load && farFromFire(e) : e.rushing != 0);     // in a tableau the director hands them out
        if (afoot) {
            if (logs) {
                p.lean += 0.12f, p.roll += 0.07f, p.nod += 0.12f;
                p.hand[R] = {-0.17f, 0.74f, 0.19f};
            }
            if (haunch) p.lean += 0.14f, p.hand[R] = {-0.11f, 0.68f, 0.17f};
            if (e.gift == Gift::Food) p.hand[L] = {0.25f, 0.41f, 0.1f}, held = Held::Basket;
            if (bears) p.hand[R] = {-0.2f, 0.47f, 0.25f}, p.hand[L] = {0.2f, 0.47f, 0.25f}, p.lean -= 0.04f, p.nod += 0.2f;
            if (e.gift == Gift::Furs) p.hand[R] = {-0.12f, 0.45f, 0.24f}, p.hand[L] = {0.12f, 0.45f, 0.24f}, p.lean += 0.05f;
            if (load && isPlant(e.cargoFrom)) p.hand[L] = {0.25f, 0.41f, 0.1f}, held = Held::Basket;
            if (load && e.cargoFrom == Type::Shoal) p.hand[R] = {-0.23f, 0.43f, 0.09f};
            if (load && e.cargoFrom == Type::Snare) p.hand[R] = {-0.24f, 0.62f, 0.12f};
            if (load && goods == Type::Flint)
                p.hand[R] = {-0.07f, 0.44f, 0.22f}, p.hand[L] = {0.07f, 0.44f, 0.22f}, p.lean += 0.06f;
            if (hunter && !bears) {  // the spear never leaves a hunter's hand
                const int h = load ? L : R;
                if (!load) p.hand[R] = act == Act::Stand ? vec3(-0.235f, 0.560f + 0.10f * engine::hash01(e.seed + 12), 0.115f) : glm::mix(p.hand[R], vec3(-0.22f, 0.47f, 0.09f), 0.65f);
                p.grip = p.hand[h];
                p.shaft = glm::normalize(vec3(h == R ? -0.06f : 0.06f, 1, speed > 1.85f && moving ? 0.55f : 0.08f));
                held = Held::Spear;
            }
            if (torch) {
                p.hand[L] = {0.25f, 0.68f, 0.17f};
                if (!hunter) p.grip = p.hand[L];
            }
        }
        // --- what the fingers do
        if (held == Held::Axe || held == Held::Pick || held == Held::Stick) p.curl[R] = p.curl[L] = 1;
        else if (held == Held::Spear) p.curl[R] = std::max(p.curl[R], act == Act::Walk || act == Act::Wade ? 0.9f : 1.0f);
        else if (held == Held::Hammerstone) p.curl[R] = 0.55f;
        else if (held == Held::Basket) p.curl[L] = 0.9f;
        switch (act) {
            case Act::Warm: if (!cold) p.curl[R] = p.curl[L] = -0.75f; else p.curl[R] = p.curl[L] = 0.5f; break;
            case Act::Paint: p.curl[L] = -1, p.curl[R] = 0.35f; break;
            case Act::Heave: p.curl[R] = p.curl[L] = -0.9f; break;
            case Act::Watch: p.curl[R] = p.curl[L] = -0.8f; break;
            case Act::Tell: case Act::Dance: p.curl[R] = p.curl[L] = -0.55f; break;
            case Act::Offer: p.curl[R] = p.curl[L] = -0.4f; break;
            case Act::Knap: case Act::Butcher: case Act::Thread: case Act::Play: p.curl[R] = p.curl[L] = 0.6f; break;
            case Act::Sit: p.curl[R] = 0.3f, p.curl[L] = 0.5f; break;
            case Act::Point: p.curl[L] = -0.7f; break;
            case Act::Raise: p.curl[L] = 1; break;
            case Act::Walk: if (moving && speed > 1.85f) p.curl[L] = 0.6f; break;
            default: break;
        }
        if (torch) p.curl[L] = 1;
        if (afoot && (load || e.gift != Gift::None)) p.curl[R] = std::max(p.curl[R], 0.6f), p.curl[L] = std::max(p.curl[L], 0.6f);
        if (cold && act != Act::Warm && act != Act::Down) p.hips.x += std::sin(c.time * 41) * 0.007f, p.tilt += std::sin(c.time * 37) * 0.04f;

        // --- ease from one action into the next
        if (act != m.act) {
            m.from = m.fresh ? p : m.shown;
            m.blend = m.fresh ? 1.0f : 0.0f;
            m.act = act;
        }
        m.blend = std::min(1.0f, m.blend + c.dt / (act == Act::Rest || act == Act::Down ? 0.45f : 0.17f));
        m.shown = m.blend < 1 ? blendPose(m.from, p, smooth01(m.blend)) : p;
        m.fresh = false;
        const Pose& q = m.shown;

        // --- hang the meshes on the joints
        const bool lies = act == Act::Rest || act == Act::Down;
        mat4 body = place(at, m.yaw, scale);
        if (e.airborne) {                                   // head over heels
            const float turn = (static_cast<float>(e.stuck) + c.alpha) * 0.42f;
            body = body * glm::translate(mat4(1), vec3(0, 0.35f, 0)) * glm::rotate(mat4(1), turn, vec3(1, 0, 0.3f)) * glm::translate(mat4(1), vec3(0, -0.35f, 0));
        }
        if (lies) {
            const float k = smooth01(m.blend), side = e.seed & 1 ? 1.0f : -1.0f;
            body = body * glm::translate(mat4(1), vec3(0.45f * side * k, 0.13f * k, 0)) * glm::rotate(mat4(1), side * 1.52f * k, vec3(0, 0, 1));
        }
        const float tall = lies ? glm::mix(kTall, 1.0f, smooth01(m.blend)) : child ? 1.08f : kTall;
        body = glm::translate(glm::scale(body, vec3(1, tall, 1)), q.root);

        // Tools and burdens live in the stocky frame of the poses; the body is built true to size on the joints between.
        const vec4 plain(1), params(static_cast<float>(e.seed % 64), 0.0f, 1e6f, act == Act::Down ? 0.9f : 1.0f);
        auto add = [&](M id, const mat4& local, vec4 tint) { c.out.add(id, instance(body * local, tint, params)); };
        const mat4 trunk = glm::translate(mat4(1), q.hips) * euler(q.twist, q.lean, q.roll);
        const mat4 stand = glm::scale(body, vec3(1, 1 / tall, 1));
        const bool armed = held == Held::Axe || held == Held::Spear || held == Held::Pick || held == Held::Stick;
        const mat4 mouth = figure(c, e, q, stand, tall, child, hunter, sick, moving ? speed : 0.0f, armed, act == Act::Down);

        // --- things in the hands
        switch (held) {
            case Held::Axe: add(M::Axe, frameAt(q.grip, q.shaft, q.edge), plain); break;
            case Held::Pick: add(M::Pick, frameAt(q.grip, q.shaft, q.edge), plain); break;
            case Held::Stick: add(M::DiggingStick, frameAt(q.grip, q.shaft, {0, 0, 1}), plain); break;
            case Held::Spear: add(M::Spear, frameAt(q.grip, q.shaft, {0, 0, 1}), plain); break;
            case Held::Hammerstone: add(M::Hammerstone, glm::translate(mat4(1), q.hand[R] + vec3(0, 0, 0.035f)), plain); break;
            case Held::Basket: add(M::Basket, glm::translate(mat4(1), afoot ? q.hand[L] : q.grip), plain); break;
            default: break;
        }
        const vec3 palms = (q.hand[R] + q.hand[L]) * 0.5f;
        if (act == Act::Thread) add(M::Strand, glm::translate(mat4(1), q.hand[L] + vec3(0, 0.01f, 0.03f)) * glm::scale(mat4(1), vec3(0.8f)), plain);
        if (e.gift == Gift::Beads && (afoot || act == Act::Offer))
            add(M::Strand, glm::translate(mat4(1), act == Act::Offer ? palms + vec3(0, 0.02f, 0.04f) : q.hand[L] + vec3(0, -0.01f, 0.02f)) * euler(0, std::sin(c.time * 5) * (moving ? 0.18f : 0.03f), 0), plain);
        if (e.gift == Gift::Furs && (afoot || act == Act::Offer)) add(M::Pelts, glm::translate(mat4(1), palms + vec3(0, 0.06f, 0.03f)), plain);
        if (e.gift == Gift::Food && act == Act::Offer) add(M::Basket, glm::translate(mat4(1), palms + vec3(0, 0.04f, 0.04f)), plain);
        if (act == Act::Knap) {
            add(M::Hammerstone, glm::translate(mat4(1), q.hand[R] + vec3(0, -0.01f, 0.03f)), plain);
            add(M::FlintLump, glm::translate(mat4(1), q.hand[L] + vec3(-0.02f, 0.01f, 0.05f)), plain);
        }
        if (act == Act::Play) add(M::Flute, frameAt((q.hand[R] + q.hand[L]) * 0.5f, glm::normalize(vec3(0, 0.62f, -0.55f)), {0, 0, 1}), plain);
        if (act == Act::Butcher) add(M::FlintLump, glm::scale(glm::translate(mat4(1), q.hand[R] + vec3(0, -0.03f, 0.04f)), vec3(0.4f, 0.5f, 1.1f)), plain);
        // The catch thrashes on the point all the way up.
        if (act == Act::Fish && e.lastStrikeHit && u > s + 3 && u < cyc - 4) {
            const float flap = std::sin(c.time * 21) * 0.8f;
            const vec3 tip = q.grip + q.shaft * 0.68f;
            add(M::FishInHand, glm::scale(frameAt(tip - vec3(std::sin(flap) * 0.14f, -0.02f, 0), {std::sin(flap), 0.12f * std::sin(c.time * 33), std::cos(flap) * 0.4f}, {0, 1, 0}), vec3(1.25f)), plain);
            if (c.dt > 0 && Effects::random() < c.dt * 14)
                burst(c, apply(body, tip), 1, Drop, {0.82f, 0.9f, 0.9f, 0.9f}, 0.022f, 0.25f, 0.2f, 0.45f, 5, false);
        }
        if (logs) add(M::LogBundle, glm::translate(mat4(1), apply(trunk, {-0.17f, 0.4f, -0.02f})) * euler(0.06f, -0.12f, 0), plain);
        if (haunch) add(M::MeatHaunch, frameAt(apply(trunk, {0.10f, 0.06f, -0.17f}), {-0.62f, 1, -0.05f}, {0, 0, -1}) * glm::scale(mat4(1), vec3(1.2f)), plain);
        if (load && e.cargoFrom == Type::Shoal)
            for (int i = 0; i < (load > 5 ? 2 : 1); ++i)
                add(M::FishInHand, frameAt(q.hand[R] + vec3(-0.035f * static_cast<float>(i), -0.02f, 0.02f * static_cast<float>(i)),
                                           {std::sin(c.time * 3 + static_cast<float>(i)) * 0.12f - 0.15f * static_cast<float>(i), -1, 0}, {0, 0, 1}), plain);
        if (load && e.cargoFrom == Type::Snare)
            for (int i = 0; i < (load > kHare ? 2 : 1); ++i)
                add(M::Hare, frameAt(q.hand[R] + vec3(-0.05f * static_cast<float>(i), 0, 0.03f * static_cast<float>(i)), {std::sin(c.time * 3 + static_cast<float>(i)) * 0.08f, 1, 0}, {0, 0, 1}), plain);
        if (load && goods == Type::Flint)
            add(M::FlintLump, glm::scale(glm::translate(mat4(1), (q.hand[R] + q.hand[L]) * 0.5f + vec3(0, 0.03f, 0.02f)), vec3(1.3f)), plain);
        if (torch) flame(c, e, apply(body, q.hand[L] + vec3(0, 0.34f, 0)), body, q.hand[L]);

        const float heading = m.yaw;
        atmosphere(c, e, m, at, stand, mouth, act, moving, speed, wading, breathe);
        if (bears) this->body(c, *target, at + vec3(std::sin(heading) * 0.3f, 0.5f, std::cos(heading) * 0.3f), heading);    // last: it may move the memories about
    }

    // While somebody tells: a few dance if it is a good story, one plays if they know how, the others sit and listen.
    static Act evening(const World& w, const Entity& e) {
        const Player& pl = w.player(e.owner);
        if (pl.teller == e.id) return Act::Tell;
        if (e.sick || e.hp * 2 < def(e.type).hp) return Act::Warm;
        if (pl.has(Tech::Flute) && !w.child(e)) {
            const Entity* player = nullptr;
            for (const Entity& o : w.entities())
                if (o.owner == e.owner && o.task == Task::Supper && o.id != pl.teller && !w.child(o) && !o.sick && (!player || o.seed < player->seed)) player = &o;
            if (player == &e) return Act::Play;
        }
        const Deed& d = pl.deeds[static_cast<size_t>(pl.tale)];
        const bool glad = d.kind != Deed::Death && d.kind != Deed::Famine && d.kind != Deed::Robbed && d.kind != Deed::Buried && !pl.grief;
        return glad && e.seed % 5 < (w.child(e) ? 4u : 2u) ? Act::Dance : Act::Warm;
    }

    // The strands a tribe keeps are worn, the oldest first.
    // What the season asks for and what the tribe knows how to make. Not everybody changes on the same morning.
    struct Clothes { int chill = 0; bool legs = false, shirt = false, coat = false, boots = false; };
    static Clothes clothes(const Ctx& c, const Entity& e) {
        Clothes k;
        const auto learned = [&](Tech t) { return c.view.wardrobe < 0 && c.w.player(e.owner).has(t); };
        bool sewn = learned(Tech::Furs), coats = learned(Tech::FurCoats);
        const float who = engine::hash01(e.seed + 83);
        k.boots = learned(Tech::Boots);
        if (c.view.wardrobe >= 0) {
            k.chill = std::min(c.view.wardrobe, 2), sewn = c.view.wardrobe >= 2, coats = c.view.wardrobe >= 3, k.boots = c.view.wardrobe >= 1;
            if (c.view.wardrobe == 2) k.chill = 1;
        } else {
            constexpr int cold[] = {1, 0, 0, 1, 2, 2};
            k.chill = cold[static_cast<size_t>((c.w.now() + kDayTicks * 6 - static_cast<int>(who * 0.12f * kDayTicks)) / kDayTicks % 6)];
            const float above = c.w.map().height(e.pos).toFloat() - kSnowLine.toFloat() + 0.6f * who;           // on the ice, whatever the season
            if (above > 0) k.chill = std::max(k.chill, above > 1.6f || c.w.storm(e.pos) > Fixed::ratio(1, 4) ? 2 : 1), k.boots = true;
        }
        k.legs = k.chill > 0;
        k.coat = coats && k.chill == 2;
        k.shirt = sewn && !k.coat && (k.chill > 0 || who < 0.25f);
        k.boots |= k.chill == 2;
        return k;
    }

    static bool adorned(const World& w, const Entity& e) {
        int left = e.owner ? w.player(e.owner).beads : 0;
        if (!left) return false;
        for (const Entity& o : w.entities())
            if (o.type != Type::None && o.owner == e.owner && isHuman(o.type) && !w.child(o) && (o.born < e.born || (o.born == e.born && o.id.v < e.id.v)) && !--left) return false;
        return true;
    }

    // One gatherer in six has grey hair. It changes nothing but how they look: the world does not know about it.
    static bool elder(const Entity& e, bool child) { return !child && e.type == Type::Gatherer && engine::hash01(e.seed + 77) < 0.17f; }

    static bool woman(const Entity& e) {
        static const std::array<bool, kNameCount> table = [] {
            std::array<bool, kNameCount> t{};
            for (const std::string_view n : {"Bena", "Isha", "Sefa", "Nuri", "Yara", "Emi", "Lune", "Ansa", "Mika", "Ulla", "Sorrel", "Ama", "Ibi", "Zuri", "Fenna", "Nema",
                                             "Wila", "Tamsin", "Oona", "Kaya", "Marra", "Suri", "Vala", "Bryn", "Dara", "Fia", "Hesta", "Inka", "Liv", "Nild", "Orla", "Reva", "Tove",
                                             "Una", "Wren", "Zel", "Cora", "Elva", "Greta", "Ilse", "Kestrel", "Lark", "Mab", "Petra", "Runa", "Ursa"})
                for (size_t i = 0; i < t.size(); ++i) t[i] = t[i] || n == kNames[i];
            return t;
        }();
        return table[static_cast<size_t>(e.name) % table.size()];
    }

    // Sets every bone from the joints of the pose, and dresses the person. Returns where the head went.
    static mat4 figure(Ctx& c, const Entity& e, const Pose& q, const mat4& stand, float tall, bool child, bool hunter, bool sick, float speed, bool armed, bool down) {
        const bool she = woman(e);
        const Build build = child ? Build::Child : she ? Build::Woman : Build::Man;
        const Rest rest = restOf(build);
        const HandRest hand = handOf(build);
        const float legs = child ? 1.0f : 1.075f;           // drawn out a little: grown people are half legs
        const auto up = [tall](vec3 p) { return vec3(p.x, p.y * tall, p.z); };
        vec3 hips = up(q.hips);
        const vec3 ahead(0, 0, 1);
        // Stand as tall as the legs allow: the poses were struck by someone with shorter ones.
        float room = 0.035f + 0.40f * (legs - 1);
        for (int h = 0; h < 2; ++h) {
            const vec3 H = hips + (rest.hip * vec3(h == R ? -1 : 1, 1, 1) - rest.hips), A = up(q.foot[h]);
            const float leg = (glm::distance(rest.hip, rest.knee) + glm::distance(rest.knee, rest.ankle)) * legs * 0.985f, away = glm::length(vec2(H.x - A.x, H.z - A.z));
            room = std::min(room, std::sqrt(std::max(leg * leg - away * away, 0.0f)) + A.y - H.y);
        }
        hips.y += std::max(room, 0.0f);
        std::array<mat4, BoneCount> b;
        const auto at = [](vec3 p) { return glm::translate(mat4(1), p); };
        b[Pelvis] = at(hips) * euler(q.twist * 0.4f, q.lean * 0.35f, q.roll * 0.3f);
        b[Chest] = at(hips) * euler(q.twist, q.lean, q.roll);
        const vec3 nape = rest.neck - vec3(0, 0.03f, 0);
        b[Neck] = at(apply(b[Chest], nape - rest.hips)) * euler(q.twist * 0.7f + q.look * 0.4f, q.lean * 0.65f + q.nod * 0.4f, q.roll * 0.6f + q.tilt * 0.4f);
        b[Head] = at(apply(b[Neck], rest.skull - nape)) * euler(q.twist * 0.35f + q.look, q.lean * 0.3f + q.nod, q.roll * 0.3f + q.tilt) *
                  glm::scale(mat4(1), vec3(child ? 1.34f : she ? 0.955f : 1.0f));
        const vec3 shaft = glm::normalize(up(q.shaft)), grip = up(q.grip), forward = vec3(b[Chest] * vec4(ahead, 0));
        for (int h = 0; h < 2; ++h) {
            const float x = h == R ? -1.0f : 1.0f;
            const vec3 side(x, 1, 1), S = apply(b[Chest], rest.shoulder * side - rest.hips), P = up(q.hand[h]);
            const float ua = glm::distance(rest.shoulder, rest.elbow) * 1.03f, fa = glm::distance(rest.elbow, rest.palm) * 1.03f;
            const vec3 E = bend(S, P, ua, fa, vec3(x * 0.9f, -0.5f, -0.75f));
            const vec3 bent = (S + P) * 0.5f - E, inner = glm::normalize(bent * 8.0f + forward * 0.30f);
            b[static_cast<size_t>(ArmR + h)] = boneFrame(S, E - S, inner, glm::distance(S, E));
            b[static_cast<size_t>(ForeR + h)] = boneFrame(E, P - E, inner, glm::distance(E, P));
            const vec3 off = P - grip, along = P - E;
            const bool holds = armed && glm::length(off - shaft * glm::dot(off, shaft)) < 0.05f;
            const vec3 cross = along - shaft * glm::dot(along, shaft);
            const mat4 palm = holds && glm::length(cross) > 0.02f ? boneFrame(P, cross, shaft) : boneFrame(P, along, inner + forward * 0.4f);
            b[static_cast<size_t>(HandR + h)] = palm;
            const float curl = holds ? 1.0f : q.curl[h], at_ = curl > 0 ? 0.32f * curl : 0.26f * curl, on = 0.95f * curl;      // knuckles, and the joints beyond
            const mat4 toHand = glm::inverse(boneFrame(hand.knuckle, hand.along, ahead));
            const vec3 middle = apply(toHand, hand.middle) * vec3(x, 1, 1), knuckle = apply(glm::inverse(boneFrame(rest.palm, hand.along, ahead)), hand.knuckle) * vec3(x, 1, 1);
            b[static_cast<size_t>(KnuckleR + h)] = palm * at(knuckle) * glm::rotate(mat4(1), -x * at_, ahead);
            b[static_cast<size_t>(FingerR + h)] = b[static_cast<size_t>(KnuckleR + h)] * at(middle) * glm::rotate(mat4(1), -x * on, ahead);

            const vec3 H = apply(b[Pelvis], rest.hip * side - rest.hips), A = up(q.foot[h]);
            const float th = glm::distance(rest.hip, rest.knee) * legs, sh = glm::distance(rest.knee, rest.ankle) * legs;
            const vec3 K = bend(H, A, th, sh, {x * 0.35f, 0, 1}), shin = (H + A) * 0.5f - K;
            const vec3 knees = glm::normalize(shin * -8.0f + vec3(x * 0.1f, 0, 0.30f));
            b[static_cast<size_t>(ThighR + h)] = boneFrame(H, K - H, knees, glm::distance(H, K));
            b[static_cast<size_t>(ShinR + h)] = boneFrame(K, A - K, knees, glm::distance(K, A));
            const float lifted = glm::clamp((q.foot[h].y - 0.055f) * 4.5f, 0.0f, 0.7f) * (q.foot[h].z < 0 ? 1.0f : 0.3f), knelt = q.hips.y < 0.27f && q.foot[h].z < -0.2f ? 0.9f : 0.0f;
            b[static_cast<size_t>(FootR + h)] = at(A) * euler(x * 0.22f, std::max(lifted, knelt), 0);
        }

        const float sway = std::sin(c.time * 1.3f + static_cast<float>(e.seed % 31)) * 0.03f, trail = std::min(speed, 3.0f) * 0.13f, crouch = q.hips.y < 0.2f ? 0.03f : std::max(0.0f, 0.385f - q.hips.y);
        float kicked = 0;       // a leg stretched back lifts the cape
        for (const int t : {ThighR, ThighL}) kicked = std::max(kicked, std::atan2(-b[static_cast<size_t>(t)][1].z, -b[static_cast<size_t>(t)][1].y));
        const vec3 top(0, 0.87f, -0.06f), tail(0, 0.58f, -0.13f);
        b[CapeTop] = at(apply(b[Chest], top - rest.hips)) * euler(q.twist * 0.9f, q.lean * 1.05f + 0.05f + trail * 0.7f + crouch * 1.4f, q.roll * 0.6f + sway * 0.4f);
        b[CapeTail] = at(apply(b[CapeTop], tail - top)) * euler(q.twist * 0.7f, std::max(q.lean, 0.0f) * 0.70f + trail * 1.5f + std::min(kicked, 1.2f) * 0.55f + crouch * 3.0f + sway + std::sin(c.time * 7.0f + static_cast<float>(e.seed % 17)) * trail * 0.25f, sway);

        // The flap in front rides on whichever thigh is lifted higher.
        float raised = 0;
        for (const int t : {ThighR, ThighL}) raised = std::max(raised, std::atan2(b[static_cast<size_t>(t)][1].z, -b[static_cast<size_t>(t)][1].y));
        b[Apron] = at(apply(b[Pelvis], vec3(0, 0.545f, 0.09f) - rest.hips)) * euler(q.twist * 0.4f, -std::clamp(raised * 0.9f, -0.2f, 1.5f), 0);

        Person p{};
        const auto& unrest = figures_->unrest[static_cast<size_t>(build)];
        for (size_t i = 0; i < b.size(); ++i) {
            const mat4 m = glm::transpose(stand * b[i] * unrest[i]);
            for (size_t k = 0; k < 3; ++k) p.bone[i * 3 + k] = m[static_cast<glm::length_t>(k)];
        }
        const auto roll = [&](uint32_t salt) { return engine::hash01(e.seed + salt); };
        const bool old = elder(e, child);
        const vec4 pigment(tribeColor(e.owner), 1), skin = pick(kSkinTones, e.seed + 41), hair = old ? pick(kGreyTones, e.seed + 23) : pick(kHairTones, e.seed + 23);
        const auto dye = [&p](Stuff s) -> vec4& { return p.dye[static_cast<size_t>(s)]; };
        dye(Stuff::Skin) = sick ? glm::mix(skin, vec4(0.62f, 0.62f, 0.50f, 1), 0.5f) : skin;
        dye(Stuff::Hair) = hair;
        dye(Stuff::Fur) = pick(kPeltTones, e.seed + 47) * 1.15f;
        dye(Stuff::Hide) = pick(kHideTones, e.seed + 43);
        if (she || child) dye(Stuff::Hide) = glm::mix(dye(Stuff::Hide), vec4(0.64f, 0.57f, 0.45f, 1), 0.35f + 0.5f * roll(44));      // well-scraped, pale
        dye(Stuff::Bone) = ::game::dye(0xd8c9a6);
        dye(Stuff::Eye) = pick(kEyeTones, e.seed + 61);
        dye(Stuff::Pigment) = pigment * 1.12f;
        dye(Stuff::Plain) = vec4(1);
        p.params = {static_cast<float>(e.seed % 64), 1, old ? 1 : 0, 0};
        p.origin = {vec3(stand[3]), roll(71)};
        p.level = c.out.frame.right.w > kPortraitPixels ? 2 : c.out.frame.right.w > 105 ? 1 : 0;

        const float style = roll(17), other = roll(18);
        p.wear(child ? Wear::ChildBody : she ? Wear::WomanBody : Wear::ManBody);
        const Clothes has = clothes(c, e);
        p.params.w = has.coat ? 1 : 0;
        const auto fit = [&](Wear man) { p.wear(static_cast<Wear>(static_cast<int>(man) + static_cast<int>(build))); };
        fit(has.coat ? Wear::ManCoat : has.shirt ? Wear::ManShirt : Wear::ManGarb);
        fit(has.boots ? Wear::ManBoots : Wear::ManShoes);
        if (has.legs) fit(Wear::ManLegs);
        if (child) {
            p.wear(Wear::FaceChild);
            p.wear(has.coat ? Wear::Hood : Wear::Mop);
        } else {
            if (old) p.wear(she ? Wear::FaceCrone : Wear::FaceSage);
            else p.wear(she ? (other < 0.5f ? Wear::FaceSharp : Wear::FaceSoft) : other < 0.5f ? Wear::FaceHawk : Wear::FaceBroad);
            const bool hood = hunter && style < 0.55f;
            const bool strand = adorned(c.w, e) || (c.view.lineUp && roll(87) < 0.35f), hooded = has.coat && !hood && roll(26) < 0.72f;
            if (hood) p.wear(Wear::WolfHood);
            else if (hooded) p.wear(Wear::Hood);
            else if (she) p.wear(style < 0.75f ? Wear::Braids : Wear::Loose);
            else p.wear(roll(19) < 0.36f ? Wear::Mane : roll(19) < 0.68f ? Wear::Topknot : Wear::Ropes);
            if (!she && roll(20) < 0.80f) p.wear(roll(20) < 0.45f ? Wear::BeardLong : Wear::BeardShort);
            if (has.coat) {
                if (!hooded) p.wear(Wear::Cowl);
            } else {
                if (strand) p.wear(has.shirt ? she ? Wear::WomanIvory : Wear::ManIvory : Wear::Beads);
                if (hunter) p.wear(Wear::Mantle), p.wear(Wear::Cape);
                else if (roll(21) < (has.chill == 0 ? 0.0f : has.chill == 1 ? has.shirt ? 0.35f : 0.80f : 1.0f)) p.wear(Wear::Cape), p.wear(Wear::Mantle);
                if (!strand && !has.shirt && !she) p.wear(Wear::Teeth);
            }
            if (!hood && !hooded && (hunter || roll(22) < 0.3f)) p.wear(Wear::Feathers);
        }
        const int warlike[] = {1, 2, 5, 3}, peaceful[] = {0, 3, 4, 1, 0, 4};
        p.look = {child ? 0.0f : static_cast<float>(hunter ? warlike[static_cast<size_t>(roll(29) * 4)] : peaceful[static_cast<size_t>(roll(29) * 6)]),
                  child ? 0.0f : 1.0f + std::floor(roll(30) * 3), child ? 0.55f : 0.6f + 0.4f * roll(31), down ? 0.85f : 1.0f};
        c.out.people.push_back(p);
        return b[Head] * unrest[Head];
    }

    // A row of sample people for the studio, so that every kind can be judged side by side.
    void lineUp(Ctx& c) {
        const Entity* like = nullptr;
        for (const Entity& e : c.w.entities()) if (isHuman(e.type) && !c.w.child(e)) { like = &e; break; }
        if (!like) return;
        const int first = c.view.lineUpOnly;                    // one of them alone, for a portrait
        for (int i = std::max(first, 0); i < (first < 0 ? 8 : first + 1); ++i) {
            Entity e = *like;
            e.id.v = 0xFFFF0000u + static_cast<uint32_t>(i);
            e.seed = static_cast<uint32_t>(c.view.lineUp) * 100 + static_cast<uint32_t>(i) * 7 + 1;
            e.type = i < 4 ? Type::Hunter : Type::Gatherer;
            e.grownAt = i == 5 && c.view.lineUp % 2 == 0 ? c.w.now() + 9999 : 0;
            e.name = static_cast<decltype(e.name)>(i % 4 == 3 || i == 6 ? 1 : 0);
            e.task = Task::Idle, e.work = Work::None, e.target = {}, e.cargo = 0, e.prev = e.pos, e.hp = def(e.type).hp, e.warmth = kWarm, e.sick = 0;
            const vec2 at = c.cam.target + vec2(0.7071f, -0.7071f) * (first < 0 ? static_cast<float>(i) - 3.5f : 0.0f) * 0.72f;
            if (c.view.lineUpWork) {            // each at another kind of work, or walking on the spot
                posing_ = (i + 8 * (c.view.lineUpWork - 1)) % 19;
                e.workTick = static_cast<int>(c.w.now()) % 26;
                if (posing_ == static_cast<int>(Act::Walk)) mem_[e.id.v].odometer = c.time * 1.4f;
            }
            draw(c, e, {at.x, c.ground(at), at.y}, kPi / 4);
            posing_ = -1;
        }
    }

    bool farFromFire(const Entity& e) const {
        return std::none_of(fires_.begin(), fires_.end(), [&](Vec2 f) { return distance(f, e.pos) < 6; });
    }

    void flame(Ctx& c, const Entity& e, vec3 tip, const mat4& body, vec3 hand) {
        c.out.add(M::Torch, instance(body * glm::translate(mat4(1), hand)));
        const float flick = 0.85f + 0.15f * std::sin(c.time * 13 + static_cast<float>(e.seed % 50)) * std::sin(c.time * 7.3f);
        const float seed = engine::hash01(e.seed);
        c.out.particles.push_back({tip + vec3(0, 0.03f, 0), 0.085f * flick, {0.85f, 0.3f, 0.06f, 0.95f}, Flame, 0, seed, 0});
        c.out.particles.push_back({tip + vec3(std::sin(c.time * 9) * 0.015f, 0.085f, 0), 0.05f * flick, {0.95f, 0.48f, 0.08f, 0.9f}, Flame, 0, seed, 0});
        c.out.particles.push_back({tip + vec3(0, 0.025f, 0), 0.04f, {1.0f, 0.78f, 0.3f, 1}, Flame, 0, seed, 0});
        if (c.dt > 0 && Effects::random() < c.dt * 3)
            burst(c, tip + vec3(0, 0.1f, 0), 1, Spark, {1.0f, 0.6f, 0.15f, 1}, 0.012f, 0.2f, 0.7f, 0.7f, 0, false);
        if (static_cast<int>(e.owner) == c.view.player && torchLights_ < 5) {
            ++torchLights_;
            c.light(tip + vec3(0, 0.25f, 0), 4.0f, vec3(1.0f, 0.55f, 0.22f) * flick);
        }
    }

    // Dust, breath, ripples, and the marks of the fallen.
    static void atmosphere(Ctx& c, const Entity& e, Memory& m, vec3 at, const mat4& body, const mat4& head, Act act,
                           bool moving, float speed, bool wading, float breathe) {
        if (e.task == Task::Down && !dead_) {
            const float left = glm::clamp(1 - (static_cast<float>(c.w.now() - e.downedAt) + c.alpha) / kDownedTicks, 0.0f, 1.0f);
            const float seed = engine::hash01(e.seed + 1);
            c.out.decals.push_back({{at.x, at.y + 0.03f, at.z}, 0.42f, {0.2f, 0.03f, 0.02f, 0.6f}, Puff, 1, seed, 1});
            c.out.decals.push_back({{at.x + 0.2f, at.y + 0.035f, at.z - 0.12f}, 0.2f, {0.2f, 0.03f, 0.02f, 0.55f}, Puff, 2, seed, 1});
            const float throb = 1 + 0.18f * std::pow(std::max(0.0f, std::sin(c.time * (3 + 5 * (1 - left)))), 4.0f);
            c.out.particles.push_back({at + vec3(0, 0.95f + breathe * 0.02f, 0), 0.11f * throb, {0.68f, 0.1f, 0.07f, 0.25f + 0.75f * left}, Heart, 0, 0.3f, 0});
        }
        if (c.dt <= 0) return;
        if (wading && act != Act::Fish && Effects::random() < c.dt * (moving ? 5 : 0.7f)) ripple(c, at, 0.12f, 0.35f, 1.0f);
        if (act == Act::Walk && speed > 1.85f && !wading) {
            const float steps = m.odometer / 0.55f, frac = steps - std::floor(steps);
            if (frac < speed * c.dt / 0.55f)
                burst(c, at + vec3(0, 0.05f, 0), 3, Puff, {0.62f, 0.52f, 0.38f, 0.5f}, 0.06f, 0.35f, 0.25f, 0.55f, 0, false);
        }
        if ((c.snow > 0.4f || c.w.temperature() < 6 || e.warmth < 300) && act != Act::Down) {
            m.breath -= c.dt;
            if (m.breath <= 0) {
                m.breath = act == Act::Walk ? 1.1f : 2.2f;
                const mat4 mouth = body * head;
                Effects::Spec s;
                s.look = {apply(mouth, {0, 0.972f, 0.115f}), 0.024f, {0.86f, 0.88f, 0.9f, 0.34f}, Puff, 0, Effects::random(), 0};
                s.velocity = glm::vec3(mouth * vec4(0, 0, 0.28f, 0)) + vec3(0, 0.09f, 0);
                s.drag = 1.4f, s.grow = 0.09f, s.life = 1.1f;
                c.fx.spawn(s);
            }
        }
    }
};
}  // namespace

std::unique_ptr<Part> makePeople(const Models& m) { return std::make_unique<People>(m.figures); }
}  // namespace game
