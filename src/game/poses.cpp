#include "game/poses.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <vector>
#include "engine/mesh.h"

namespace game {
using glm::vec2, glm::vec3;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();

float smooth(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float ramp(float t, float from, float to) { return smooth((t - from) / (to - from)); }
float swell(float t, float from, float to) { const float k = std::clamp((t - from) / (to - from), 0.0f, 1.0f); return std::sin(k * kPi); }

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
    float u = std::clamp((t - a.t) / std::max(b.t - a.t, 1e-3f), 0.0f, 1.0f);
    u = b.ease > 0 ? std::pow(u, 1 + 2 * b.ease) : b.ease < 0 ? 1 - std::pow(1 - u, 1 - 2 * b.ease) : smooth(u);
    return blendPose(a.p, b.p, u);
}

// Strength runs through a body from the ground up: feet and hips move first, then the ribs and the arms, and the head comes last.
Pose perform(const std::vector<Key>& keys, float u, float lead = 1.3f, float lag = 0.9f) {
    Pose p = sample(keys, u);
    const Pose early = sample(keys, u + lead), late = sample(keys, u - lag);
    p.hips = early.hips, p.tuck = early.tuck, p.turn = early.turn, p.list = early.list;
    for (int h = 0; h < 2; ++h) p.foot[h] = early.foot[h], p.heel[h] = early.heel[h], p.knee[h] = early.knee[h], p.toe[h] = early.toe[h];
    p.nod = late.nod, p.look = late.look, p.tilt = late.tilt;
    return p;
}

// Both hands stay on the shaft, however far along it they have slid.
void onShaft(Pose& p, bool both = true) {
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip + p.shaft * glm::dot(p.hand[R] - p.grip, p.shaft);
    if (both) p.hand[L] = p.grip + p.shaft * glm::dot(p.hand[L] - p.grip, p.shaft);
}
void hold(Pose& p, float right, float left) { const vec3 s = glm::normalize(p.shaft); p.hand[R] = p.grip + s * right, p.hand[L] = p.grip + s * left; }

// Knees bent, the feet apart, the left one ahead.
void stance(Pose& p, float hipY, float spread = 0.12f, float stagger = 0.08f) {
    p.hips.y = hipY;
    p.foot[R] = {-spread, 0.05f, -stagger}, p.foot[L] = {spread, 0.05f, stagger};
    p.toe[R] = 0.42f, p.toe[L] = 0.16f;
}

// On the right knee, the left foot before it.
void kneel(Pose& p) {
    p.hips = {0.005f, 0.215f, -0.05f};
    p.foot[R] = {-0.095f, 0.05f, -0.265f}, p.heel[R] = 1.25f, p.toe[R] = 0.05f;
    p.foot[L] = {0.125f, 0.05f, 0.145f}, p.toe[L] = 0.30f, p.knee[L] = 0.10f;
}

// The face of somebody who lays all their strength into one moment.
void strain(Pose& p, float k) { p.effort = k, p.frown = 0.75f * k, p.jaw = 0.22f * k, p.smile = -0.3f * k, p.shut[R] = p.shut[L] = 0.35f * k; }
}  // namespace

// --- the walk --------------------------------------------------------------------------------

Manner mannerOf(uint32_t seed, Build b, bool old, bool hunter) {
    const auto vary = [&](uint32_t salt, float by) { return 1 + by * (engine::hash01(seed * 7u + salt) * 2 - 1); };
    Manner m{vary(1, 0.35f), vary(2, 0.35f), vary(3, 0.30f), vary(4, 0.20f), 0.10f + 0.16f * engine::hash01(seed + 5), 0.05f * (engine::hash01(seed + 6) - 0.4f), 0.055f};
    if (b == Build::Man) m.sway *= 0.85f, m.wide = 0.066f, m.toes += 0.08f;
    if (b == Build::Woman) m.sway *= 1.30f, m.wide = 0.044f, m.toes *= 0.7f;
    if (b == Build::Child) m.bounce *= 1.5f, m.swing *= 1.35f, m.lift *= 1.3f;
    if (hunter) m.bounce *= 0.75f, m.swing *= 0.85f, m.stoop += 0.03f;                 // used to not being heard
    if (old) m.bounce *= 0.6f, m.swing *= 0.55f, m.lift *= 0.55f, m.stoop += 0.17f, m.sway *= 0.7f;
    return m;
}

namespace {
struct Step { float z, y, heel; };      // of one foot, along the way: the ground speed is that of the body, so nothing slides

Step stepping(float q, float duty, float cycle, float lift, float push, float strike) {
    const float reach = cycle * duty;
    if (q < duty) {             // down: heel first, then flat, then rolling off over the ball
        const float k = q / duty;
        return {reach * (0.5f - k), 0.05f, k < 0.16f ? -strike * (1 - smooth(k / 0.16f)) : push * std::pow(std::max((k - 0.50f) / 0.50f, 0.0f), 1.6f)};
    }
    const float w = (q - duty) / (1 - duty), back = -reach * (1 - duty) / duty;        // through the air: it leaves and lands with the speed of the ground
    const float w2 = w * w, w3 = w2 * w;
    const float z = -0.5f * reach * (2 * w3 - 3 * w2 + 1) + back * (w3 - 2 * w2 + w) + 0.5f * reach * (3 * w2 - 2 * w3) + back * (w3 - w2);
    const float up = std::pow(std::sin(std::pow(w, 0.72f) * kPi), 1.25f);
    return {z, 0.05f + lift * up, glm::mix(push * (1 - 0.35f * w) * (1 + 0.25f * std::sin(w * kPi)), -strike, smooth(w * 1.12f))};
}
}  // namespace

void gait(Pose& p, const Stature& who, float phase, float run, float limp, bool skips, const Manner& m, const Heading& to) {
    const float a = phase * kTau, duty = glm::mix(0.60f, 0.36f, run), cycle = glm::mix(kStride, kLope, run);
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f, q = glm::fract(phase + (h == R ? 0.0f : 0.5f)), hurt = h == L ? limp : 0.0f;
        const Step s = stepping(q, duty, cycle, glm::mix(0.060f, 0.185f, run) * m.lift * (1 - 0.65f * hurt), glm::mix(0.92f, 1.10f, run) * (1 - 0.7f * hurt), glm::mix(0.34f, 0.08f, run) * (1 - hurt));
        const float far = s.z * (1 - 0.25f * hurt) * to.part;
        p.foot[h] = {x * (glm::mix(m.wide, m.wide * 0.55f, run) + 0.030f * std::abs(to.way.x)) + far * to.way.x, s.y, far * to.way.y + 0.012f};
        p.heel[h] = s.heel * to.part * std::abs(to.way.y), p.toe[h] = m.toes * (1 - 0.5f * run);
    }
    const float c1 = std::cos(a), s1 = std::sin(a), mid = glm::mix(0.0f, 0.18f, run);
    // The hips fall and rise twice in a cycle, swing over the leg that carries, drop on the side that does not, and turn with the leg that reaches out.
    p.hips = {-0.024f * m.sway * s1 * (1 - 0.5f * run),
              glm::mix(0.378f - 0.013f * m.bounce * std::cos(2 * a - 0.5f), 0.352f - 0.034f * m.bounce * std::cos(2 * (a - mid * kTau)), run), 0.010f * std::cos(2 * a + 0.6f)};
    p.turn = glm::mix(0.17f, 0.20f, run) * std::cos(a - 0.15f) * to.part;
    p.list = -0.085f * m.sway * std::sin(a - 0.20f) * (1 - 0.35f * run);
    p.tuck = glm::mix(-0.02f, 0.05f, run);
    // The ribs turn against them a little later, and the head keeps still above it all.
    p.twist = -glm::mix(0.17f, 0.30f, run) * std::cos(a - 0.42f) * m.swing * to.part;
    p.roll = 0.045f * m.sway * std::sin(a - 0.35f);
    p.lean = (to.back ? -0.030f : glm::mix(0.085f, 0.33f, run) * to.part) + m.stoop - 0.020f * std::cos(2 * a);       // backwards one sits back a little
    p.look = -0.35f * p.twist, p.tilt = -0.30f * p.roll;
    p.nod = glm::mix(0.01f, -0.10f, run) - 0.35f * m.stoop + 0.018f * m.bounce * std::cos(2 * a - 1.4f);
    for (int h = 0; h < 2; ++h) {
        const float k = (h == R ? -1.0f : 1.0f) * std::cos(a - 0.30f) * to.part, late = (h == R ? -1.0f : 1.0f) * std::cos(a - 0.85f) * to.part;         // the forearm trails behind the upper arm
        const float ahead = glm::mix(0.03f + 0.46f * k * m.swing, -0.10f + 0.80f * k, run), crook = glm::mix(0.34f + 0.22f * late * m.swing, 1.50f + 0.28f * late, run);
        p.hand[h] = dangle(p, who, h, ahead, glm::mix(0.13f, 0.22f, run), std::max(crook, 0.08f), glm::mix(0.25f, 0.50f, run) + 0.15f * std::max(k, 0.0f));
        p.curl[h] = glm::mix(0.22f, 0.80f, run), p.wrist[h] = 0.10f - 0.10f * late, p.elbow[h] = 0.10f * run;
        p.shrug[h] = 0.02f + 0.03f * std::max(k, 0.0f);
    }
    p.effort = 0.35f * run, p.breath = std::sin(a * 0.5f) * (0.4f + 0.6f * run), p.jaw = 0.25f * run;
    if (skips) p.hips.y += std::abs(s1) * 0.055f, p.tilt += c1 * 0.12f, p.smile = 0.6f;
    if (limp > 0) {
        const float bad = std::max(0.0f, std::sin((phase + 0.42f) * kTau)) * limp;     // the body falls off the bad leg as fast as it can
        p.hips.y -= bad * 0.045f, p.hips.x -= bad * 0.030f, p.roll += 0.05f * limp + bad * 0.16f, p.lean += 0.13f * limp, p.nod += 0.10f * limp + 0.10f * bad;
        p.hand[L] = glm::mix(p.hand[L], vec3(0.115f, 0.400f, 0.075f), limp), p.curl[L] = 0.35f, p.elbow[L] = 0.35f;                 // holding what hurts
        p.frown = 0.8f * limp, p.jaw += 0.25f * bad;
    }
}

// --- standing --------------------------------------------------------------------------------

namespace {
// The weight is on one leg, whose hip juts out; the other is only parked. What the hips do the shoulders undo.
Pose atEase(const Stature& who, float f, float breathe) {
    Pose p;
    const int free = f > 0 ? L : R, on = 1 - free;             // the leg that rests
    p.breath = breathe;
    p.hips = {-0.030f * f, 0.392f, 0.002f};
    p.list = -0.115f * f, p.turn = -0.10f * f, p.tuck = -0.06f;
    p.roll = 0.050f * f, p.twist = 0.09f * f, p.lean = 0.005f - 0.012f * breathe;
    p.tilt = -0.045f * f, p.nod = 0.03f;
    p.foot[on] = {-0.062f * f, 0.05f, -0.018f}, p.toe[on] = 0.18f;
    p.foot[free] = {0.128f * f, 0.05f, 0.058f}, p.toe[free] = 0.52f, p.knee[free] = 0.10f;
    for (int h = 0; h < 2; ++h) {
        p.shrug[h] = 0.015f + 0.018f * breathe;
        p.hand[h] = dangle(p, who, h, h == free ? 0.12f : 0.02f, 0.15f + 0.02f * breathe, h == free ? 0.38f : 0.26f, 0.35f);
        p.curl[h] = 0.24f, p.wrist[h] = 0.12f;
    }
    return p;
}
}  // namespace

Pose idle(const Stature& who, int way, float side, float t, float breathe) {
    const float f = side > 0 ? 1.0f : -1.0f;
    const int free = f > 0 ? L : R, on = 1 - free;
    const float k = way == 0 ? 0 : 1;
    Pose p = atEase(who, f, breathe);
    const auto beside = [&](int h) { return h == R ? -1.0f : 1.0f; };
    const float lift = 0.014f * breathe;
    switch (way) {
        case 1:         // a fist on the hip that juts
            p.hand[on] = {beside(on) * 0.150f + p.hips.x, 0.492f, -0.010f}, p.curl[on] = 0.55f, p.elbow[on] = 0.42f, p.wrist[on] = -0.55f, p.thumb[on] = {0, -0.2f, -1};
            p.roll *= 1.5f, p.shrug[on] = 0.10f;
            break;
        case 2:         // arms folded
            p.lean = -0.045f, p.nod = 0.05f, p.list *= 0.7f;
            p.hand[R] = {0.108f, 0.584f + lift, 0.092f}, p.hand[L] = {-0.112f, 0.628f + lift, 0.122f};           // the one tucked in behind the other arm, the other laid on it
            p.thumb[R] = {0, 1, 0.2f}, p.thumb[L] = {0, 1, 0.3f}, p.curl[R] = 0.35f, p.curl[L] = 0.60f, p.wrist[L] = 0.65f, p.wrist[R] = 0.55f, p.elbow[R] = 0.22f, p.elbow[L] = 0.22f, p.shrug[R] = p.shrug[L] = 0.02f;
            break;
        case 3:         // one hand holding the other wrist, low in front
            p.hand[R] = {0.010f, 0.448f, 0.148f}, p.hand[L] = {-0.030f, 0.474f, 0.146f}, p.thumb[R] = {1, 0.4f, 0}, p.thumb[L] = {-1, 0.4f, 0};
            p.curl[R] = 0.25f, p.curl[L] = 0.65f, p.lean = 0.02f, p.nod = 0.08f;
            break;
        case 4:         // looking out from under a hand
            p.hand[free] = {beside(free) * 0.052f, 0.905f, 0.165f}, p.curl[free] = -0.55f, p.thumb[free] = {0, -0.2f, -1}, p.elbow[free] = 0.75f, p.wrist[free] = 0.10f;
            p.lean = -0.03f, p.nod = -0.07f, p.look = 0.35f * std::sin(t * 0.55f), p.shrug[free] = 0.10f, p.shut[R] = p.shut[L] = 0.25f, p.frown = 0.35f;
            break;
        case 5:         // the hand at the chin, the other under the elbow
            p.hand[free] = {beside(free) * 0.024f, 0.795f, 0.128f}, p.hand[on] = {beside(free) * 0.080f, 0.555f, 0.128f};
            p.thumb[free] = {-beside(free) * 0.5f, 1, 0}, p.thumb[on] = {0, 1, 0}, p.curl[free] = 0.55f, p.curl[on] = 0.35f, p.elbow[free] = -0.3f;
            p.nod = 0.10f, p.tilt = 0.09f * f, p.frown = 0.3f;
            break;
        case 6: {       // a good stretch: up on the toes, the back hollow, a yawn
            const float up = swell(std::fmod(t, 7.0f), 0.6f, 5.2f), far = std::pow(up, 0.7f);
            for (int h = 0; h < 2; ++h) {
                const vec3 high(beside(h) * (0.150f + 0.05f * std::sin(t * 1.3f)), 1.085f, -0.050f);
                p.hand[h] = glm::mix(p.hand[h], high, far) + vec3(beside(h) * 0.13f, 0, 0.12f) * std::sin(far * kPi);
                p.heel[h] = 0.42f * up, p.curl[h] = glm::mix(0.24f, 0.9f, far), p.elbow[h] = 0.4f * std::sin(far * kPi), p.thumb[h] = vec3(0, 0, -1) * far;
            }
            p.lean = -0.17f * up, p.tuck = -0.10f * up, p.nod = -0.22f * up, p.list *= 1 - up, p.roll *= 1 - up;
            p.jaw = 0.95f * ramp(up, 0.45f, 0.95f), p.shut[R] = p.shut[L] = ramp(up, 0.35f, 0.8f), p.wonder = 0.5f * up, p.breath = up;
            break;
        }
        case 7: {       // scratching the back of the head
            const float rub = std::sin(t * 13) * ramp(std::sin(t * 1.6f), -0.2f, 0.4f);
            p.hand[on] = {beside(on) * (0.088f + 0.008f * rub), 0.915f + 0.012f * rub, -0.035f}, p.curl[on] = 0.45f, p.elbow[on] = 0.60f, p.thumb[on] = {0, -1, 0}, p.shrug[on] = 0.10f;
            p.nod = 0.17f, p.tilt = -beside(on) * 0.13f, p.look = beside(free) * 0.16f, p.lean = 0.05f;
            break;
        }
        case 8: {       // both fists in the small of the back, easing it
            const float ease_ = 0.5f + 0.5f * std::sin(t * 0.9f);
            for (int h = 0; h < 2; ++h) p.hand[h] = {beside(h) * 0.092f, 0.520f, -0.090f}, p.curl[h] = 0.8f, p.elbow[h] = 0.30f, p.wrist[h] = -0.4f, p.thumb[h] = {beside(h), 0.4f, 0};
            p.lean = -0.10f - 0.09f * ease_, p.tuck = 0.10f * ease_, p.nod = -0.10f * ease_, p.list *= 0.3f, p.hips.z += 0.02f * ease_, p.shut[R] = p.shut[L] = 0.7f * ease_, p.jaw = 0.12f * ease_;
            break;
        }
        default: break;
    }
    (void)k;
    return p;
}

Pose leaning(const Stature& who, int way, float t, float breathe) {
    Pose p = atEase(who, way == 1 ? -1.0f : 1.0f, breathe);
    switch (way) {
        default:        // planted beside the foot
            p.grip = {-0.268f, 0.640f, 0.105f}, p.shaft = {-0.03f, 1, -0.02f};
            p.hand[R] = p.grip, p.elbow[R] = 0.18f, p.shrug[R] = 0.05f;
            break;
        case 1:         // both hands on it, the weight hung forward
            p.grip = {0.010f, 0.640f, 0.215f}, p.shaft = {0.02f, 1, -0.10f};
            p.hand[R] = p.grip, p.hand[L] = p.grip + glm::normalize(p.shaft) * 0.105f;
            p.lean = 0.13f, p.nod = -0.04f, p.hips.z = -0.030f, p.shrug[R] = p.shrug[L] = 0.12f, p.curl[L] = 1;
            break;
        case 2:         // over the shoulder
            p.grip = {-0.135f, 0.610f, 0.165f}, p.shaft = glm::normalize(vec3(-0.22f, 0.62f, -0.72f));
            p.hand[R] = p.grip, p.elbow[R] = -0.2f, p.lean = -0.02f;
            break;
        case 3:         // across the neck like a yoke, the wrists hung over it
            p.grip = {0, 0.788f, -0.075f}, p.shaft = {1, 0.05f, 0};
            p.hand[R] = {-0.265f, 0.800f, -0.045f}, p.hand[L] = {0.265f, 0.826f, -0.045f};
            p.curl[R] = p.curl[L] = 0.30f, p.wrist[R] = p.wrist[L] = 0.6f, p.elbow[R] = p.elbow[L] = -0.4f, p.nod = 0.12f, p.lean = 0.03f;
            break;
    }
    p.hand[R].y += 0.0f * t;
    return p;
}

// --- work ------------------------------------------------------------------------------------

// A sideways felling stroke. The weight goes back onto the right foot, then through the hips into the blade.
Pose chopTree(float u, float s, float c, vec3 hit) {
    Pose rest;
    stance(rest, 0.355f, 0.135f, 0.115f);
    rest.lean = 0.15f, rest.twist = -0.12f, rest.nod = 0.05f, rest.hips.x = -0.01f;
    rest.grip = {-0.09f, 0.455f, 0.215f}, rest.shaft = {-0.30f, 0.62f, 0.70f}, rest.edge = {1, 0, 0};
    hold(rest, 0.16f, -0.07f);
    Pose wind = rest;
    wind.hips = {-0.055f, 0.350f, -0.045f}, wind.turn = -0.30f, wind.list = 0.08f;
    wind.twist = -0.95f, wind.lean = 0.02f, wind.roll = 0.10f, wind.look = 0.36f, wind.root = {0, 0, -0.04f};
    wind.heel[L] = 0.38f, wind.knee[L] = -0.05f;
    wind.grip = {-0.245f, 0.640f, -0.030f}, wind.shaft = {-0.62f, 0.52f, -0.55f}, wind.edge = {0.55f, 0, -0.75f};
    hold(wind, 0.22f, -0.06f);
    wind.breath = 1, wind.frown = 0.4f;
    Pose coil = wind;
    coil.twist = -1.12f, coil.lean = -0.04f, coil.hips = {-0.065f, 0.335f, -0.055f}, coil.turn = -0.38f, coil.look = 0.42f;
    coil.grip = {-0.265f, 0.675f, -0.070f}, coil.shaft = {-0.45f, 0.55f, -0.70f};
    hold(coil, 0.22f, -0.06f);
    Pose bite = rest;
    stance(bite, 0.285f, 0.135f, 0.135f);
    bite.hips = {0.050f, 0.285f, 0.050f}, bite.turn = 0.30f, bite.heel[R] = 0.72f, bite.toe[R] = 0.10f, bite.knee[R] = -0.10f;
    bite.twist = 0.34f, bite.lean = 0.48f, bite.roll = -0.10f, bite.look = -0.12f, bite.nod = 0.06f, bite.root = {0, 0, 0.05f};
    bite.shaft = glm::normalize(vec3(0.12f, -0.03f, 1)), bite.edge = {1, 0, -0.12f};
    bite.grip = hit - bite.shaft * 0.385f - vec3(0.1f, 0, 0) - bite.root;
    hold(bite, 0.06f, -0.06f);
    strain(bite, 1), bite.breath = -1;
    Pose deeper = bite;
    deeper.twist = 0.42f, deeper.lean = 0.53f, deeper.grip += vec3(0.02f, -0.012f, 0);
    hold(deeper, 0.05f, -0.06f);
    Pose wrench = bite;             // the blade sticks and is worked loose
    wrench.twist = -0.10f, wrench.lean = 0.14f, wrench.nod = 0.05f, wrench.hips = {-0.02f, 0.325f, -0.03f}, wrench.turn = -0.05f, wrench.heel[R] = 0.15f;
    wrench.grip = glm::mix(bite.grip, rest.grip, 0.6f) + vec3(-0.07f, 0.03f, -0.03f), wrench.shaft = {-0.25f, 0.2f, 0.95f};
    hold(wrench, 0.12f, -0.06f), strain(wrench, 0.5f);
    Pose p = perform({{0, 0, rest}, {s - 6, -0.4f, wind}, {s - 3, 0, coil}, {s, 0.7f, bite}, {s + 1.5f, -1, deeper}, {s + 4, 0, bite}, {s + 7, 0.3f, wrench}, {c, 0, rest}}, u);
    if (u > s && u < s + 4) {  // the haft rings in the hands
        const float k = std::sin(u * 9) * 0.014f * (1 - (u - s) / 4);
        p.grip.y += k, p.hand[R].y += k, p.hand[L].y += k, p.lean += k * 1.5f, p.tilt += k * 3, p.nod += k * 3;
    }
    onShaft(p);
    return p;
}

// Splitting and lopping the fallen trunk: up over the head, onto the toes, and down with the whole back.
Pose chopLog(float u, float s, float c, vec3 hit) {
    Pose rest;
    stance(rest, 0.345f, 0.150f, 0.055f);
    rest.lean = 0.20f, rest.nod = 0.22f, rest.toe[L] = 0.35f;
    rest.grip = {-0.01f, 0.43f, 0.22f}, rest.shaft = {0, 0.45f, 0.85f}, rest.edge = {0, -0.9f, 0.4f};
    hold(rest, 0.15f, -0.07f);
    Pose high = rest;
    high.hips = {0, 0.395f, 0.035f}, high.tuck = 0.10f, high.heel[R] = high.heel[L] = 0.22f;
    high.lean = -0.20f, high.nod = -0.02f;
    high.grip = {-0.05f, 0.985f, -0.015f}, high.shaft = {-0.18f, 0.42f, -0.88f}, high.edge = {0, 0.97f, 0.25f};
    hold(high, 0.10f, -0.06f);
    high.elbow[R] = high.elbow[L] = 0.10f, high.breath = 1, high.frown = 0.4f;
    Pose top = high;
    top.lean = -0.30f, top.tuck = 0.16f, top.hips = {0, 0.400f, 0.050f}, top.heel[R] = top.heel[L] = 0.34f, top.grip.z = -0.065f, top.shaft = {-0.20f, -0.10f, -0.97f};
    hold(top, 0.06f, -0.06f);
    Pose bite = rest;
    stance(bite, 0.245f, 0.165f, 0.055f);
    bite.hips = {0, 0.250f, -0.075f}, bite.tuck = 0.12f, bite.toe[L] = 0.40f, bite.knee[R] = bite.knee[L] = 0.12f;
    bite.lean = 0.66f, bite.nod = 0.12f;
    bite.shaft = glm::normalize(vec3(0, -0.45f, 0.9f)), bite.edge = {0, -0.9f, -0.45f};
    bite.grip = hit + vec3(0, 0.13f, 0) - bite.shaft * 0.39f;
    hold(bite, 0.05f, -0.06f), strain(bite, 1), bite.breath = -1;
    Pose follow = bite;
    follow.lean = 0.74f, follow.hips.y = 0.232f;
    Pose p = perform({{0, 0, rest}, {s - 6, -0.4f, high}, {s - 3, 0, top}, {s, 0.8f, bite}, {s + 1.5f, -1, follow}, {s + 5, 0, bite}, {c, 0, rest}}, u, 0.8f);
    if (u > s && u < s + 3) { const float k = std::sin(u * 9) * 0.01f; p.grip.y += k, p.hand[R].y += k, p.hand[L].y += k; }
    onShaft(p);
    return p;
}

// Both hands busy in the bush in turn, each fistful dropped into the basket at the belly.
Pose pickBerries(float u, float s, float c, float near) {
    Pose p;
    stance(p, 0.335f, 0.115f, 0.070f);
    p.lean = 0.27f, p.nod = 0.20f, p.tuck = 0.05f;
    const vec3 basket(0.02f, 0.43f, 0.205f);
    p.curl[R] = p.curl[L] = 0.35f;
    for (int h = 0; h < 2; ++h) {
        const float phase = glm::fract((u - s) / c + (h == R ? 0.0f : 0.5f));
        const float out = smooth(1 - std::abs(phase > 0.5f ? phase - 1 : phase) * 2.6f);
        const float x = h == R ? -1.0f : 1.0f;
        const vec3 bush(0.13f * x + 0.03f * std::sin(u * 0.7f), 0.44f + 0.10f * x * std::sin(u * 0.24f), near);
        p.hand[h] = glm::mix(basket + vec3(0.075f * x, 0.045f, 0), bush, out);
        p.hand[h].y += std::sin(out * kPi) * 0.07f - (out > 0.96f ? 0.025f : 0.0f);
        p.curl[h] = glm::mix(0.15f, 0.65f, phase < 0.5f ? 1.0f : 0.0f), p.wrist[h] = 0.35f * (1 - out), p.thumb[h] = vec3(-x, 0.5f, 0) * 0.8f;
        p.twist += -0.26f * x * out, p.turn += -0.08f * x * out;
        p.lean += 0.10f * out, p.hips.x += 0.022f * x * out, p.list += 0.05f * x * out;
        p.shrug[h] = 0.05f * out;
    }
    p.heel[R] = 0.25f * std::max(0.0f, p.twist * 3);
    p.look = p.twist * 0.55f, p.nod += 0.06f * std::sin(u * 0.33f);
    p.grip = basket;
    return p;
}

// Kneeling over the core: the hammerstone rises and cracks down.
Pose knap(float u, float s, float c) {
    Pose rest;
    kneel(rest);
    rest.lean = 0.34f, rest.nod = 0.34f, rest.curl[R] = rest.curl[L] = 0.6f;
    rest.hand[L] = {0.075f, 0.225f, 0.270f}, rest.thumb[L] = {-1, 0.3f, 0};
    rest.hand[R] = {-0.115f, 0.345f, 0.205f}, rest.thumb[R] = {1, 0.5f, 0};
    Pose up = rest;
    up.lean = 0.16f, up.twist = -0.36f, up.nod = 0.30f, up.look = 0.16f, up.shrug[R] = 0.10f, up.breath = 1;
    up.hand[R] = {-0.255f, 0.690f, 0.045f}, up.elbow[R] = 0.45f, up.thumb[R] = {0.3f, 1, 0}, up.wrist[R] = -0.45f;
    Pose hit = rest;
    hit.lean = 0.48f, hit.twist = 0.16f, hit.nod = 0.36f, hit.hips.y = 0.205f, hit.breath = -1;
    hit.hand[R] = {0.030f, 0.285f, 0.300f}, hit.wrist[R] = 0.35f;
    strain(hit, 0.7f);
    Pose bounce = hit;
    bounce.hand[R] = {-0.040f, 0.360f, 0.265f}, bounce.wrist[R] = -0.15f;
    Pose turn = rest;  // turns the lump to find the next edge
    turn.hand[L] = {0.045f, 0.325f, 0.235f}, turn.tilt = 0.20f, turn.nod = 0.28f, turn.lean = 0.26f, turn.hand[R] = {-0.105f, 0.300f, 0.215f}, turn.frown = 0.3f;
    return perform({{0, 0, rest}, {s - 4, -0.3f, up}, {s - 2, 0, up}, {s, 0.7f, hit}, {s + 3, -1, bounce}, {s + 7, 0, turn}, {c, 0, rest}}, u, 0.9f, 0.7f);
}

// Kneeling to take the carcass apart with a flake, long sawing pulls from the shoulder.
Pose butcher(float u, float s, float c) {
    Pose p;
    kneel(p);
    const float w = std::sin((u - s) / c * kTau), early = std::sin((u - s) / c * kTau + 0.5f), saw = w * 0.090f;
    p.lean = 0.56f - early * 0.12f, p.nod = 0.16f, p.twist = early * 0.24f, p.roll = -0.05f * w;
    p.hips.z = -0.05f - 0.018f * early, p.look = -0.10f * w;
    p.hand[R] = {-0.050f, 0.200f + 0.012f * std::cos((u - s) / c * kTau), 0.330f - saw}, p.hand[L] = {0.115f, 0.180f + std::max(0.0f, w) * 0.030f, 0.370f + saw * 0.25f};
    p.curl[R] = 0.75f, p.curl[L] = 0.55f, p.thumb[R] = {1, 0, 0.3f}, p.thumb[L] = {-1, 0.2f, 0}, p.elbow[R] = 0.25f + 0.2f * w, p.shrug[R] = 0.04f + 0.04f * w;
    p.effort = 0.35f + 0.25f * w, p.frown = 0.35f;
    return p;
}

// The patient hunter of the shallows: stock still, coil, strike, and hold the prize high.
// `water` is where the fish is, relative to the body.
Pose fish(float u, float s, float c, vec3 water, bool hit, float time) {
    const vec3 aim = glm::normalize(water - vec3(-0.15f, 0.85f, 0.0f));
    Pose ready;
    stance(ready, 0.315f, 0.140f, 0.130f);
    ready.lean = 0.34f, ready.nod = 0.12f, ready.twist = -0.30f, ready.turn = -0.15f, ready.look = 0.22f;
    ready.shaft = aim, ready.grip = {-0.250f, 0.830f, 0.0f}, ready.hand[R] = ready.grip, ready.elbow[R] = 0.35f, ready.shrug[R] = 0.10f;
    ready.hand[L] = {0.195f, 0.480f, 0.255f}, ready.curl[L] = -0.35f, ready.thumb[L] = {-1, 0.3f, 0}, ready.elbow[L] = 0.20f;
    Pose coil = ready;
    coil.lean = 0.18f, coil.twist = -0.80f, coil.turn = -0.32f, coil.look = 0.45f, coil.hips = {-0.045f, 0.325f, -0.055f}, coil.heel[L] = 0.25f;
    coil.grip = ready.grip - aim * 0.2f + vec3(-0.04f, 0.09f, 0), coil.hand[R] = coil.grip;
    coil.hand[L] = {0.140f, 0.570f, 0.370f}, coil.breath = 1;
    Pose stab = ready;
    stance(stab, 0.235f, 0.150f, 0.185f);
    stab.hips = {0.045f, 0.235f, 0.045f}, stab.turn = 0.25f, stab.heel[R] = 0.85f, stab.toe[R] = 0.15f;
    stab.lean = 0.84f, stab.twist = 0.38f, stab.look = -0.20f, stab.nod = -0.08f;
    stab.root = {0, 0, 0.05f};
    stab.grip = water - aim * 0.66f - stab.root, stab.hand[R] = stab.grip, stab.elbow[R] = 0;
    stab.hand[L] = {0.300f, 0.470f, -0.115f}, stab.curl[L] = -0.6f, stab.elbow[L] = 0.3f;
    strain(stab, 0.8f), stab.breath = -1;
    std::vector<Key> keys{{0, 0, ready}, {s - 12, 0, ready}, {s - 3, -0.5f, coil}, {s, 1, stab}, {s + 4, 0, stab}};
    if (hit) {
        Pose high;
        stance(high, 0.400f, 0.135f, 0.040f);
        high.hips = {-0.025f, 0.400f, 0.030f}, high.list = -0.10f, high.heel[L] = 0.15f;
        high.lean = -0.17f, high.roll = -0.06f, high.nod = -0.30f, high.look = -0.15f;
        high.grip = {-0.210f, 1.020f, 0.060f}, high.hand[R] = high.grip, high.shrug[R] = 0.18f;
        high.shaft = glm::normalize(vec3(0.08f, 0.82f, 0.56f));
        high.hand[L] = {0.290f, 0.830f, 0.045f}, high.curl[L] = 0.9f, high.elbow[L] = 0.35f;
        high.smile = 1, high.jaw = 0.55f, high.wonder = 0.6f, high.effort = 0.4f, high.breath = 1;
        Pose over = high;
        over.lean = -0.23f, over.grip.y += 0.05f, over.hand[R] = over.grip, over.hips.y = 0.415f, over.heel[R] = 0.25f, over.heel[L] = 0.40f;
        keys.insert(keys.end(), {{s + 13, 0, over}, {s + 17, 0, high}, {c - 9, 0, high}, {c, 0, ready}});
    } else {
        Pose slump;
        stance(slump, 0.365f, 0.12f, 0.05f);
        slump.lean = 0.46f, slump.nod = 0.55f, slump.shrug[R] = slump.shrug[L] = -0.10f, slump.smile = -0.8f, slump.shut[R] = slump.shut[L] = 0.5f, slump.breath = -1;
        slump.grip = {-0.215f, 0.375f, 0.130f}, slump.hand[R] = slump.grip;
        slump.shaft = glm::normalize(vec3(0.1f, -0.45f, 0.85f));
        slump.hand[L] = {0.165f, 0.300f, 0.165f};
        Pose shake = slump;
        shake.look = 0.42f, shake.tilt = 0.20f;
        keys.insert(keys.end(), {{s + 14, -0.6f, slump}, {s + 21, 0, shake}, {s + 28, 0, slump}, {c, 0, ready}});
    }
    Pose p = perform(keys, u);
    const float still = 1 - smooth((u - (s - 14)) / 4) * (u < s ? 1.0f : 0.0f);
    p.grip.x += std::sin(time * 1.3f) * 0.006f * still;
    p.grip.y += std::sin(time * 2.1f) * 0.007f * still;
    p.shaft = glm::normalize(p.shaft);
    if (u > s && u < s + 4) p.grip += p.shaft * std::sin(u * 8) * 0.014f;
    p.hand[R] = p.grip;
    return p;
}

Pose hammer(float u, float s, float c) {
    Pose rest;
    stance(rest, 0.300f, 0.135f, 0.095f);
    rest.lean = 0.36f, rest.nod = 0.16f, rest.curl[R] = 0.55f;
    rest.hand[L] = {0.110f, 0.420f, 0.325f}, rest.curl[L] = 0.4f, rest.thumb[L] = {-0.3f, 1, 0};
    rest.hand[R] = {-0.155f, 0.470f, 0.215f};
    Pose up = rest;
    up.lean = 0.14f, up.twist = -0.55f, up.turn = -0.15f, up.look = 0.20f, up.hips = {-0.030f, 0.320f, -0.030f}, up.breath = 1;
    up.hand[R] = {-0.250f, 0.850f, -0.050f}, up.elbow[R] = 0.35f, up.wrist[R] = -0.5f, up.shrug[R] = 0.12f;
    Pose hit = rest;
    hit.lean = 0.52f, hit.twist = 0.22f, hit.turn = 0.12f, hit.nod = 0.18f, hit.hips = {0.020f, 0.285f, 0.020f}, hit.heel[R] = 0.35f;
    hit.hand[R] = {-0.010f, 0.430f, 0.400f}, hit.wrist[R] = 0.25f, hit.breath = -1;
    strain(hit, 0.7f);
    Pose back = hit;
    back.hand[R] = {-0.070f, 0.510f, 0.345f};
    return perform({{0, 0, rest}, {s - 4, -0.4f, up}, {s - 2.5f, 0, up}, {s, 0.7f, hit}, {s + 3, -1, back}, {c, 0, rest}}, u);
}

// The digging stick: driven in with both hands and the weight of the body, then the clod is levered up.
Pose delve(float u, float s, float c, vec3 hit) {
    const vec3 down = glm::normalize(vec3(0.05f, -0.90f, 0.40f));
    Pose rest;
    stance(rest, 0.345f, 0.135f, 0.095f);
    rest.lean = 0.34f, rest.nod = 0.22f;
    rest.shaft = down, rest.grip = hit - down * 0.68f + vec3(0, 0, -0.03f);
    hold(rest, 0.25f, 0.03f);
    Pose up = rest;
    up.hips = {0, 0.385f, 0.010f}, up.heel[R] = 0.25f;
    up.lean = 0.10f, up.nod = 0.28f, up.breath = 1;
    up.grip = rest.grip + vec3(0, 0.17f, -0.03f);
    hold(up, 0.25f, 0.03f);
    Pose stab = rest;
    stance(stab, 0.290f, 0.145f, 0.120f);
    stab.lean = 0.56f, stab.nod = 0.14f, stab.tuck = 0.10f, stab.heel[R] = 0.35f;
    stab.grip = hit - down * 0.56f;
    hold(stab, 0.25f, 0.03f), strain(stab, 1), stab.breath = -1;
    Pose lever = stab;                                      // the handle down and back, the point comes up
    stance(lever, 0.262f, 0.150f, 0.120f);
    lever.lean = 0.42f, lever.nod = 0.26f;
    lever.shaft = glm::normalize(vec3(0.05f, -0.60f, 0.80f));
    lever.grip = hit - lever.shaft * 0.62f + vec3(0, 0.02f, 0);
    hold(lever, 0.25f, 0.03f), strain(lever, 0.6f);
    Pose p = perform({{0, 0, rest}, {s - 4, -0.4f, up}, {s - 2.5f, 0, up}, {s, 0.7f, stab}, {s + 2, 0, stab}, {s + 7, 0, lever}, {c, 0, rest}}, u, 0.8f);
    onShaft(p);
    return p;
}

// Shoulder to a boulder: both palms on the stone, the legs driving in slow surges.
Pose heave(float u, float r) {
    const float push = 0.5f - 0.5f * std::cos(u / 22 * kTau), late = 0.5f - 0.5f * std::cos((u - 3) / 22 * kTau);
    Pose p;
    p.hips = {0.012f * std::sin(u * 0.3f), 0.300f - 0.020f * push, -0.130f + 0.080f * push};
    p.tuck = 0.10f, p.lean = 0.78f + 0.12f * late, p.nod = -0.16f + 0.42f * push, p.roll = 0.03f * std::sin(u * 0.9f) * push, p.twist = 0.10f * std::sin(u / 44 * kTau);
    p.hand[R] = {-0.130f, r * 1.22f, 0.330f + 0.030f * push}, p.hand[L] = {0.130f, r * 1.29f, 0.330f + 0.030f * push};
    p.thumb[R] = {1, 0.6f, 0}, p.thumb[L] = {-1, 0.6f, 0}, p.wrist[R] = p.wrist[L] = -1.0f, p.elbow[R] = p.elbow[L] = 0.35f;
    p.foot[R] = {-0.100f, 0.05f, -0.420f}, p.foot[L] = {0.095f, 0.05f, -0.120f}, p.heel[R] = 0.55f + 0.35f * push, p.heel[L] = 0.10f + 0.25f * push, p.toe[R] = p.toe[L] = 0.10f;
    p.shrug[R] = p.shrug[L] = 0.10f + 0.12f * push;
    strain(p, 0.35f + 0.65f * push), p.breath = 1 - 2 * push;
    return p;
}

// Spear drill: draw back, lunge, recover.
Pose practise(float u) {
    Pose guard;
    stance(guard, 0.320f, 0.115f, 0.145f);
    guard.toe[R] = 0.85f, guard.hips.x = -0.012f;
    guard.lean = 0.17f, guard.twist = -0.52f, guard.turn = -0.22f, guard.look = 0.36f, guard.nod = -0.02f, guard.frown = 0.6f;
    guard.grip = {-0.165f, 0.470f, 0.030f}, guard.shaft = {0.07f, 0.12f, 1};
    hold(guard, 0, 0.235f);
    guard.elbow[R] = 0.25f;
    Pose draw = guard;
    draw.hips = {-0.045f, 0.310f, -0.055f}, draw.twist = -0.82f, draw.turn = -0.32f, draw.look = 0.50f, draw.lean = 0.10f, draw.grip = {-0.205f, 0.520f, -0.130f}, draw.heel[L] = 0.18f, draw.breath = 1;
    hold(draw, 0, 0.260f);
    Pose lunge = guard;
    stance(lunge, 0.245f, 0.105f, 0.235f);
    lunge.hips = {0.015f, 0.245f, 0.060f}, lunge.toe[R] = 0.55f, lunge.heel[R] = 0.70f;
    lunge.lean = 0.46f, lunge.twist = 0.24f, lunge.turn = 0.22f, lunge.look = -0.06f, lunge.nod = -0.14f, lunge.root = {0, 0, 0.1f};
    lunge.grip = {-0.060f, 0.480f, 0.265f}, lunge.shaft = {0.02f, 0.05f, 1};
    hold(lunge, 0, 0.150f);
    strain(lunge, 0.9f), lunge.jaw = 0.75f, lunge.breath = -1;
    Pose p = perform({{0, 0, guard}, {10, 0, draw}, {14, 0.8f, lunge}, {20, 0, lunge}, {30, 0, guard}}, u);
    onShaft(p);
    return p;
}

// 18 ticks: cock the arm, whip through, let go on tick 9, follow through.
Pose throwSpear(float u) {
    Pose stand;
    stance(stand, 0.365f, 0.105f, 0.105f);
    stand.grip = {-0.200f, 0.500f, 0.050f}, stand.hand[R] = stand.grip, stand.shaft = {0, 0.8f, 0.6f};
    stand.hand[L] = {0.180f, 0.440f, 0.110f};
    Pose cock = stand;
    stance(cock, 0.325f, 0.100f, 0.190f);
    cock.hips = {-0.045f, 0.325f, -0.080f}, cock.turn = -0.45f, cock.toe[R] = 1.0f, cock.heel[L] = -0.20f, cock.list = 0.10f;
    cock.lean = -0.16f, cock.roll = 0.20f, cock.twist = -1.10f, cock.look = 0.50f, cock.root = {0, 0, -0.06f};
    cock.grip = {-0.240f, 0.830f, -0.255f}, cock.hand[R] = cock.grip, cock.shaft = {0.05f, 0.18f, 1}, cock.elbow[R] = 0.55f, cock.shrug[R] = 0.16f;
    cock.hand[L] = {0.085f, 0.720f, 0.370f}, cock.curl[L] = -0.7f, cock.thumb[L] = {0, 1, 0}, cock.breath = 1, cock.frown = 0.7f;
    Pose loose = cock;
    loose.hips = {0.030f, 0.350f, 0.060f}, loose.turn = 0.28f, loose.heel[R] = 0.80f, loose.heel[L] = 0, loose.toe[R] = 0.4f, loose.list = -0.08f;
    loose.lean = 0.26f, loose.roll = -0.12f, loose.twist = 0.26f, loose.look = -0.08f, loose.root = {0, 0, 0.07f};
    loose.grip = {-0.130f, 0.890f, 0.250f}, loose.hand[R] = loose.grip, loose.elbow[R] = 0.2f;
    loose.hand[L] = {0.240f, 0.470f, -0.090f}, loose.curl[L] = 0.5f;
    strain(loose, 1), loose.jaw = 0.7f, loose.breath = -1;
    Pose through = loose;
    through.lean = 0.64f, through.twist = 0.68f, through.turn = 0.35f, through.hips = {0.045f, 0.310f, 0.075f}, through.foot[R] = {-0.060f, 0.10f, -0.130f}, through.heel[R] = 1.0f, through.look = -0.25f, through.nod = -0.12f;
    through.grip = {0.110f, 0.330f, 0.290f}, through.hand[R] = through.grip, through.curl[R] = 0.2f;
    Pose p = perform({{0, 0, stand}, {6, -0.3f, cock}, {9, 0.6f, loose}, {12, -1, through}, {18, 0, stand}}, u, 0.8f, 0.4f);
    p.shaft = glm::normalize(p.shaft);
    p.hand[R] = p.grip;
    return p;
}

// Both hands pressing on a wound, or laying a snare.
Pose tend(float u) {
    Pose p;
    kneel(p);
    const float press = std::sin(u / 30 * kTau * 2);
    p.lean = 0.60f + press * 0.07f, p.nod = 0.12f, p.look = 0.10f * std::sin(u * 0.1f);
    p.hand[R] = {-0.040f, 0.205f - press * 0.030f, 0.370f}, p.hand[L] = {0.070f, 0.235f - press * 0.030f, 0.340f};
    p.thumb[R] = {1, 0, 0.3f}, p.thumb[L] = {-1, 0, 0.3f}, p.curl[R] = p.curl[L] = 0.1f, p.shrug[R] = p.shrug[L] = 0.08f, p.frown = 0.4f, p.wonder = 0.3f;
    return p;
}

// Held out in both hands, with a bow.
Pose offer(float t) {
    Pose p;
    const float down = smooth(std::min(t / 1.2f, 1.0f)) * (1 - 0.6f * smooth((t - 2.8f) / 1.0f));
    p.hips = {0, 0.375f, -0.030f * down};
    p.foot[R] = {-0.075f, 0.05f, -0.055f}, p.foot[L] = {0.080f, 0.05f, 0.050f};
    p.lean = 0.06f + 0.40f * down, p.tuck = 0.12f * down, p.nod = 0.08f + 0.10f * down;
    p.hand[R] = {-0.085f, 0.530f + 0.030f * down, 0.305f}, p.hand[L] = {0.085f, 0.530f + 0.030f * down, 0.305f};
    p.thumb[R] = {-1, 0.2f, 0}, p.thumb[L] = {1, 0.2f, 0}, p.curl[R] = p.curl[L] = -0.1f, p.elbow[R] = p.elbow[L] = -0.2f, p.smile = 0.7f, p.wonder = 0.4f;
    return p;
}

// Bead after bead on the sinew.
Pose thread(float t) {
    Pose p;
    stance(p, 0.215f, 0.120f, 0.045f);
    p.hips.z = -0.050f, p.heel[R] = 0.30f, p.knee[R] = p.knee[L] = 0.16f;
    const float u = std::fmod(t * 0.55f, 1.0f), pull = smooth((u - 0.45f) * 3) * (1 - smooth((u - 0.85f) * 7));
    p.lean = 0.32f, p.tuck = 0.18f, p.nod = 0.30f - 0.08f * pull, p.look = -0.12f * pull, p.tilt = 0.06f;
    p.hand[L] = {0.050f, 0.440f, 0.240f}, p.hand[R] = {-0.030f - 0.200f * pull, 0.440f + 0.120f * pull, 0.250f - 0.030f * pull};
    p.curl[R] = p.curl[L] = 0.6f, p.thumb[L] = {-0.5f, 1, 0}, p.thumb[R] = {0.5f, 1, 0}, p.elbow[R] = 0.25f * pull, p.frown = 0.25f;
    return p;
}

// One hand flat on the rock, the other draws.
Pose dab(float t) {
    Pose p;
    stance(p, 0.365f, 0.100f, 0.120f);
    p.hips.x = 0.015f, p.list = 0.05f, p.heel[R] = 0.25f;
    p.lean = 0.12f, p.nod = -0.12f, p.look = 0.15f * std::sin(t * 0.8f), p.tilt = 0.08f * std::sin(t * 0.5f), p.twist = 0.12f * std::sin(t * 1.1f - 0.4f);
    p.hand[L] = {0.180f, 0.660f, 0.300f}, p.thumb[L] = {-1, 0.6f, 0}, p.wrist[L] = -1.0f, p.curl[L] = -0.9f, p.elbow[L] = 0.2f;
    p.hand[R] = {-0.080f + 0.140f * std::sin(t * 1.1f), 0.660f + 0.120f * std::sin(t * 1.7f) + 0.010f * std::sin(t * 13), 0.320f};
    p.curl[R] = 0.35f, p.thumb[R] = {0.4f, 1, 0}, p.wrist[R] = -0.3f, p.elbow[R] = 0.25f, p.wonder = 0.4f, p.jaw = 0.12f;
    return p;
}

// --- around the fire -------------------------------------------------------------------------

// The teller on their feet: the hands show how big it was, and how it came.
Pose tell(float t) {
    Pose p;
    stance(p, 0.360f, 0.120f, 0.060f);
    const float big = 0.5f + 0.5f * std::sin(t * 1.7f), quick = std::sin(t * 4.3f) * (std::sin(t * 0.6f) > 0 ? 1.0f : 0.2f), way = std::sin(t * 1.1f);
    p.hips = {0.030f * way, 0.345f + 0.030f * big, 0.015f * big}, p.list = 0.07f * way, p.turn = 0.10f * way;
    p.lean = 0.18f - 0.26f * big, p.twist = 0.40f * std::sin(t * 1.1f - 0.3f), p.roll = -0.06f * way, p.look = -0.30f * std::sin(t * 0.9f), p.nod = -0.10f + 0.12f * big, p.tilt = 0.06f * quick;
    p.hand[R] = {-0.200f - 0.130f * big, 0.540f + 0.320f * big + 0.050f * quick, 0.220f - 0.060f * big}, p.hand[L] = {0.200f + 0.130f * big, 0.520f + 0.280f * big - 0.050f * quick, 0.220f - 0.060f * big};
    for (int h = 0; h < 2; ++h) p.curl[h] = -0.55f, p.thumb[h] = {h == R ? 0.5f : -0.5f, 1, -0.4f}, p.shrug[h] = 0.10f * big, p.elbow[h] = 0.15f, p.heel[h] = 0.20f * big;
    p.jaw = 0.25f + 0.45f * std::abs(std::sin(t * 7.3f)) * std::abs(std::sin(t * 2.9f)), p.wonder = 0.8f * big, p.smile = 0.5f, p.frown = 0.3f * (1 - big);
    return p;
}

// Stamping on the beat, arms up on every other bar.
Pose dance(float t, float own) {
    Pose p;
    const float beat = t * kTau / 0.9f + own, left = std::max(0.0f, std::sin(beat)), right = std::max(0.0f, -std::sin(beat));
    const float up = 0.5f + 0.5f * std::sin(beat * 0.25f), hop = std::abs(std::cos(beat));
    p.hips = {0.040f * std::sin(beat), 0.340f + 0.028f * hop, 0}, p.list = 0.10f * std::sin(beat), p.turn = 0.14f * std::sin(beat * 0.5f);
    p.foot[R] = {-0.105f, 0.05f + 0.150f * right, 0.090f * right}, p.foot[L] = {0.105f, 0.05f + 0.150f * left, 0.090f * left};
    p.heel[R] = 0.35f * right, p.heel[L] = 0.35f * left, p.knee[R] = 0.35f * right, p.knee[L] = 0.35f * left;
    p.lean = 0.24f - 0.32f * up, p.roll = -0.10f * std::sin(beat - 0.3f), p.twist = -0.32f * std::sin(beat * 0.5f - 0.3f), p.nod = 0.20f * std::cos(beat - 0.5f), p.tilt = 0.10f * std::sin(beat);
    for (int h = 0; h < 2; ++h) {
        const float x = h == R ? -1.0f : 1.0f, mine = h == R ? right : left;
        p.hand[h] = {x * (0.270f - 0.050f * up), 0.460f + 0.500f * up + 0.060f * mine, 0.140f - 0.080f * up};
        p.curl[h] = 0.3f - 0.9f * up, p.elbow[h] = 0.35f, p.shrug[h] = 0.14f * up, p.wrist[h] = -0.3f * std::cos(beat);
    }
    p.smile = 0.9f, p.jaw = 0.35f + 0.25f * up, p.effort = 0.3f;
    return p;
}

Pose play(float t) {
    Pose p;
    p.hips = {0, 0.110f, -0.070f}, p.tuck = -0.20f;                                                   // cross-legged on the ground
    p.foot[R] = {0.070f, 0.045f, 0.150f}, p.foot[L] = {-0.080f, 0.045f, 0.105f}, p.toe[R] = 1.2f, p.toe[L] = 1.2f, p.knee[R] = p.knee[L] = 1.4f;
    p.lean = 0.10f + 0.05f * std::sin(t * 1.4f), p.nod = 0.10f, p.roll = 0.07f * std::sin(t * 0.7f), p.tilt = 0.05f * std::sin(t * 0.7f + 1), p.breath = std::sin(t * 1.4f);
    p.hand[R] = {-0.030f, 0.310f + 0.006f * std::sin(t * 9), 0.190f}, p.hand[L] = {0.030f, 0.375f + 0.006f * std::sin(t * 11), 0.130f};
    p.curl[R] = p.curl[L] = 0.45f, p.thumb[R] = {0.5f, 0.3f, -1}, p.thumb[L] = {-0.5f, 0.3f, -1}, p.elbow[R] = p.elbow[L] = 0.30f, p.shut[R] = p.shut[L] = 0.8f, p.smile = -0.1f, p.wonder = 0.3f;
    return p;
}

Pose warm(float t, bool cold) {
    Pose p;
    stance(p, 0.205f, 0.125f, 0.040f);          // right down on the heels
    p.hips.z = -0.070f, p.heel[R] = 0.45f, p.heel[L] = 0.10f, p.knee[R] = p.knee[L] = 0.22f;
    p.lean = 0.34f, p.tuck = 0.20f, p.nod = -0.04f, p.breath = std::sin(t * 1.9f);
    const float rub = std::sin(t * 5) * 0.020f * (cold ? 1.0f : 0.3f);
    p.hand[R] = {-0.095f + rub, 0.375f, 0.335f}, p.hand[L] = {0.095f - rub, 0.375f, 0.335f};
    p.curl[R] = p.curl[L] = -0.70f, p.thumb[R] = {1, 0.5f, 0}, p.thumb[L] = {-1, 0.5f, 0}, p.wrist[R] = p.wrist[L] = -0.55f, p.smile = 0.25f;
    if (cold) {
        p.hand[R] = {0.022f + rub, 0.440f, 0.175f}, p.hand[L] = {-0.022f - rub, 0.420f, 0.185f}, p.nod = 0.22f, p.curl[R] = p.curl[L] = 0.5f, p.wrist[R] = p.wrist[L] = 0;
        p.shrug[R] = p.shrug[L] = 0.24f, p.frown = 0.6f, p.smile = -0.4f, p.thumb[R] = p.thumb[L] = {0, 1, 0};
    }
    return p;
}

Pose awe(float breathe) {
    Pose p;
    stance(p, 0.375f, 0.130f, 0.110f);
    p.hips = {-0.020f, 0.375f, -0.045f}, p.heel[L] = -0.15f;
    p.lean = -0.20f, p.nod = -0.42f, p.root = {0, 0, -0.22f}, p.breath = 1;
    p.hand[R] = {-0.300f, 0.830f + breathe * 0.02f, 0.170f}, p.hand[L] = {0.300f, 0.890f - breathe * 0.02f, 0.130f};
    for (int h = 0; h < 2; ++h) p.curl[h] = -0.8f, p.elbow[h] = 0.3f, p.wrist[h] = -0.7f, p.thumb[h] = {h == R ? 1.0f : -1.0f, 0.4f, 0}, p.shrug[h] = 0.12f;
    p.jaw = 0.7f, p.wonder = 1, p.shut[R] = p.shut[L] = -0.2f;
    return p;
}

// Low behind the spear, its butt in the ground: whatever comes brings its own weight.
Pose plant(float breathe) {
    Pose p;
    stance(p, 0.245f, 0.135f, 0.190f);
    p.heel[R] = 0.50f, p.hips.z = -0.020f, p.turn = -0.20f;
    p.lean = 0.36f + breathe * 0.015f, p.twist = -0.30f, p.look = 0.22f, p.nod = -0.18f, p.breath = breathe;
    p.grip = {-0.130f, 0.280f, 0.020f}, p.shaft = glm::normalize(vec3(0.06f, 0.46f, 1));
    hold(p, 0, 0.26f);
    p.effort = 0.7f, p.frown = 0.9f, p.jaw = 0.12f, p.shrug[R] = p.shrug[L] = 0.08f;
    return p;
}

// Curled up on the side; whoever draws it lays it down.
Pose lying(float breathe) {
    Pose p;
    p.lean = 0.34f + breathe * 0.03f, p.tuck = 0.20f, p.nod = 0.24f, p.breath = breathe;
    p.hips = {0, 0.37f, -0.02f};
    p.foot[R] = {-0.050f, 0.170f, 0.170f}, p.foot[L] = {0.080f, 0.125f, 0.090f}, p.heel[R] = p.heel[L] = 0.6f;
    p.hand[R] = {-0.090f, 0.560f, 0.225f}, p.hand[L] = {0.075f, 0.700f, 0.165f}, p.curl[R] = p.curl[L] = 0.45f;
    p.shut[R] = p.shut[L] = 1;
    return p;
}

// --- for tableaux ----------------------------------------------------------------------------

// On the ground by the fire, arms round the knees; `own` tells one sitter from the next.
Pose sit(float t, float own) {
    Pose p;
    p.hips = {0, 0.095f, -0.085f}, p.tuck = -0.10f;
    p.foot[R] = {-0.095f, 0.05f, 0.235f + 0.050f * own}, p.foot[L] = {0.090f, 0.05f, 0.280f - 0.060f * own}, p.knee[R] = p.knee[L] = 0.12f;
    p.lean = 0.34f + 0.02f * std::sin(t * 1.1f + own * 9), p.nod = -0.02f + 0.10f * own, p.look = 0.22f * std::sin(t * 0.23f + own * 17), p.roll = 0.05f * (own - 0.5f), p.breath = std::sin(t * 1.1f + own * 9);
    p.hand[R] = {-0.060f, 0.285f, 0.235f}, p.hand[L] = {0.050f, 0.260f + 0.030f * own, 0.255f}, p.thumb[R] = {1, 0.3f, 0}, p.thumb[L] = {-1, 0.3f, 0}, p.elbow[R] = p.elbow[L] = 0.35f;
    p.curl[R] = 0.3f, p.curl[L] = 0.5f, p.shrug[R] = p.shrug[L] = 0.08f;
    return p;
}

// Upright beside the planted spear, looking far away.
Pose gaze(float t, float own) {
    const float breathe = std::sin(t * 1.7f + own * 11);
    Pose p = atEase({Build::Man, kTall, true}, own < 0.5f ? 1.0f : -1.0f, breathe);
    p.nod = -0.06f, p.look = 0.10f * std::sin(t * 0.17f + own * 7), p.lean = -0.02f + 0.012f * breathe;
    p.grip = {-0.262f, 0.610f, 0.090f}, p.shaft = glm::normalize(vec3(-0.03f, 1, 0.02f));
    p.hand[R] = p.grip, p.elbow[R] = 0.15f;
    return p;
}

// The spear thrust at the sky, again and again.
Pose raise(float t, float own) {
    Pose p;
    const float beat = std::pow(0.5f + 0.5f * std::sin(t * 4.6f + own * 0.9f), 0.6f);
    stance(p, 0.355f + 0.025f * beat, 0.150f, 0.050f);
    p.hips.z = 0.030f * beat, p.heel[R] = p.heel[L] = 0.30f * beat, p.list = -0.08f;
    p.lean = -0.10f - 0.10f * beat, p.nod = -0.28f, p.twist = -0.26f + 0.16f * beat, p.roll = -0.05f - 0.05f * beat;
    p.grip = {-0.215f, 0.850f + 0.170f * beat, 0.050f}, p.shaft = glm::normalize(vec3(-0.10f + 0.12f * own, 1, 0.10f)), p.shrug[R] = 0.20f;
    p.hand[R] = p.grip;
    p.hand[L] = {0.250f, 0.460f + 0.060f * beat, 0.130f}, p.curl[L] = 1, p.elbow[L] = 0.3f;
    p.jaw = 0.9f * beat, p.frown = 0.5f, p.effort = 0.7f, p.smile = 0.4f;
    return p;
}

Pose bow(float t, float own) {
    Pose p;
    p.hips = {0, 0.386f, 0}, p.foot[R] = {-0.070f, 0.05f, 0}, p.foot[L] = {0.070f, 0.05f, 0.02f};
    p.lean = 0.17f + 0.012f * std::sin(t * 1.3f + own * 9), p.nod = 0.48f, p.look = 0.10f * (own - 0.5f), p.roll = 0.03f * (own - 0.5f);
    p.hand[R] = {-0.015f, 0.430f, 0.165f}, p.hand[L] = {0.030f, 0.415f, 0.170f}, p.thumb[R] = {1, 0.4f, 0}, p.thumb[L] = {-1, 0.4f, 0}, p.curl[L] = 0.5f;
    p.shrug[R] = p.shrug[L] = -0.05f, p.shut[R] = p.shut[L] = 0.8f, p.smile = -0.6f;
    return p;
}

Pose point(float t) {
    Pose p;
    stance(p, 0.382f, 0.095f, 0.085f);
    p.hips = {0.025f, 0.382f, 0.020f}, p.heel[R] = 0.35f, p.list = 0.08f;
    p.lean = 0.07f, p.nod = -0.08f, p.twist = -0.22f, p.look = 0.10f, p.shrug[L] = 0.08f;
    p.hand[L] = {0.110f, 0.735f + 0.008f * std::sin(t * 1.9f), 0.430f}, p.thumb[L] = {0, 1, 0}, p.curl[L] = 0.1f;
    p.grip = {-0.262f, 0.560f, 0.070f}, p.shaft = glm::normalize(vec3(-0.05f, 1, 0.03f)), p.hand[R] = p.grip;
    p.wonder = 0.5f, p.jaw = 0.4f;
    return p;
}

// --- for portraits ---------------------------------------------------------------------------

namespace {
float wander(float t, uint32_t seed) {          // slowly to and fro, resting in between
    const float i = std::floor(t), f = t - i;
    const auto at = [&](float k) { return engine::hash01(seed * 31u + static_cast<uint32_t>(static_cast<int>(k))) * 2 - 1; };
    return glm::mix(at(i), at(i + 1), smooth(f * 3.0f - 1.0f));
}
}  // namespace

float beatOf(uint32_t seed) { return engine::hash01(seed * 13u + 9) * kBeat; }

Pose portray(const Stature& who, const Mien& m, float t, float breathe) {
    const auto roll = [&](uint32_t salt) { return engine::hash01(m.seed * 13u + salt); };
    Pose p = m.hunter ? leaning(who, 0, t, breathe) : atEase(who, 1.0f, breathe);
    p.hips.x = 0, p.list *= 0.5f, p.roll = 0.03f, p.twist = 0.06f, p.lean = 0.02f - 0.014f * breathe;
    p.breath = breathe, p.shrug[R] += 0.012f * breathe, p.shrug[L] += 0.012f * breathe;
    p.look = kQuarter * 0.84f, p.nod = 0.03f + 0.03f * roll(1), p.tilt = 0.10f * (roll(2) - 0.5f) - 0.03f;
    p.gaze[0] = 0.12f;
    p.smile = 0.25f * (roll(3) - 0.35f), p.frown = m.hunter ? 0.35f * roll(4) : 0.0f;
    if (m.child) p.smile = 0.30f + 0.35f * roll(3), p.wonder = 0.25f, p.tilt *= 1.8f;           // everything is worth a look
    // nobody keeps still for long
    p.look += 0.050f * wander(t * 0.45f, m.seed + 1), p.nod += 0.035f * wander(t * 0.38f, m.seed + 2), p.tilt += 0.050f * wander(t * 0.31f, m.seed + 3), p.twist += 0.03f * wander(t * 0.23f, m.seed + 4);

    const bool well = !m.asleep && !m.down && !m.sick && !m.grieving && !m.afraid && m.hurt < 0.6f && !m.cold;
    const float since = std::min(m.told, m.sat);
    vec3 touch(0);                              // where the left hand is on the face, as it was sculpted: the head may move under it
    float touches = 0;
    if (well && since > 2.6f) {                 // now and then something crosses their mind, or itches
        const float beat = (t + beatOf(m.seed)) / kBeat, k = std::floor(beat), u = (beat - k) * kBeat;
        const float pick = engine::hash01(m.seed * 7u + static_cast<uint32_t>(static_cast<int>(k)) * 29u), on = ramp(u, 0.3f, 0.9f) * (1 - ramp(u, 3.4f, 4.3f)) * ramp(since, 2.6f, 3.6f);
        const float side = engine::hash01(static_cast<uint32_t>(static_cast<int>(k)) * 17u + m.seed) < 0.5f ? -1.0f : 1.0f;
        const auto reach = [&](vec3 to, float curl, vec3 thumb, float elbow) {
            touch = to, touches = on, p.curl[L] = glm::mix(p.curl[L], curl, on), p.thumb[L] = thumb * on, p.elbow[L] = glm::mix(p.elbow[L], elbow, on);
        };
        if (m.child && pick < 0.35f) p.tilt += 0.24f * side * on, p.smile += 0.9f * on, p.wonder += 0.5f * on;                                          // a grin
        else if (pick < 0.30f) p.look += (side > 0 ? 0.42f : -0.62f) * on, p.gaze[0] += side * 0.7f * on, p.nod -= 0.04f * on, p.shut[R] = p.shut[L] = 0.18f * on, p.frown += 0.25f * on;   // something moved over there
        else if (pick < 0.44f) p.nod -= 0.15f * on, p.lean -= 0.05f * on, p.smile += 0.75f * on, p.tilt -= 0.07f * on, p.shut[R] = p.shut[L] = 0.22f * on;                        // chin up: that went well
        else if (pick < 0.58f) {                // a hand to the beard, or to the hair
            const float rub = std::sin(t * 5.0f) * 0.010f;
            if (m.man) reach({0.022f, 0.915f + rub, 0.118f}, 0.50f, {-0.5f, 1, 0}, -0.10f), p.nod += 0.05f * on, p.gaze[1] += 0.5f * on, p.frown += 0.35f * on;
            else reach({0.094f, 1.000f + rub, 0.034f}, 0.15f, {0, 0.4f, -1}, 0.35f), p.tilt -= 0.12f * on, p.smile += 0.5f * on, p.gaze[0] -= 0.4f * on;
        } else if (pick < 0.70f) p.gaze[1] += 0.8f * on, p.nod -= 0.17f * on, p.wonder += 0.7f * on, p.jaw += 0.06f * on;                                     // what the clouds are up to
        else if (pick < 0.80f) {                // the neck is stiff
            const float round = u * 2.0f;
            p.tilt += 0.26f * std::sin(round) * on, p.nod += (0.12f - 0.15f * std::cos(round)) * on, p.shut[R] = p.shut[L] = 0.8f * on, p.shrug[R] -= 0.05f * on;
        } else if (pick < 0.88f) p.breath = glm::mix(p.breath, 1.4f * std::sin(ramp(u, 0.3f, 4.2f) * kPi), on), p.shrug[R] += 0.07f * std::sin(on * kPi), p.shrug[L] += 0.07f * std::sin(on * kPi), p.nod += 0.10f * on, p.shut[R] = p.shut[L] = 0.6f * on;    // a sigh
    }
    if (m.hurt > 0) p.frown += 0.7f * m.hurt, p.smile -= 0.7f * m.hurt, p.lean += 0.10f * m.hurt, p.roll += 0.07f * m.hurt, p.nod += 0.09f * m.hurt, p.shut[R] = p.shut[L] = std::max(p.shut[L], 0.30f * m.hurt), p.jaw += (0.14f + 0.08f * breathe) * m.hurt, p.breath *= 1 + m.hurt;
    if (m.cold) p.shrug[R] += 0.20f, p.shrug[L] += 0.20f, p.nod += 0.10f, p.frown += 0.5f, p.smile = -0.4f, p.lean += 0.06f;
    if (m.sick) p.nod += 0.13f, p.tilt += 0.12f, p.frown += 0.3f;
    if (m.afraid) p.wonder = 1, p.shut[R] = p.shut[L] = -0.2f, p.frown = 0.6f, p.jaw = 0.25f + 0.08f * std::sin(t * 9), p.look += 0.35f * wander(t * 1.6f, m.seed + 6), p.shrug[R] += 0.12f, p.shrug[L] += 0.12f;
    if (m.grieving) p.nod += 0.22f, p.smile = -0.9f, p.wonder = 0.4f, p.shut[R] = p.shut[L] = 0.45f, p.look -= 0.12f, p.gaze[1] = -0.6f;
    if (m.down) p.nod += 0.10f, p.tilt = 0.42f, p.shut[R] = p.shut[L] = 0.55f + 0.2f * std::sin(t * 1.3f), p.jaw = 0.22f, p.smile = -0.7f, p.frown = 0.8f, p.roll = 0.18f;
    if (m.asleep) p.nod = 0.34f + 0.03f * breathe, p.tilt = 0.30f, p.look *= 0.7f, p.shut[R] = p.shut[L] = 1, p.frown = 0, p.smile = 0.1f, p.jaw = 0.07f + 0.05f * breathe, p.shrug[R] = p.shrug[L] = -0.06f;

    p.smile = std::clamp(p.smile, -1.0f, 0.75f);
    // Chosen, they look up; told something, they answer.
    if (!m.asleep && !m.down) {
        if (const float k = swell(m.sat, 0.0f, 1.5f); k > 0) p.wonder += 0.7f * k, p.nod += 0.13f * std::sin(std::clamp(m.sat - 0.15f, 0.0f, 0.55f) / 0.55f * kTau) - 0.03f * k, p.smile += (m.grieving ? 0.0f : 0.45f) * k, p.lean += 0.03f * k;
        if (m.told < 1.7f) {
            const float u = m.told, on = ramp(u, 0, 0.1f) * (1 - ramp(u, 1.25f, 1.6f));
            p.nod += (0.10f * std::sin(u * 7.5f) - 0.03f) * on, p.tilt += 0.05f * std::sin(u * 4.3f) * on;
            p.look += (kQuarter - p.look) * on * 0.6f, p.gaze[0] *= 1 - on, p.gaze[1] *= 1 - on;
            if (m.hostile) p.frown += 0.9f * on, p.smile -= 0.4f * on, p.jaw += 0.10f * on, p.lean += 0.06f * on, p.effort = 0.6f * on;
            else p.wonder += 0.45f * on * (0.5f + 0.5f * std::sin(u * 6)), p.smile += 0.3f * on;
        }
    }
    if (m.talks || m.mouth.open > 0.01f) {      // the lips go with the sound, the head goes with the weight of the words, and on the loud ones the brows go up
        const float open = m.mouth.open;
        p.jaw = m.asleep ? 0.05f + 0.25f * open : 0.05f + 0.72f * open;
        p.smile = std::clamp(p.smile * 0.45f + 0.80f * m.mouth.wide, -1.0f, 0.85f);
        if (!m.asleep && !m.down) p.wonder += (m.hostile ? 0.0f : 0.40f) * open, p.nod -= 0.050f * open, p.look += (kQuarter - p.look) * 0.35f, p.lean += 0.02f * open;
    }
    if (touches > 0) {
        const vec3 at = vec3(hang(p, who).bone[Head] * glm::vec4(touch - restOf(who.build).skull, 1));
        p.hand[L] = glm::mix(p.hand[L], vec3(at.x, at.y / who.tall, at.z), touches) + vec3(0, 0, 0.10f * std::sin(touches * kPi));
    }
    return p;
}

}  // namespace game
