#include "game/figure.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <thread>

namespace game {
using engine::Clay, engine::Skin, engine::Paint, engine::Lock, engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>();
const vec3 kChin(0, 0.932f, 0.022f);            // the point all faces are measured from
constexpr float kTiny = 0.0150f, kFar = 0.0105f, kNear = 0.0052f;

float step01(float a, float b, float x) { return glm::smoothstep(a, b, x); }
float grit(vec3 p, float f) {                   // cheap smooth-ish noise for torn edges
    return std::sin(p.x * f + 1.3f) * std::sin(p.y * f * 1.3f + 4.1f + p.x * f * 0.4f) * std::sin(p.z * f * 0.9f + 2.2f);
}

struct Shapeliness {            // what makes one body unlike another
    float muscle, chest, waist, hips, limb, neck, bust;
};
Shapeliness of(Build b) {
    if (b == Build::Man) return {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f};
    if (b == Build::Woman) return {0.42f, 0.80f, 0.80f, 1.03f, 0.80f, 0.68f, 1.0f};
    return {0.0f, 0.76f, 0.92f, 0.86f, 0.80f, 0.66f, 0.0f};
}

// --- flesh -----------------------------------------------------------------------------------

Clay body(Build build) {
    const Shapeliness s = of(build);
    const Rest r = restOf(build);
    const float m = s.muscle, L = s.limb;
    const vec3 plain(1), flush(1.05f, 0.90f, 0.86f), pale(1.06f, 1.05f, 1.02f);
    Clay c;
    c.pairedFrom(ArmR);

    // trunk
    c.bone(Chest).melt(0.05f).color(plain);
    c.ball({0, 0.745f, -0.004f}, {0.112f * s.chest, 0.125f, 0.072f * s.chest});
    c.ball({0, 0.835f, -0.010f}, {0.130f * s.chest, 0.046f, 0.056f * s.chest});
    c.ball({0, 0.650f, 0.002f}, {0.087f * s.waist, 0.085f, 0.059f * s.waist});
    c.bone(Pelvis).ball({0, 0.565f, 0.000f}, {0.086f * s.waist, 0.060f, 0.062f * s.waist});
    c.ball({0, 0.505f, -0.004f}, {0.100f * s.hips, 0.058f, 0.072f * s.hips});

    c.bone(Chest);
    if (m > 0) c.both([&] {
        c.melt(0.030f).ball({0.090f * s.chest, 0.752f, -0.030f}, {0.034f + 0.005f * m, 0.098f, 0.040f}, {0, 0, 0.20f});            // the wings of the back
        c.melt(0.026f).limb({0.022f, 0.930f, -0.030f}, {0.128f * s.chest, 0.876f, -0.020f}, 0.026f + 0.006f * m, 0.020f + 0.006f * m);
        c.melt(0.020f).ball({0.056f, 0.805f, -0.068f}, {0.042f, 0.052f, 0.018f}, {0, 0.3f, 0.2f});                                 // shoulder blade
        c.melt(0.018f).ball({0.027f, 0.665f, -0.054f}, {0.017f, 0.090f, 0.017f});
        c.melt(0.010f).limb({0.012f, 0.868f, 0.044f}, {0.138f * s.chest, 0.882f, 0.010f}, 0.0085f, 0.010f);                        // collar bone
    });
    if (s.bust > 0) c.both([&] { c.melt(0.024f).ball({0.041f, 0.772f, 0.056f}, {0.037f, 0.038f, 0.034f}, {0.15f, 0.2f, 0}); });
    if (build == Build::Man) c.both([&] {
        c.color(pale).melt(0.013f);                                                                                                // chest: a fan of cords gathered at the armpit
        c.limb({0.020f, 0.777f, 0.0555f}, {0.122f, 0.836f, 0.022f}, 0.0205f, 0.0130f);
        c.limb({0.017f, 0.803f, 0.0560f}, {0.126f, 0.846f, 0.022f}, 0.0205f, 0.0135f);
        c.limb({0.019f, 0.832f, 0.0480f}, {0.128f, 0.858f, 0.020f}, 0.0185f, 0.0130f);
        c.ball({0.060f, 0.795f, 0.0520f}, {0.036f, 0.024f, 0.0200f}, {0.10f, 0.35f, 0.30f});
        for (int i = 0; i < 3; ++i)
            c.melt(0.0050f).ball({0.0220f, 0.716f - 0.040f * static_cast<float>(i), 0.0615f - 0.0025f * static_cast<float>(i)}, {0.0215f, 0.0205f, 0.0145f}, {0, 0.18f, 0});
        c.ball({0.0195f, 0.587f, 0.054f}, {0.020f, 0.032f, 0.0140f});
        for (int i = 0; i < 4; ++i) {                                                                                             // the saw of the ribs
            const float t = static_cast<float>(i);
            c.melt(0.0055f).limb({0.100f - 0.004f * t, 0.752f - 0.024f * t, 0.020f}, {0.066f - 0.002f * t, 0.734f - 0.025f * t, 0.052f}, 0.0110f, 0.0060f);
        }
        c.melt(0.018f).ball({0.069f, 0.600f, 0.018f}, {0.020f, 0.056f, 0.036f}, {0, 0, 0.12f});
        c.bone(Pelvis).melt(0.012f).limb({0.090f, 0.545f, 0.018f}, {0.030f, 0.492f, 0.058f}, 0.012f, 0.006f);
        c.bone(Chest);
    });
    c.color(plain).bone(Pelvis).both([&] { c.melt(0.022f).ball({0.046f * s.hips, 0.496f, -0.052f}, {0.049f * s.hips, 0.050f, 0.042f * s.hips}); });
    c.bone(Chest).melt(0.018f);
    if (m > 0) c.cutLimb({0, 0.850f, -0.094f}, {0, 0.560f, -0.078f}, 0.011f, 0.010f);
    if (build == Build::Man) {
        c.melt(0.006f).cutLimb({0, 0.840f, 0.087f}, {0, 0.765f, 0.092f}, 0.009f, 0.009f);
        c.cutBall({0, 0.606f, 0.0755f}, {0.0055f, 0.0075f, 0.010f});
    }
    c.cutBall({0, 0.881f, 0.052f}, {0.013f, 0.013f, 0.013f});

    // neck
    c.bone(Neck).melt(0.026f).limb({0, 0.865f, -0.016f}, {0, 0.965f, 0.000f}, 0.053f * glm::mix(0.6f, 1.0f, s.neck), 0.047f * glm::mix(0.72f, 1.0f, s.neck));
    if (build == Build::Man) {
        c.both([&] { c.melt(0.009f).limb({0.013f, 0.880f, 0.040f}, {0.044f, 0.962f, -0.004f}, 0.0095f, 0.012f); });
        c.melt(0.008f).ball({0, 0.922f, 0.041f}, {0.010f, 0.013f, 0.010f});
    }

    // arms
    const vec3 S = r.shoulder, E = r.elbow, P = r.palm, along = glm::normalize(P - E), wrist = P - along * 0.046f;
    const vec3 ua = E - S, out = glm::normalize(vec3(1, 0.35f, 0)), front(0, 0, 1);
    c.both([&] {
        c.bone(ArmL).melt(0.024f).ball(S + vec3(0.006f, -0.012f, 0), vec3(0.040f, 0.056f, 0.041f) * (L * glm::mix(0.86f, 1.06f, m)), {0, 0, 0.36f});
        if (m > 0.8f) {                                                        // three heads of the shoulder
            c.melt(0.0055f).ball(S + vec3(0.014f, -0.018f, 0.030f), {0.019f, 0.056f, 0.021f}, {-0.16f, 0, 0.40f});
            c.ball(S + vec3(0.036f, -0.014f, 0.001f), {0.020f, 0.060f, 0.022f}, {0, 0, 0.30f});
            c.ball(S + vec3(0.014f, -0.018f, -0.030f), {0.019f, 0.054f, 0.020f}, {0.16f, 0, 0.40f});
        }
        c.melt(0.018f).limb(S + ua * 0.05f, E, 0.034f * L, 0.027f * L);
        if (m > 0) {
            c.color(pale).melt(0.0065f).ball(S + ua * 0.62f + front * 0.020f * L, {0.020f * L + 0.007f * m, 0.056f, 0.020f * L + 0.009f * m}, {0, 0, 0.36f});
            c.color(plain).ball(S + ua * 0.52f - front * 0.019f * L + out * 0.009f, {0.022f * L + 0.007f * m, 0.064f, 0.018f * L + 0.009f * m}, {0, 0, 0.36f});
        }
        c.color(flush).bone(ForeL).melt(0.012f).ball(E - front * 0.019f * L, vec3(0.014f, 0.015f, 0.013f) * L);
        c.color(plain).melt(0.016f).limb(E, wrist, 0.027f * L, 0.0185f * L);
        if (m > 0) {
            c.melt(0.006f).limb(E + out * 0.012f - ua * 0.12f + front * 0.010f, glm::mix(E, wrist, 0.52f) + out * 0.006f + front * 0.008f, 0.012f + 0.007f * m, 0.009f);
            c.limb(E - out * 0.010f + front * 0.006f + along * 0.02f, glm::mix(E, wrist, 0.60f) - out * 0.006f, 0.013f + 0.006f * m, 0.008f);
            c.limb(E - front * 0.010f + out * 0.008f + along * 0.02f, glm::mix(E, wrist, 0.66f) - front * 0.006f, 0.011f + 0.006f * m, 0.007f);
        }
        // the hand, half closed around whatever it will hold
        const vec3 D = along, Z = glm::normalize(front - D * glm::dot(front, D)), M = glm::cross(D, Z);
        const float H = build == Build::Man ? 1.0f : build == Build::Woman ? 0.82f : 0.86f;
        auto at = [&](float d, float md, float z) { return P + (D * d + M * md + Z * z) * H; };
        c.bone(HandL).melt(0.007f);
        for (int i = 0; i < 4; ++i) {
            const float k = static_cast<float>(i), z = 0.0245f - 0.0158f * k, shorter = i == 3 ? 0.86f : i == 1 ? 1.05f : 1.0f;
            c.color(plain).melt(0.007f).limb(at(-0.044f, -0.006f, z * 0.62f), at(0.001f, -0.026f, z), 0.0132f * H, 0.0108f * H);
            c.color(flush).melt(0.004f).ball(at(0.003f, -0.028f, z), vec3(0.0100f, 0.0100f, 0.0088f) * H);
            c.color(plain).melt(0.0025f).limb(at(0.003f, -0.026f, z), at(0.026f * shorter, -0.019f, z * 0.96f), 0.0092f * H, 0.0088f * H);
            c.limb(at(0.026f * shorter, -0.019f, z * 0.96f), at(0.033f * shorter, 0.004f, z * 0.94f), 0.0086f * H, 0.0080f * H);
            c.color(flush).limb(at(0.033f * shorter, 0.004f, z * 0.94f), at(0.017f, 0.021f, z * 0.94f), 0.0078f * H, 0.0068f * H);
        }
        c.color(plain).melt(0.008f).limb(at(-0.036f, -0.001f, 0.016f), at(-0.013f, 0.015f, 0.034f), 0.0150f * H, 0.0112f * H);
        c.color(flush).melt(0.003f).limb(at(-0.013f, 0.015f, 0.034f), at(0.012f, 0.025f, 0.029f), 0.0102f * H, 0.0082f * H);
        c.color(plain);
    });

    // legs
    const vec3 T = r.hip, K = r.knee, A = r.ankle, th = K - T, sh = A - K;
    c.both([&] {
        c.bone(ThighL).color(plain).melt(0.030f).limb(T + vec3(0.002f, -0.012f, 0), K, 0.060f * glm::mix(0.86f, 1.0f, m) * (s.hips + L) * 0.5f, 0.037f * L);
        if (m > 0) {
            c.melt(0.007f).ball(T + th * 0.50f + vec3(0.024f * L, 0, 0.012f), {0.026f, 0.078f, 0.030f}, {0, 0, 0.08f});
            c.ball(T + th * 0.46f + vec3(-0.002f, 0, 0.031f), {0.024f, 0.082f, 0.020f + 0.006f * m});
            c.melt(0.006f).ball(T + th * 0.80f + vec3(-0.020f, 0, 0.017f), {0.019f * L, 0.034f, 0.019f});
            c.ball(T + th * 0.80f + vec3(0.019f, 0, 0.017f), {0.016f * L, 0.028f, 0.017f});
            c.melt(0.016f).ball(T + th * 0.52f + vec3(0.002f, 0, -0.032f), {0.034f, 0.080f, 0.022f + 0.006f * m});
        }
        c.bone(ShinL).color(flush).melt(0.009f).ball(K + vec3(0, 0.002f, 0.024f * L), vec3(0.018f, 0.021f, 0.013f) * L);
        c.color(plain).melt(0.018f).limb(K, A, 0.033f * L, 0.0215f * L);
        if (m > 0) {
            c.melt(0.012f).ball(K + sh * 0.30f + vec3(-0.012f, 0, -0.020f), {0.021f * L, 0.055f, 0.023f});
            c.ball(K + sh * 0.27f + vec3(0.014f, 0, -0.017f), {0.019f * L, 0.050f, 0.021f});
        }
    });
    return c;
}

// --- faces -----------------------------------------------------------------------------------

struct Features {
    float brow, jaw, cheek, noseLong, noseWide, noseHook, lips, chin, wide, age;
    bool young = false;
};

Clay face(const Features& f) {
    const vec3 plain(1), warm(1.07f, 0.86f, 0.80f), dark(0.62f, 0.50f, 0.46f), lip(0.98f, 0.72f, 0.66f), shade(0.90f, 0.86f, 0.86f);
    const float w = f.wide;
    Clay c;
    auto at = [](float x, float y, float z) { return kChin + vec3(x, y, z); };
    c.bone(Head).color(plain).melt(0.030f);
    c.ball(at(0, 0.142f, -0.020f), {0.0700f, 0.0655f, 0.0850f});
    c.ball(at(0, 0.148f, 0.022f), {0.0570f, 0.0430f, 0.0400f});
    c.ball(at(0, 0.080f, 0.008f), {0.0470f * w, 0.0700f, 0.0560f});
    c.both([&] {
        c.melt(0.013f).limb(at(0.0445f * w * f.jaw, 0.048f, -0.012f), at(0.0140f * f.chin, 0.0125f, 0.050f), 0.0135f * f.jaw, 0.0112f * f.jaw);              // jaw
        c.melt(0.013f).limb(at(0.0310f * w, 0.0795f, 0.0535f), at(0.0530f * w, 0.0885f, 0.0170f), 0.0098f * f.cheek, 0.0080f * f.cheek);        // cheekbone
        c.melt(0.016f).ball(at(0.0470f * w, 0.0640f, 0.0040f), {0.0100f, 0.0260f, 0.0200f}, {0, 0, 0.1f});
        c.melt(0.010f).limb(at(0.0085f, 0.1155f, 0.0620f), at(0.0350f, 0.1235f, 0.0545f), 0.0078f * f.brow, 0.0084f * f.brow);      // brow
        c.limb(at(0.0350f, 0.1235f, 0.0530f), at(0.0560f, 0.1140f, 0.0310f), 0.0082f * f.brow, 0.0060f * f.brow);
        c.melt(0.018f).cutBall(at(0.0770f, 0.1300f, 0.0300f), {0.0140f, 0.0230f, 0.0240f});                                         // temple
        if (!f.young) c.melt(0.009f).cutBall(at(0.0530f * w, 0.0520f, 0.0500f), {0.0110f, 0.0210f, 0.0150f}, {0, 0.6f, 0.35f});                    // hollow cheek
    });
    c.melt(0.010f).color(plain).ball(at(0, 0.0120f, 0.0560f), vec3(0.0175f, 0.0125f, 0.0130f) * f.chin);
    if (f.chin > 1.05f) c.melt(0.004f).cutLimb(at(0, 0.018f, 0.0755f), at(0, 0.006f, 0.0740f), 0.0030f, 0.0025f);
    c.color(shade).both([&] { c.melt(0.011f).cutBall(at(0.0290f, 0.1010f, 0.0680f), {0.0185f, 0.0115f, 0.0145f}, {0, 0.25f, -0.10f}); });    // sockets

    // mouth
    c.color(plain).melt(0.016f).ball(at(0, 0.0430f, 0.0530f), {0.0290f, 0.0220f, 0.0230f});
    c.color(lip).both([&] {
        c.melt(0.0035f).limb(at(0.0035f, 0.0452f, 0.0762f), at(0.0235f, 0.0400f, 0.0655f), 0.0046f * f.lips, 0.0018f);
        c.limb(at(0.0000f, 0.0353f, 0.0750f), at(0.0195f, 0.0383f, 0.0670f), 0.0056f * f.lips, 0.0020f);
    });
    c.color(vec3(0.34f, 0.18f, 0.16f)).melt(0.0022f).both([&] {
        c.cutLimb(at(0, 0.0403f, 0.0812f), at(0.0130f, 0.0402f, 0.0770f), 0.0016f, 0.0015f);
        c.cutLimb(at(0.0130f, 0.0402f, 0.0770f), at(0.0262f, 0.0378f + 0.0030f * std::max(0.0f, 1 - f.age), 0.0680f), 0.0015f, 0.0010f);
    });
    c.color(shade).both([&] {
        if (!f.young) c.melt(0.007f).cutLimb(at(0.0155f, 0.0650f, 0.0745f), at(0.0310f, 0.0400f, 0.0640f), 0.0018f * f.age, 0.0022f * f.age);
        c.melt(0.006f).cutLimb(at(0.0040f, 0.0520f, 0.0815f), at(0.0040f, 0.0570f, 0.0815f), 0.0008f, 0.0008f);
    });
    c.melt(0.008f).cutBall(at(0, 0.0255f, 0.0790f), {0.0140f, 0.0045f, 0.0060f});

    // nose
    const float nz = 0.0815f + 0.014f * f.noseLong;
    c.color(plain).melt(0.0075f).limb(at(0, 0.1140f, 0.0620f), at(0, 0.0900f, 0.0725f + 0.0055f * f.noseHook + 0.006f * f.noseLong), 0.0070f, 0.0076f * f.noseWide);
    c.color(warm).melt(0.0060f).limb(at(0, 0.0900f, 0.0725f + 0.0055f * f.noseHook + 0.006f * f.noseLong), at(0, 0.0690f, nz), 0.0066f * f.noseWide, 0.0078f * f.noseWide);
    c.both([&] {
        c.melt(0.0040f).ball(at(0.0098f * f.noseWide, 0.0655f, nz - 0.0090f), {0.0060f, 0.0060f, 0.0088f}, {0, 0.2f, 0});
        c.color(dark).melt(0.0020f).cutBall(at(0.0062f * f.noseWide, 0.0592f, nz - 0.0035f), {0.0036f, 0.0032f, 0.0050f});
        c.color(warm);
    });

    // eyes: lids drawn over the ball, a crease above, a bag below
    c.color(vec3(0.94f, 0.84f, 0.80f)).both([&] {
        c.melt(0.0050f).ball(at(0.0290f, 0.1005f, 0.0490f), vec3(0.0142f));
        c.melt(0.0030f).limb(at(0.0170f, 0.1055f, 0.0615f), at(0.0410f, 0.1055f, 0.0545f), 0.0024f, 0.0026f);
        if (!f.young) c.color(shade).melt(0.004f).cutLimb(at(0.0190f, 0.0885f, 0.0660f), at(0.0370f, 0.0880f, 0.0600f), 0.0012f * f.age, 0.0012f * f.age);
        c.color(vec3(0.30f, 0.20f, 0.17f)).melt(0.0010f).cutBall(at(0.0290f, 0.1003f, 0.0640f), {0.0112f, f.young ? 0.0058f : 0.0043f, 0.0110f}, {0, 0.22f, -0.06f});
        c.color(vec3(0.94f, 0.84f, 0.80f));
    });
    if (f.age > 1.2f) c.color(shade).both([&] {     // frown and furrows
        c.melt(0.005f).cutLimb(at(0.0045f, 0.1180f, 0.0725f), at(0.0060f, 0.1340f, 0.0690f), 0.0014f, 0.0008f);
        c.melt(0.006f).cutLimb(at(0.0020f, 0.1470f, 0.0655f), at(0.0340f, 0.1490f, 0.0540f), 0.0010f, 0.0006f);
    });

    // ears
    c.color(warm).both([&] {
        c.melt(0.0050f).ball(at(0.0690f, 0.0940f, -0.0160f), {0.0066f, 0.0205f, 0.0130f}, {0.15f, -0.40f, -0.16f});
        c.color(dark).melt(0.0030f).cutBall(at(0.0755f, 0.0955f, -0.0125f), {0.0062f, 0.0135f, 0.0080f}, {0.15f, -0.35f, -0.12f});
        c.color(warm);
    });
    return c;
}

const Features kHawk{1.10f, 1.02f, 1.10f, 1.05f, 0.95f, 1.2f, 0.85f, 1.10f, 0.96f, 1.5f};
const Features kBroad{1.28f, 1.12f, 1.05f, 0.55f, 1.28f, 0.6f, 1.05f, 1.20f, 1.08f, 1.3f};
const Features kSharp{0.52f, 0.76f, 1.04f, 0.42f, 0.76f, 0.4f, 0.98f, 0.70f, 0.90f, 0.5f};
const Features kSoft{0.50f, 0.82f, 0.98f, 0.20f, 0.90f, 0.1f, 1.10f, 0.72f, 0.95f, 0.35f};
const Features kKid{0.45f, 0.88f, 0.66f, -0.20f, 0.88f, -0.4f, 1.00f, 0.70f, 1.00f, 0.0f, true};

// --- the workshop ------------------------------------------------------------------------------

struct Work {
    Skin s;
    bool close;         // for portraits
    bool tiny;          // for the usual height of the camera, where a person is an inch tall
    float cell() const { return close ? kNear : tiny ? kTiny : kFar; }
    size_t mark() const { return s.i.size(); }
};

engine::Painter matter(Stuff m, vec3 color = vec3(1), float ink = 1) {
    return [=](vec3, vec3, Paint& p) { p.stuff = static_cast<int>(m), p.color *= color, p.ink = ink; };
}

void bind(Paint& p, int a, int b, float share) { p.bone[0] = a, p.bone[1] = b, p.share = share; }

// Fur grows out of whatever lies between two marks: clumps that follow `comb`, dark at the root and pale at the tip.
void fur(Work& w, size_t from, size_t count, float length, float width, uint32_t seed, const std::function<vec3(vec3, vec3)>& comb,
         vec3 dark = vec3(0.50f), vec3 light = vec3(1.30f), Stuff stuff = Stuff::Fur) {
    const float inked = w.close ? 0.35f : 0.0f;       // from afar the lines would drown the fur
    if (w.tiny) count = count * 17 / 100, width *= 2.3f;
    else if (!w.close) count = count * 3 / 10, width *= 1.8f;
    for (const engine::Spot& at : engine::scatter(w.s, from, count, seed)) {
        const auto h = static_cast<uint32_t>(&at - &at) + static_cast<uint32_t>(std::abs(at.p.x * 91000) + std::abs(at.p.y * 57000) + std::abs(at.p.z * 77000)) + seed;
        const float a = hash01(h), b = hash01(h + 1), len = length * (0.65f + 0.7f * a);
        const vec3 way = comb(at.p, at.n);
        if (way == vec3(0)) continue;
        vec3 dir = glm::normalize(way + (vec3(hash01(h + 2), hash01(h + 3), hash01(h + 4)) - 0.5f) * 0.55f);
        dir = glm::normalize(dir - at.n * std::min(0.0f, glm::dot(dir, at.n)) + at.n * 0.12f);
        Lock l;
        l.spine = {at.p - at.n * 0.003f, at.p + dir * len * 0.45f + at.n * len * 0.16f, at.p + dir * len + at.n * len * 0.02f - vec3(0, len * 0.14f, 0)};
        l.width = width * (0.7f + 0.6f * b), l.thick = 0.45f, l.lie = at.n, l.sides = w.close ? 4 : 3;
        const float tone = 0.78f + 0.44f * hash01(h + 5);
        l.root = dark * tone, l.tip = light * tone;
        engine::addLock(w.s, l, [&](vec3, vec3, Paint& p) { bind(p, at.v.bone[0], at.v.bone[1], static_cast<float>(at.v.bone[2]) / 255), p.stuff = static_cast<int>(stuff), p.ink = inked; }, 0.55f);
    }
}

void strand(Work& w, std::vector<vec3> pts, float width, float thick, vec3 lie, vec3 root, vec3 tip, const engine::Painter& paint, float blunt = 0, int sides = 5) {
    // rounded through its points
    std::vector<vec3> fine;
    const int steps = w.close ? 4 : w.tiny ? 1 : 2;
    if (w.tiny) sides = 3;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const vec3 a = pts[i ? i - 1 : 0], b = pts[i], c = pts[i + 1], d = pts[std::min(i + 2, pts.size() - 1)];
        for (int k = 0; k < steps; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(steps);
            fine.push_back(0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t));
        }
    }
    fine.push_back(pts.back());
    engine::addLock(w.s, {fine, width, thick, lie, root, tip, blunt, sides}, paint, 0.15f);
}

// A band wound along points: thongs, belts, lashings.
void thong(Work& w, const std::vector<vec3>& pts, float r, const engine::Painter& paint, vec3 color, float flat = 0.6f, vec3 lie = {0, 0, 1}) {
    strand(w, pts, r, flat, lie, color, color, paint, 1, 6);
}

void bead(Work& w, vec3 c, vec3 r, const engine::Painter& paint, vec3 turn = {0, 0, 0}) {
    Clay k;
    k.ball(c, r, turn);
    const float cell = std::max(std::min({r.x, r.y, r.z}) * (w.close ? 0.42f : w.tiny ? 1.0f : 0.8f), 0.0014f);
    engine::cover(w.s, k, c - glm::max(r.x, glm::max(r.y, r.z)) - cell * 2, c + glm::max(r.x, glm::max(r.y, r.z)) + cell * 2, cell, {}, paint);
}

engine::Painter on(int a, int b, float share, Stuff m, float ink = 0.6f) {
    return [=](vec3, vec3, Paint& p) { bind(p, a, b, share), p.stuff = static_cast<int>(m), p.ink = ink; };
}

// --- clothes -----------------------------------------------------------------------------------


void boots(Work& w, Build build, const Clay& flesh) {
    const Rest r = restOf(build);
    const float L = of(build).limb, top = r.ankle.y + (build == Build::Child ? 0.085f : 0.125f);
    Clay c;
    c.pairedFrom(ArmR);
    const vec3 A = r.ankle;
    c.both([&] {
        const float x = A.x;
        c.bone(ShinL).melt(0.02f).limb(A + vec3(0, 0.005f, 0), glm::mix(A, r.knee, 0.72f), 0.031f * L, 0.042f * L);
        c.bone(FootL).melt(0.024f).ball({x, 0.030f, A.z - 0.020f}, vec3(0.030f, 0.030f, 0.034f));
        c.limb({x, 0.050f, A.z + 0.004f}, {x + 0.009f, 0.028f, A.z + 0.074f}, 0.033f, 0.023f);
        c.ball({x + 0.011f, 0.022f, A.z + 0.082f}, {0.032f, 0.020f, 0.034f});
    });
    const float cell = w.cell();
    const size_t from = w.mark();
    engine::cover(w.s, c, {-0.16f, -0.02f, -0.10f}, {0.16f, top + 0.03f, 0.15f}, cell,
        [&](vec3 p, float d) {
            const float wrap = 0.0016f * std::sin((p.y + std::abs(p.x) * 0.3f) * 210.0f);
            return std::max({d + wrap, p.y - top - 0.008f * grit(p, 120), 0.002f - p.y});
        },
        [&](vec3 p, vec3, Paint& a) { a.stuff = static_cast<int>(Stuff::Hide), a.color = vec3(0.62f, 0.52f, 0.46f) * (p.y < 0.012f ? 0.55f : 1.0f); });
    // a cuff of fur, and thongs crossed up the shin
    const size_t cuff = w.mark();
    engine::cover(w.s, c, {-0.16f, top - 0.05f, -0.10f}, {0.16f, top + 0.04f, 0.10f}, cell,
        [&](vec3 p, float d) { return glm::length(vec2(d - 0.004f, p.y - top)) - 0.011f; }, matter(Stuff::Fur, vec3(0.7f)));
    fur(w, cuff, 150, 0.034f, 0.0062f, 11, [](vec3, vec3 n) { return n * 0.35f + vec3(0, -1, 0); });
    for (float side : {-1.0f, 1.0f})
        for (int wind = 0; wind < 2; ++wind) {
            std::vector<vec3> pts;
            for (int i = 0; i <= 14; ++i) {
                const float t = static_cast<float>(i) / 14, a = (wind ? 1.0f : -1.0f) * (t * 2.2f * kPi) + kPi / 2;
                const vec3 mid = glm::mix(A + vec3(0, 0.012f, 0), glm::mix(A, r.knee, 0.72f), t * 0.82f);
                const float rad = glm::mix(0.0335f, 0.0425f, t) * L;
                pts.push_back(vec3(mid.x * side, mid.y, mid.z) + vec3(std::cos(a) * rad, 0, std::sin(a) * rad));
            }
            thong(w, pts, 0.0036f, on(side > 0 ? ShinL : ShinR, side > 0 ? ShinL : ShinR, 1, Stuff::Hide), vec3(0.34f, 0.26f, 0.22f), 0.8f);
        }
    (void)from, (void)flesh;
}

void inside(vec3 p, vec3 n, Paint& a) { if (p.x * n.x + p.z * n.z < 0) a.ink = 0, a.color *= 0.5f; }     // the lining casts no outline

void skirtBones(vec3 p, Paint& a, float top, float hem) {     // cloth over the thighs goes with the thighs
    bind(a, p.x > 0 ? ThighL : ThighR, Pelvis, 0.86f * step01(top, hem, p.y) * step01(0.0f, 0.065f, std::abs(p.x)));
}
void apronBones(vec3 p, Paint& a) { bind(a, Apron, Pelvis, step01(0.545f, 0.47f, p.y)); }

void garbMan(Work& w) {
    const Clay flesh = body(Build::Man);
    const Rest r = restOf(Build::Man);
    const float cell = w.cell(), thick = std::max(0.0098f, cell * 1.5f);
    boots(w, Build::Man, flesh);

    // kilt: a hide wrapped once round, long in front and behind, open over the thighs
    Clay none;
    none.ball({0, 0.4f, 0}, vec3(0.3f));
    const size_t kilt = w.mark();
    engine::cover(w.s, flesh, {-0.20f, 0.24f, -0.18f}, {0.20f, 0.56f, 0.20f}, cell,
        [&](vec3 p, float body_) {
            const float t = std::clamp((0.545f - p.y) / 0.27f, 0.0f, 1.0f), a = std::atan2(p.z, p.x);
            const float fold = 0.0060f * std::sin(a * 11 + p.y * 9) * t + 0.004f * std::sin(a * 5 + 1) * t;
            const vec2 rad(glm::mix(0.107f, 0.146f, std::sqrt(t)) + fold, glm::mix(0.082f, 0.122f, std::sqrt(t)) + fold);
            const vec2 q = vec2(p.x, p.z) / rad;
            const float d = (glm::length(q) - 1) * std::min(rad.x, rad.y), side = std::abs(std::cos(a));
            const float close = std::min(d, body_ - 0.007f);
            const float hem = 0.292f + 0.115f * side * side * side + 0.016f * std::sin(a * 9 + 0.7f) * std::sin(a * 23) + (p.x > 0 ? 0.02f : 0.0f) * side;
            return std::max({std::abs(close) - thick * 0.5f, p.y - 0.545f, hem - p.y});
        },
        [&](vec3 p, vec3 n, Paint& a) {
            skirtBones(p, a, 0.54f, 0.36f), a.stuff = static_cast<int>(Stuff::Hide);
            const float t = std::clamp((0.545f - p.y) / 0.25f, 0.0f, 1.0f);
            a.color = glm::mix(vec3(1.02f), vec3(0.66f, 0.60f, 0.55f), t * t);
            inside(p, n, a);
        });
    (void)kilt;
    // the loin flap in the tribe's colour
    Clay flap;
    flap.ball({0, 0.42f, 0.11f}, vec3(0.2f));
    engine::cover(w.s, flap, {-0.07f, 0.24f, 0.05f}, {0.07f, 0.56f, 0.17f}, cell,
        [&](vec3 p, float) {
            const float t = std::clamp((0.55f - p.y) / 0.28f, 0.0f, 1.0f), z = 0.099f + 0.046f * std::sqrt(t) - p.x * p.x * 3.0f + 0.003f * std::sin(p.x * 160) * t;
            const float half = glm::mix(0.036f, 0.046f, t), hem = 0.262f + 0.020f * std::abs(std::sin(p.x * 95)) + 0.35f * std::abs(p.x);
            return std::max({std::abs(p.z - z) - thick * 0.5f, std::abs(p.x) - half, p.y - 0.55f, hem - p.y});
        },
        [&](vec3 p, vec3, Paint& a) { apronBones(p, a), a.stuff = static_cast<int>(Stuff::Pigment), a.color = vec3(p.y < 0.31f ? 0.62f : 1.0f); });

    // belt: a roll of fur bound with thong, bone toggle, pouch, flint knife in its sheath
    const size_t roll = w.mark();
    engine::cover(w.s, none, {-0.16f, 0.50f, -0.14f}, {0.16f, 0.60f, 0.14f}, cell,
        [](vec3 p, float) {
            const vec2 rad(0.103f, 0.080f);
            const float d = (glm::length(vec2(p.x, p.z) / rad) - 1) * 0.088f, y = p.y - 0.546f - 0.05f * p.z;
            return glm::length(vec2(d, y * 0.72f)) - 0.0145f;
        },
        [](vec3, vec3, Paint& a) { bind(a, Pelvis, Chest, 0.85f), a.stuff = static_cast<int>(Stuff::Fur), a.color = vec3(0.72f); });
    fur(w, roll, 230, 0.028f, 0.0060f, 21, [](vec3, vec3 n) { return n * 0.5f + vec3(0, -1, 0); });
    auto round = [&](float y, float grow, float size, vec3 color) {
        std::vector<vec3> pts;
        for (int i = 0; i <= 26; ++i) {
            const float a = 2 * kPi * static_cast<float>(i) / 26;
            pts.push_back({std::cos(a) * (0.103f + grow), y + 0.05f * std::sin(a) * 0.08f, std::sin(a) * (0.080f + grow)});
        }
        thong(w, pts, size, on(Pelvis, Chest, 0.85f, Stuff::Hide), color, 0.7f, {0, 1, 0});
    };
    round(0.551f, 0.0165f, 0.0052f, vec3(0.40f, 0.30f, 0.25f));
    round(0.538f, 0.0165f, 0.0044f, vec3(0.32f, 0.24f, 0.20f));
    bead(w, {0.010f, 0.546f, 0.106f}, {0.020f, 0.0065f, 0.0065f}, on(Pelvis, Pelvis, 1, Stuff::Bone));
    bead(w, {0.093f, 0.505f, 0.062f}, {0.022f, 0.028f, 0.015f}, on(Pelvis, ThighL, 0.6f, Stuff::Hide), {0, 0.9f, 0});
    bead(w, {0.095f, 0.520f, 0.066f}, {0.024f, 0.012f, 0.017f}, on(Pelvis, ThighL, 0.6f, Stuff::Fur), {0, 0.9f, 0});
    strand(w, {{-0.112f, 0.560f, 0.022f}, {-0.126f, 0.50f, 0.018f}, {-0.140f, 0.42f, 0.010f}}, 0.014f, 0.45f, {-1, 0, 0}, vec3(0.45f, 0.34f, 0.28f), vec3(0.38f, 0.28f, 0.23f), on(Pelvis, ThighR, 0.5f, Stuff::Hide));
    strand(w, {{-0.108f, 0.605f, 0.024f}, {-0.112f, 0.556f, 0.022f}}, 0.0085f, 0.9f, {-1, 0, 0}, vec3(1), vec3(0.8f), on(Pelvis, ThighR, 0.6f, Stuff::Bone), 1);

    // bindings on the forearms
    engine::cover(w.s, flesh, {-0.34f, 0.50f, -0.06f}, {0.34f, 0.70f, 0.10f}, cell,
        [&](vec3 p, float d) {
            const vec3 q(std::abs(p.x), p.y, p.z), dir = r.palm - r.elbow;
            const float t = glm::dot(q - r.elbow, dir) / glm::dot(dir, dir);
            const float ridge = 0.0014f * std::abs(std::sin(t * 34 + std::atan2(q.z - 0.01f, q.x - r.elbow.x) * 0.5f));
            return std::max({d - 0.0045f - ridge, -(d + 0.012f), (0.34f - t) * 0.2f, (t - 0.74f) * 0.2f, 0.2f - q.x});
        },
        [](vec3 p, vec3, Paint& a) { bind(a, p.x > 0 ? ForeL : ForeR, p.x > 0 ? HandL : HandR, 0.97f), a.stuff = static_cast<int>(Stuff::Hide), a.color = vec3(0.60f, 0.50f, 0.44f); });

    // the tribe's sash across the chest
    const vec3 across = glm::normalize(vec3(0.62f, -0.78f, 0.0f));
    engine::cover(w.s, flesh, {-0.17f, 0.52f, -0.13f}, {0.19f, 0.95f, 0.13f}, cell,
        [&](vec3 p, float d) {
            const float s = glm::dot(p - vec3(0.0f, 0.735f, 0), across), fold = 0.0022f * std::sin(s * 330 + p.y * 30);
            return std::max({d - 0.0050f - fold, -(d + 0.010f), std::abs(s) - 0.027f, 0.545f - p.y, p.x - 0.150f});
        },
        [](vec3 p, vec3, Paint& a) {
            bind(a, Chest, Pelvis, step01(0.52f, 0.64f, p.y)), a.stuff = static_cast<int>(Stuff::Pigment), a.color = vec3(0.92f + 0.14f * grit(p, 70));
        });
}

void garbWoman(Work& w, bool child) {
    const Build build = child ? Build::Child : Build::Woman;
    const Clay flesh = body(build);
    const float cell = w.cell(), thick = std::max(0.0098f, cell * 1.5f);
    boots(w, build, flesh);
    const float hips = child ? 0.088f : 0.103f;
    // a tunic of two hides laced over one shoulder, belted, ragged at the thigh
    engine::cover(w.s, flesh, {-0.22f, 0.24f, -0.18f}, {0.22f, 0.93f, 0.18f}, cell,
        [&](vec3 p, float d) {
            const float a = std::atan2(p.z, p.x), t = std::clamp((0.56f - p.y) / 0.25f, 0.0f, 1.0f);
            const float fold = 0.0050f * std::sin(a * 12 + p.y * 14) * t + 0.0010f * std::sin(p.y * 90 + p.x * 70 + 2 * std::sin(p.x * 40)) * (1 - t);
            const vec2 rad(glm::mix(hips, hips + 0.038f, std::sqrt(t)), glm::mix(0.079f, 0.110f, std::sqrt(t)));
            const float skirt = (glm::length(vec2(p.x, p.z) / rad) - 1) * rad.y;
            const float form = glm::mix(std::min(skirt, d - 0.007f), d - 0.006f, step01(0.50f, 0.60f, p.y));
            const float hem = 0.318f + 0.016f * std::sin(a * 9) * std::sin(a * 21 + 2) + 0.05f * std::pow(std::abs(std::cos(a)), 4.0f);
            const float neckline = child ? p.y - 0.865f + 0.05f * std::abs(p.z) : p.y - 0.842f - 0.42f * p.x;     // bare right shoulder
            const float arm = std::abs(p.x) - (child ? 0.108f : 0.112f) - std::max(0.0f, p.y - 0.80f) * 0.1f - 0.5f * std::clamp(0.775f - p.y, 0.0f, 0.066f) - (p.y < 0.56f ? 0.03f : 0.0f);
            return std::max({std::abs(form + fold - thick * 0.3f) - thick * 0.5f, neckline * 0.8f, hem - p.y, arm});
        },
        [&](vec3 p, vec3 n, Paint& a) {
            inside(p, n, a);
            if (p.y < 0.55f) skirtBones(p, a, 0.55f, 0.38f);
            else bind(a, Chest, Pelvis, step01(0.52f, 0.64f, p.y));
            a.stuff = static_cast<int>(Stuff::Hide);
            const float t = std::clamp((0.55f - p.y) / 0.22f, 0.0f, 1.0f);
            a.color = glm::mix(vec3(1.05f), vec3(0.70f, 0.63f, 0.58f), t * t);
        });
    // fur turned out along the neckline and the hem
    const size_t trim = w.mark();
    engine::cover(w.s, flesh, {-0.20f, 0.26f, -0.18f}, {0.20f, 0.93f, 0.18f}, cell,
        [&](vec3 p, float d) {
            const float neckline = child ? p.y - 0.865f + 0.05f * std::abs(p.z) : p.y - 0.842f - 0.42f * p.x, a = std::atan2(p.z, p.x);
            const vec2 rad(hips + 0.038f, 0.110f);
            const float skirt = (glm::length(vec2(p.x, p.z) / rad) - 1) * rad.y, hem = p.y - 0.330f - 0.05f * std::pow(std::abs(std::cos(a)), 4.0f);
            const float collar = std::max(glm::length(vec2(neckline * 0.9f, d - 0.009f)) - 0.0105f, std::abs(p.x) - 0.118f);
            return p.y > 0.6f ? collar : glm::length(vec2(hem, skirt)) - 0.0110f;
        },
        [](vec3 p, vec3, Paint& a) {
            if (p.y < 0.6f) skirtBones(p, a, 0.55f, 0.38f);
            else bind(a, Chest, Chest, 1);
            a.stuff = static_cast<int>(Stuff::Fur), a.color = vec3(0.75f), a.ink = 0.5f;
        });
    fur(w, trim, 620, 0.030f, 0.0058f, 61, [](vec3 p, vec3 n) { return n * 0.45f + vec3(p.x * 2, -1, 0); });
    // belt in the tribe's colour, knotted, its ends hanging
    const vec2 waist = child ? vec2(0.092f, 0.076f) : vec2(0.088f, 0.073f);
    engine::cover(w.s, flesh, {-0.15f, 0.55f, -0.14f}, {0.15f, 0.65f, 0.14f}, cell,
        [&](vec3 p, float d) {
            const float y = p.y - 0.600f;
            return std::max({std::abs(d - 0.009f - thick * 0.75f) - 0.0075f - 0.0015f * std::sin(y * 300), std::abs(y) - 0.019f, std::abs(p.x) - 0.135f});
        },
        [](vec3, vec3, Paint& a) { bind(a, Chest, Pelvis, step01(0.52f, 0.64f, 0.6f)), a.stuff = static_cast<int>(Stuff::Pigment); });
    bead(w, {0.030f, 0.600f, waist.y + 0.002f}, {0.013f, 0.012f, 0.010f}, on(Chest, Pelvis, 0.6f, Stuff::Pigment));
    for (float x : {0.022f, 0.042f})
        strand(w, {{0.030f, 0.596f, waist.y + 0.006f}, {x, 0.53f, waist.y + 0.024f}, {x + 0.006f, 0.44f, waist.y + 0.040f}}, 0.013f, 0.3f, {0, 0, 1}, vec3(1), vec3(0.7f), [](vec3 p, vec3, Paint& a) { bind(a, Apron, Pelvis, step01(0.585f, 0.48f, p.y)), a.stuff = static_cast<int>(Stuff::Pigment); }, 0.7f);
    if (child) return;
    // a trim of fur along the neckline, and a string of shells
    std::vector<vec3> pts;
    for (int i = 0; i <= 10; ++i) {
        const float a = kPi * (0.06f + 0.88f * static_cast<float>(i) / 10);
        pts.push_back({std::cos(a) * 0.050f, 0.872f - 0.052f * std::sin(a), 0.010f + 0.052f * std::sin(a)});
    }
    thong(w, pts, 0.0022f, on(Chest, Neck, 0.8f, Stuff::Hide), vec3(0.3f));
    for (int i = 1; i < 10; ++i) bead(w, pts[static_cast<size_t>(i)] + vec3(0, -0.006f, 0.004f), vec3(0.0058f, 0.0078f, 0.0048f) * (i == 5 ? 1.5f : 1.0f), on(Chest, Neck, 0.8f, i % 3 ? Stuff::Bone : Stuff::Pigment));
}

// The pelt down the back.
void cape(Work& w) {
    constexpr int kCols = 18, kRows = 16;
    auto at = [](float c, float v) {
        v = std::max(v, 0.0f);
        const float a = kPi * glm::mix(glm::mix(0.02f, 0.10f, std::min(v * 2, 1.0f)), glm::mix(0.98f, 0.90f, std::min(v * 2, 1.0f)), c);
        const float wide = glm::mix(0.150f, 0.215f, std::sqrt(v)), deep = glm::mix(0.075f, 0.176f, std::pow(v, 0.7f));
        const float fold = 1 + 0.085f * std::sin(c * 19) * v;
        const float torn = v > 0.93f ? 0.055f * std::abs(std::sin(c * 23)) : 0.0f;
        return vec3(std::cos(a) * wide * fold, 0.888f - 0.64f * v + torn + 0.03f * std::abs(std::cos(a)) * (1 - v), -std::sin(a) * deep * fold - 0.020f - 0.016f * v);
    };
    auto bones = [](float v, Paint& p) {
        if (v < 0.35f) bind(p, Chest, CapeTop, 1 - v / 0.35f);
        else bind(p, CapeTop, CapeTail, 1 - step01(0.40f, 0.95f, v));
    };
    const size_t from = w.mark();
    const auto base = static_cast<uint32_t>(w.s.v.size());
    for (int side = 0; side < 2; ++side)
        for (int r = 0; r <= kRows; ++r)
            for (int c = 0; c <= kCols; ++c) {
                const float u = static_cast<float>(c) / kCols, v = static_cast<float>(r) / kRows;
                const vec3 p = at(u, v), du = at(u + 0.01f, v) - at(u - 0.01f, v), dv = at(u, std::min(v + 0.01f, 0.92f)) - at(u, std::min(v, 0.92f) - 0.01f);
                vec3 n = glm::normalize(glm::cross(dv, du));
                if (n.x * p.x + n.z * (p.z + 0.02f) < 0) n = -n;
                Paint a;
                bones(v, a);
                a.stuff = static_cast<int>(side ? Stuff::Hide : Stuff::Fur);
                a.color = side ? vec3(0.45f, 0.38f, 0.34f) : vec3(0.62f);
                engine::SkinVertex sv{};
                sv.pos = p - n * (side ? 0.008f : 0.0f);
                const vec3 nn = side ? -n : n;
                for (int k = 0; k < 3; ++k) sv.normal[k] = static_cast<int8_t>(std::lround(nn[k] * 127)), sv.color[k] = static_cast<uint8_t>(std::lround(std::min(a.color[k], 1.0f) * 255));
                sv.normal[3] = 60, sv.color[3] = side ? 165 : 200;
                sv.bone[0] = static_cast<uint8_t>(a.bone[0]), sv.bone[1] = static_cast<uint8_t>(a.bone[1]), sv.bone[2] = static_cast<uint8_t>(std::lround(a.share * 255)), sv.bone[3] = static_cast<uint8_t>(a.stuff);
                w.s.v.push_back(sv);
            }
    const uint32_t row = kCols + 1, sheet = row * (kRows + 1);
    auto quads = [&](uint32_t o) {
        for (uint32_t r = 0; r < kRows; ++r)
            for (uint32_t c = 0; c < kCols; ++c) {
                const uint32_t a = o + r * row + c;
                for (uint32_t k : {a, a + 1, a + row + 1, a, a + row + 1, a + row}) w.s.i.push_back(k);
            }
    };
    quads(base);
    fur(w, from, 2600, 0.055f, 0.0085f, 31, [](vec3 p, vec3 n) {       // long hair is left on along the edges only
        const float edge = std::max(step01(0.36f, 0.31f, p.y), step01(-0.095f, -0.055f, p.z - 0.10f * (0.888f - p.y) + 0.06f * p.y - 0.03f));
        return edge > 0.5f ? n * 0.42f + vec3(p.x * 0.8f, -1, 0) : vec3(0);
    }, vec3(0.42f), vec3(1.35f));
    quads(base + sheet);
}

// Wolf fur heaped on the shoulders.
void mantle(Work& w) {
    Clay c;
    c.bone(Chest).melt(0.03f);
    c.both([&] {
        c.limb({0.150f, 0.888f, 0.008f}, {0.098f, 0.910f, -0.050f}, 0.032f, 0.033f);
        c.limb({0.098f, 0.910f, -0.050f}, {0, 0.915f, -0.078f}, 0.033f, 0.033f);
        c.limb({0.150f, 0.888f, 0.008f}, {0.098f, 0.876f, 0.055f}, 0.030f, 0.021f);
        c.limb({0.098f, 0.876f, 0.055f}, {0.066f, 0.835f, 0.082f}, 0.021f, 0.012f);
    });
    const size_t from = w.mark();
    engine::cover(w.s, c, {-0.22f, 0.80f, -0.15f}, {0.22f, 0.97f, 0.13f}, w.cell(), {}, [](vec3 p, vec3, Paint& a) {
        const float reach = step01(0.115f, 0.19f, std::abs(p.x)) * 0.45f;
        bind(a, Chest, p.x > 0 ? ArmL : ArmR, 1 - reach), a.stuff = static_cast<int>(Stuff::Fur), a.color = vec3(0.55f);
    });
    fur(w, from, 1500, 0.070f, 0.0082f, 41, [](vec3 p, vec3 n) { return n * 0.55f + vec3(p.x * 2.2f, -0.72f, p.z > 0 ? 0.15f : -0.35f); }, vec3(0.42f), vec3(1.45f));
}

// The hunter wears the face of the wolf that taught them.
void wolfHood(Work& w) {
    auto at = [](float x, float y, float z) { return kChin + vec3(x, y, z); };
    Clay c;
    c.bone(Head).melt(0.022f);
    c.ball(at(0, 0.150f, -0.024f), {0.0850f, 0.0760f, 0.0960f});
    c.limb(at(0, 0.202f, 0.018f), at(0, 0.196f, 0.082f), 0.042f, 0.026f);
    c.limb(at(0, 0.196f, 0.082f), at(0, 0.181f, 0.132f), 0.024f, 0.0165f);
    c.both([&] {
        c.melt(0.010f).limb(at(0.014f, 0.222f, 0.044f), at(0.034f, 0.214f, 0.034f), 0.010f, 0.012f);       // brow of the wolf
        c.limb(at(0.016f, 0.182f, 0.078f), at(0.010f, 0.172f, 0.128f), 0.012f, 0.009f);                     // its lip
        c.melt(0.016f).limb(at(0.072f, 0.130f, 0.004f), at(0.070f, 0.040f, -0.006f), 0.019f, 0.016f);       // cheeks hanging beside the face
        c.limb(at(0.070f, 0.040f, -0.006f), at(0.078f, -0.040f, 0.000f), 0.016f, 0.014f);
        c.melt(0.006f).limb(at(0.046f, 0.215f, -0.006f), at(0.066f, 0.268f, -0.020f), 0.0200f, 0.0035f);    // ears
        c.melt(0.004f).cutLimb(at(0.050f, 0.224f, 0.012f), at(0.066f, 0.258f, -0.004f), 0.0095f, 0.0020f);
        c.color(vec3(0.12f)).melt(0.004f).cutBall(at(0.0235f, 0.2095f, 0.0610f), {0.0085f, 0.0045f, 0.0090f}, {0, 0.4f, 0.5f});
        c.color(vec3(1));
    });
    c.melt(0.03f).limb(at(0, 0.10f, -0.085f), at(0, -0.02f, -0.100f), 0.050f, 0.058f);
    const size_t from = w.mark();
    engine::cover(w.s, c, at(-0.12f, -0.09f, -0.18f), at(0.12f, 0.29f, 0.16f), w.close ? 0.0036f : w.tiny ? 0.0125f : 0.0080f,
        [&](vec3 p, float d) {
            const vec3 q = p - kChin;       // hollowed out for the head inside, open at the face
            const float head = glm::length((q - vec3(0, 0.105f, 0.030f)) / vec3(0.0640f, 0.0830f, 0.0900f)) - 1;
            return std::max(d, -head * 0.064f);
        },
        [](vec3 p, vec3, Paint& a) {
            const float down = step01(0.905f, 1.00f, p.y);
            bind(a, Head, Chest, 0.15f + 0.85f * down), a.stuff = static_cast<int>(Stuff::Fur), a.color *= vec3(0.66f), a.ink = 0.8f;
        });
    bead(w, at(0, 0.186f, 0.1475f), {0.0098f, 0.0080f, 0.0070f}, [](vec3, vec3, Paint& p) { bind(p, Head, Head, 1), p.stuff = static_cast<int>(Stuff::Plain), p.color = vec3(0.045f, 0.035f, 0.035f); });
    fur(w, from, 1250, 0.034f, 0.0052f, 51, [](vec3 p, vec3 n) {
        const vec3 q = p - kChin;
        const float snout = step01(0.03f, 0.09f, q.z), ear = step01(0.205f, 0.23f, q.y) * step01(0.02f, 0.04f, std::abs(q.x));
        return glm::mix(glm::mix(vec3(q.x * 3, -0.35f, -0.9f), vec3(0, 0.05f, -1), snout), vec3(q.x, 1, -0.3f), ear) * (snout > 0.5f ? 0.8f : 1.0f) + n * (snout > 0.5f ? 0.02f : 0.22f);
    }, vec3(0.44f), vec3(1.35f));
    for (float s : {-1.0f, 1.0f})
        for (int i = 0; i < 5; ++i) {       // its teeth over the hunter's brow
            const float t = static_cast<float>(i) / 4, len = i == 3 ? 0.024f : 0.0105f;
            const vec3 root = at(s * glm::mix(0.0210f, 0.0095f, t), 0.1710f - 0.004f * t, glm::mix(0.084f, 0.134f, t));
            strand(w, {root + vec3(0, 0.004f, 0), root - vec3(-s * 0.001f, len * 0.5f, -0.001f), root - vec3(0, len, 0.003f)}, i == 3 ? 0.0046f : 0.0036f, 1, {0, 0, 1}, vec3(1), vec3(1.1f), on(Head, Head, 1, Stuff::Bone, 0.4f));
        }
}

void teeth(Work& w) {       // a necklace of claws and canines
    std::vector<vec3> pts;
    for (int i = 0; i <= 14; ++i) {
        const float a = kPi * (0.02f + 0.96f * static_cast<float>(i) / 14), s = std::sin(a);
        pts.push_back({std::cos(a) * 0.072f, 0.904f - 0.100f * s, 0.006f + 0.088f * std::sin(s * 1.5708f)});
    }
    const auto cord = on(Chest, Neck, 0.92f, Stuff::Hide);
    thong(w, pts, 0.0030f, cord, vec3(0.28f, 0.2f, 0.17f), 1);
    for (int i = 2; i <= 12; ++i) {
        const vec3 p = pts[static_cast<size_t>(i)];
        const float mid = 1 - std::abs(static_cast<float>(i) - 7) / 5, len = 0.020f + 0.022f * mid;
        const vec3 lean(p.x * 0.10f, -len, 0.004f);
        strand(w, {p + vec3(0, 0.003f, 0.003f), p + lean * 0.5f + vec3(0, 0, 0.007f), p + lean + vec3(-p.x * 0.05f, 0, 0.001f)}, 0.0062f + 0.0016f * mid, 0.85f, {0, 0, 1}, vec3(0.82f), vec3(1.12f), on(Chest, Neck, 0.96f, Stuff::Bone, 0.5f));
        bead(w, p + vec3(p.x * 0.05f, 0.001f, 0.003f), vec3(0.0042f), on(Chest, Neck, 0.92f, i % 2 ? Stuff::Pigment : Stuff::Hide));
    }
}

// Two strands of ivory beads and shells, with a pierced tooth.
void beads(Work& w) {
    for (int row = 0; row < 2; ++row) {
        const float deep = row ? 0.150f : 0.108f, wide = row ? 0.082f : 0.076f;
        const int n = row ? 21 : 17;
        std::vector<vec3> pts;
        for (int i = 0; i <= n; ++i) {
            const float a = kPi * (0.02f + 0.96f * static_cast<float>(i) / static_cast<float>(n)), s = std::sin(a);
            pts.push_back({std::cos(a) * wide, 0.906f - deep * s, 0.010f + 0.096f * std::sin(s * 1.5708f)});
        }
        thong(w, pts, 0.0026f, on(Chest, Neck, 0.92f, Stuff::Hide), vec3(0.3f, 0.22f, 0.18f), 1);
        for (size_t i = 1; i + 1 < pts.size(); ++i)
            bead(w, pts[i] + vec3(0, 0, 0.003f), i % 4 == 2 ? vec3(0.0085f, 0.0095f, 0.0065f) : vec3(0.0072f), on(Chest, Neck, 0.94f, i % 4 == 0 ? Stuff::Pigment : Stuff::Bone, 0.6f));
    }
}

// A band round the brow with feathers standing behind the ear.
void feathers(Work& w) {
    const auto head = on(Head, Head, 1, Stuff::Hide);
    std::vector<vec3> pts;
    for (int i = 0; i <= 24; ++i) {
        const float a = 2 * kPi * static_cast<float>(i) / 24;
        pts.push_back(kChin + vec3(std::sin(a) * 0.0712f, 0.142f - 0.010f * std::cos(a) * -1.0f - 0.004f, -0.016f + std::cos(a) * 0.0845f));
    }
    thong(w, pts, 0.0082f, on(Head, Head, 1, Stuff::Pigment), vec3(0.95f), 0.35f, {0, 1, 0});
    for (int i = 0; i < 4; ++i) {
        const float k = static_cast<float>(i);
        const vec3 root = kChin + vec3(-0.070f, 0.140f + 0.004f * k, -0.022f - 0.013f * k), tip = root + vec3(-0.040f - 0.016f * k, 0.130f - 0.022f * k, -0.060f - 0.028f * k);
        const vec3 lie = glm::normalize(vec3(-0.7f, 0.1f, 0.7f));
        strand(w, {root, glm::mix(root, tip, 0.35f) + vec3(-0.006f, 0.012f, 0), glm::mix(root, tip, 0.75f) + vec3(-0.004f, 0.012f, 0), tip}, 0.0130f, 0.12f, lie, i % 2 ? vec3(0.36f, 0.30f, 0.27f) : vec3(1.15f, 1.10f, 1.0f), vec3(0.13f, 0.10f, 0.10f), on(Head, Head, 1, Stuff::Plain, 0.5f));
        strand(w, {root, glm::mix(root, tip, 0.5f) + vec3(-0.008f, 0.014f, 0.001f), tip}, 0.0016f, 1, lie, vec3(0.9f, 0.85f, 0.75f), vec3(0.5f), on(Head, Head, 1, Stuff::Plain, 0));
    }
}

// --- hair -------------------------------------------------------------------------------------

// Hair near the skull goes with the head, what hangs lower rests on the back.
engine::Painter hairy(Stuff m = Stuff::Hair) {
    return [m](vec3 p, vec3, Paint& a) { bind(a, Head, Chest, 0.12f + 0.88f * step01(0.86f, 0.965f, p.y)), a.stuff = static_cast<int>(m), a.ink = 0.5f; };
}

// The scalp, down to a hairline.
void scalp(Work& w, float line, float lift, float sides = 0, float recede = 0.012f, float temple = 0) {
    Clay c;
    c.bone(Head).melt(0.03f);
    c.ball(kChin + vec3(0, 0.142f, -0.020f), {0.0700f, 0.0655f, 0.0850f});
    c.ball(kChin + vec3(0, 0.148f, 0.022f), {0.0570f, 0.0430f, 0.0400f});
    c.ball(kChin + vec3(0, 0.080f, -0.050f), {0.0560f, 0.0500f, 0.0500f});
    engine::cover(w.s, c, kChin + vec3(-0.10f, 0.0f, -0.13f), kChin + vec3(0.10f, 0.24f, 0.09f), w.close ? 0.0036f : w.tiny ? 0.0120f : 0.0082f,
        [=](vec3 p, float d) {
            const vec3 q = p - kChin;
            const float ahead = step01(0.005f, 0.042f, q.z), ax = std::abs(q.x);
            // the hairline: across the brow, down before the ear, round behind it to the nape
            const float brow = line + recede * step01(0.008f, 0.036f, ax) - temple * step01(0.022f, 0.056f, ax) - 0.33f * recede * step01(0.012f, 0.0f, ax), ear = 0.066f + sides, back = 0.034f + sides;
            const float edge = glm::mix(glm::mix(back, ear, step01(-0.045f, -0.012f, q.z)), brow, ahead) - q.y + 0.0016f * std::sin(q.x * 310);
            const float groove = 0.0005f * std::sin(std::atan2(q.x, 0.05f + std::abs(q.z + 0.02f)) * 46 + q.z * 40);
            return std::max(d - lift + groove, edge * 0.7f);
        },
        [](vec3, vec3, Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.color = vec3(0.66f), a.ink = 0.6f; });
}

vec3 onSkull(float around, float up, float lift = 0.004f) {      // around: 0 front, +-pi back; up: 0 ear level, pi/2 crown
    const vec3 r(0.0700f + lift, 0.0655f + lift, 0.0850f + lift);
    return kChin + vec3(0, 0.142f, -0.018f) + r * vec3(std::sin(around) * std::cos(up), std::sin(up), std::cos(around) * std::cos(up));
}

// The point of the scalp nearest to p, lifted off it.
vec3 over(vec3 p, float lift) {
    const vec3 c = kChin + vec3(0, 0.142f, -0.018f), r(0.0700f, 0.0655f, 0.0850f), d = (p - c) / r;
    return c + glm::normalize(d) * (r + lift);
}

void lockFrom(Work& w, vec3 root, vec3 flow, float length, float drop, float width, uint32_t h, float thick = 0.55f) {
    const vec3 n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f)), wave = (vec3(hash01(h), hash01(h + 1), hash01(h + 2)) - 0.5f) * 0.024f;
    const float tone = 0.74f + 0.5f * hash01(h + 3);
    strand(w, {root - n * 0.006f, root + flow * length * 0.30f + n * 0.007f, root + flow * length * 0.62f + n * 0.004f - vec3(0, drop * 0.35f, 0) + wave,
               root + flow * length * 0.85f - vec3(0, drop, 0) - wave * 0.6f}, width, thick, n, vec3(0.62f) * tone, vec3(1.18f) * tone, hairy());
}

// Hair combed from the hairline over the skull towards `to`, close to the head, falling free after that when `fall` > 0.
void swept(Work& w, int count, float line, vec3 to, float fall, uint32_t seed, float spread = 1) {
    if (!w.close) count = count * 9 / 20;
    for (int i = 0; i < count; ++i) {
        const auto h = static_cast<uint32_t>(i) * 43 + seed;
        const float a = (static_cast<float>(i) + hash01(h)) / static_cast<float>(count) * 2 * spread - spread, ax = std::abs(a), layer = hash01(h + 1);
        const float x = std::sin(a * 1.45f) * 0.066f, y = glm::mix(line - 0.004f + 0.012f * step01(0.15f, 0.6f, ax), 0.085f, step01(0.72f, 1.0f, ax)) + 0.030f * layer * (1 - ax);
        const vec3 root = over(kChin + vec3(x, y, glm::mix(0.050f, 0.004f, ax * ax) - 0.03f * layer * (1 - ax)), 0.005f), n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f));
        const float tone = 0.72f + 0.5f * hash01(h + 2), high = (fall > 0 ? 0.0085f : 0.0040f) + 0.005f * hash01(h + 3);
        std::vector<vec3> pts{root - n * 0.004f};
        for (int k = 1; k < 7; ++k) pts.push_back(over(glm::mix(root, to, static_cast<float>(k) / 7), high + 0.0007f * static_cast<float>(k)));
        pts.push_back(to + vec3(root.x * 0.35f, 0, 0) + n * 0.003f);
        if (fall > 0) pts.push_back(to + vec3(root.x * 0.7f + (hash01(h + 4) - 0.5f) * 0.04f, -fall * (0.6f + 0.6f * hash01(h + 5)), -0.028f - 0.02f * hash01(h + 6)));
        strand(w, pts, w.close ? 0.0095f : 0.0135f, 0.5f, n, vec3(0.66f) * tone, vec3(1.12f) * tone, hairy(), fall > 0 ? 0.25f : 0.5f);
    }
}

void braid(Work& w, const std::vector<vec3>& path, float width, float tone) {       // plaits: two beads across at every turn
    const int n = w.close ? 13 : 8;
    auto along = [&](float t) {
        const float k = t * static_cast<float>(path.size() - 1);
        const auto i = std::min(static_cast<size_t>(k), path.size() - 2);
        return glm::mix(path[i], path[i + 1], k - static_cast<float>(i));
    };
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n), u = std::min(1.0f, t + 1.5f / static_cast<float>(n)), s = i % 2 ? 1.0f : -1.0f, w0 = width * (1 - 0.35f * t);
        const vec3 a = along(t), b = along(u), out = glm::normalize(vec3(a.x * 1.2f, 0.05f, a.z + 0.02f)), side = glm::normalize(glm::cross(b - a, out));
        strand(w, {a + side * s * w0 * 0.75f, (a + b) * 0.5f + side * s * w0 * 0.30f + out * w0 * 0.45f, b - side * s * w0 * 0.55f}, w0, 0.8f, out, vec3(0.72f) * tone, vec3(1.08f) * tone, hairy(), 0.35f);
    }
    const vec3 end = along(1);
    bead(w, end, vec3(width * 0.9f, width * 0.9f, width * 0.9f), hairy(Stuff::Bone));
    strand(w, {end, end + vec3(0, -0.012f, 0.001f), end + vec3(0.001f, -0.030f, 0)}, width * 0.9f, 0.8f, {0, 0, 1}, vec3(0.7f) * tone, vec3(1.1f) * tone, hairy());
}

void mane(Work& w) {        // swept back from the brow, down between the shoulders
    scalp(w, 0.170f, 0.004f);
    swept(w, 90, 0.170f, kChin + vec3(0, 0.150f, -0.112f), 0.15f, 5000);
    for (int i = 0; i < (w.close ? 190 : 80); ++i) {
        const auto h = static_cast<uint32_t>(i) * 11 + 700;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.02f + 1.45f * std::pow(hash01(h + 1), 0.8f);
        if (std::abs(around) < 1.7f || up > 0.85f) continue;
        const vec3 root = onSkull(around, up), back(root.x * 5.0f, -0.10f - 0.5f * step01(0.8f, 2.4f, std::abs(around)), -1.0f);
        const float len = 0.10f + 0.075f * hash01(h + 2);
        lockFrom(w, root, glm::normalize(back), len, 0.055f + 0.09f * hash01(h + 4), w.close ? 0.0085f : 0.0135f, h + 5);
    }
    braid(w, {onSkull(1.45f, 0.10f, 0.006f), kChin + vec3(0.086f, 0.060f, 0.004f), kChin + vec3(0.090f, 0.000f, 0.020f), kChin + vec3(0.082f, -0.055f, 0.050f)}, 0.0078f, 0.95f);
}

void topknot(Work& w) {     // shaved at the sides, the rest bound high with a bone through it
    scalp(w, 0.170f, 0.0012f, 0.02f);
    swept(w, 70, 0.170f, kChin + vec3(0, 0.226f, -0.052f), 0, 5200, 0.62f);
    for (int i = 0; i < (w.close ? 50 : 24); ++i) {
        const auto h = static_cast<uint32_t>(i) * 13 + 900;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.86f + 0.45f * hash01(h + 1);
        const vec3 root = onSkull(around, up, 0.003f), knot = kChin + vec3(0, 0.226f, -0.052f);
        const float tone = 0.72f + 0.45f * hash01(h + 2);
        const vec3 n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f));
        strand(w, {root - n * 0.004f, over(glm::mix(root, knot, 0.35f), 0.006f), over(glm::mix(root, knot, 0.7f), 0.009f), knot}, w.close ? 0.0085f : 0.012f, 0.6f, n, vec3(0.70f) * tone, vec3(0.95f) * tone, hairy(), 0.4f);
    }
    const vec3 knot = kChin + vec3(0, 0.226f, -0.052f);
    bead(w, knot, {0.0165f, 0.012f, 0.0165f}, on(Head, Head, 1, Stuff::Hide));
    for (int i = 0; i < (w.close ? 46 : 24); ++i) {
        const auto h = static_cast<uint32_t>(i) * 17 + 1200;
        const float a = hash01(h) * 2 * kPi, r = hash01(h + 1);
        const vec3 out(std::cos(a) * r, 0.9f, std::sin(a) * r - 0.55f);
        const float tone = 0.75f + 0.5f * hash01(h + 2), len = 0.055f + 0.05f * hash01(h + 3);
        strand(w, {knot, knot + out * len * 0.5f + vec3(0, 0.006f, 0), knot + out * len + vec3(0, -0.022f, -0.028f), knot + out * len * 1.15f + vec3(0, -0.062f, -0.045f)}, 0.0085f, 0.6f, {0, 0.3f, 1}, vec3(0.7f) * tone, vec3(1.2f) * tone, hairy());
    }
    strand(w, {knot + vec3(-0.052f, -0.004f, 0.004f), knot, knot + vec3(0.056f, 0.012f, -0.002f)}, 0.0046f, 1, {0, 1, 0}, vec3(0.9f), vec3(1.1f), on(Head, Head, 1, Stuff::Bone), 0.7f);
}

void ropes(Work& w) {       // long matted ropes, some ringed with bone
    scalp(w, 0.170f, 0.004f);
    for (int i = 0; i < 46; ++i) {
        const auto h = static_cast<uint32_t>(i) * 19 + 1500;
        const float around = (static_cast<float>(i) / 45 * 2 - 1) * 2.95f, up = i % 3 == 0 ? 1.05f : i % 3 == 1 ? 0.62f : 0.16f;
        if (std::abs(around) < 1.05f && up < 0.9f) continue;
        const vec3 root = onSkull(around, up), out = glm::normalize(vec3(root.x, 0, root.z + 0.01f));
        const float len = 0.17f + 0.09f * hash01(h), tone = 0.76f + 0.4f * hash01(h + 1);
        vec3 swing(out.x * 0.035f, 0, std::min(out.z, 0.0f) * 0.045f - 0.03f);
        if (std::abs(around) < 1.4f) swing.z -= 0.075f, swing.x += root.x > 0 ? 0.028f : -0.028f;
        const vec3 a = root + swing * 0.6f + vec3(0, 0.010f, 0), b = root + swing * 1.2f - vec3(0, len * 0.48f, 0), c = root + swing * 1.35f - vec3(0, len, 0) + (vec3(hash01(h + 2), 0, hash01(h + 3)) - 0.5f) * 0.025f;
        strand(w, {root, a, b, c}, 0.0092f, 0.95f, out, vec3(0.62f) * tone, vec3(1.10f) * tone, hairy(), 0.62f, 6);
        if (i % 4 == 1) bead(w, glm::mix(b, c, 0.35f), {0.0105f, 0.0075f, 0.0105f}, hairy(i % 8 == 1 ? Stuff::Bone : Stuff::Pigment));
    }
}

// One half of the hair, combed from the parting down over the ear and gathered behind it.
void parted(Work& w, float s) {
    for (int i = 0; i < (w.close ? 46 : 22); ++i) {
        const auto h = static_cast<uint32_t>(i) * 23 + 1800;
        const float t = (static_cast<float>(i) + hash01(h)) / (w.close ? 46.0f : 22.0f), tone = 0.72f + 0.45f * hash01(h + 1);
        const vec3 part = onSkull(glm::mix(0.0f, kPi, t), glm::mix(0.72f, 1.5f, std::sin(t * kPi)) * (t > 0.6f ? 1.4f - 0.9f * t : 1.0f)) + vec3(s * 0.003f, 0.002f, 0), gather = kChin + vec3(s * 0.066f, 0.052f, -0.026f);
        std::vector<vec3> pts{part};
        for (int k = 1; k < 7; ++k) pts.push_back(over(glm::mix(part, gather, static_cast<float>(k) / 7), 0.0145f + 0.002f * hash01(h + 2)));
        pts.push_back(gather);
        strand(w, pts, w.close ? 0.0105f : 0.016f, 0.45f, glm::normalize(pts[3] - kChin - vec3(0, 0.12f, -0.02f)), vec3(0.70f) * tone, vec3(1.05f) * tone, hairy(), 0.6f);
    }
}

void braids(Work& w) {      // parted in the middle, two heavy plaits over the breast
    scalp(w, 0.164f, 0.004f, 0, 0.0f, 0.055f);
    for (float s : {-1.0f, 1.0f}) {
        parted(w, s);
        braid(w, {kChin + vec3(s * 0.066f, 0.050f, -0.024f), kChin + vec3(s * 0.070f, -0.010f, 0.000f), kChin + vec3(s * 0.068f, -0.060f, 0.044f), kChin + vec3(s * 0.064f, -0.095f, 0.060f), kChin + vec3(s * 0.066f, -0.140f, 0.066f)}, 0.0125f, 1.0f);
        bead(w, kChin + vec3(s * 0.067f, 0.044f, -0.022f), {0.0145f, 0.008f, 0.0145f}, on(Head, Head, 1, Stuff::Pigment));
    }
}

void loose(Work& w) {       // a wild fall of hair to the ribs, one side held by a comb of bone
    scalp(w, 0.164f, 0.004f, 0, 0.0f, 0.055f);
    for (float s : {-1.0f, 1.0f}) parted(w, s);
    for (int i = 0; i < (w.close ? 190 : 80); ++i) {
        const auto h = static_cast<uint32_t>(i) * 29 + 2100;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.02f + 1.45f * hash01(h + 1);
        if (std::abs(around) < 1.0f && up < 0.70f) continue;
        const vec3 root = onSkull(around, up);
        const float side = root.x > 0.004f ? 1.0f : -1.0f, ahead = step01(1.9f, 0.9f, std::abs(around));
        lockFrom(w, root, glm::normalize(vec3(side * (0.55f + 0.5f * ahead) + root.x * 5, -0.55f, -0.62f - 0.3f * ahead)), 0.085f + 0.03f * hash01(h + 2), 0.10f + 0.11f * hash01(h + 4), w.close ? 0.0092f : 0.0145f, h + 5);
    }
    for (int i = 0; i < 6; ++i) {
        const vec3 p = onSkull(1.25f + 0.07f * static_cast<float>(i), 0.62f, 0.010f);
        strand(w, {p + vec3(0.004f, 0.016f, 0), p, p + vec3(0.002f, -0.020f, -0.004f)}, 0.0028f, 1, {1, 0, 0}, vec3(1.05f), vec3(0.9f), on(Head, Head, 1, Stuff::Bone));
    }
}

void mop(Work& w) {
    scalp(w, 0.150f, 0.008f, 0, 0.0f, 0.045f);
    for (int i = 0; i < (w.close ? 230 : 56); ++i) {
        const auto h = static_cast<uint32_t>(i) * 31 + 2500;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.02f + 1.45f * hash01(h + 1);
        const bool fringe = std::abs(around) < 1.0f;
        if (fringe && up < 0.62f) continue;
        const vec3 root = onSkull(around, up), out = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f));
        lockFrom(w, root, glm::normalize(out * 0.7f + vec3(hash01(h + 2) - 0.5f, fringe ? 0.0f : -0.5f, hash01(h + 3) - 0.5f)), 0.045f + 0.035f * hash01(h + 4), 0.018f, w.close ? 0.0095f : 0.0145f, h + 5);
    }
}

void beard(Work& w, bool full) {
    const auto paint = [](vec3 p, vec3, Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.ink = 0.4f; (void)p; };
    auto at = [](float x, float y, float z) { return kChin + vec3(x, y, z); };
    auto jaw = [&](float t) {       // from ear to ear, under the chin
        const float a = (t - 0.5f) * 2, s = std::abs(a);
        return at(a * 0.0555f * (1.06f - 0.12f * s) + a * 0.004f, 0.006f + 0.072f * s * s, 0.0640f - 0.080f * s * s);
    };
    const int rows = full ? 4 : 3, cols = w.close ? 78 : 22;
    for (int r = 0; r < rows; ++r)
        for (int i = 0; i <= cols; ++i) {
            const auto h = static_cast<uint32_t>(r * 100 + i) * 37 + 3000;
            const float t = (static_cast<float>(i) + 0.6f * (hash01(h) - 0.5f)) / static_cast<float>(cols), s = std::abs(t - 0.5f) * 2, k = static_cast<float>(r) / static_cast<float>(rows - 1);
            vec3 root = jaw(std::clamp(t, 0.0f, 1.0f)) + vec3(0, glm::mix(-0.004f, 0.024f * (1 - 0.2f * s), k), glm::mix(-0.014f, 0.006f, k));
            if (k > 0.6f && s < 0.42f) root.y = std::min(root.y, kChin.y + 0.0245f);
            const float len = (full ? glm::mix(0.092f, 0.026f, s) : glm::mix(0.038f, 0.022f, s)) * (0.8f + 0.4f * hash01(h + 1)) * (1 - 0.35f * k), tone = 0.70f + 0.5f * hash01(h + 2);
            const vec3 out = glm::normalize(vec3(root.x * 1.3f, 0, root.z - kChin.z + 0.03f)), flow = glm::normalize(vec3(-root.x * (full ? 3.5f : 1.0f), -1, 0.12f));
            strand(w, {root - out * 0.004f, root + out * 0.007f + flow * len * 0.35f, root + out * 0.007f + flow * len * 0.72f + (vec3(hash01(h + 3), 0, hash01(h + 4)) - 0.5f) * 0.012f, root + out * 0.001f + flow * len},
                   w.close ? 0.0046f : 0.0110f, 0.6f, out, vec3(0.44f) * tone, vec3(1.18f) * tone, paint);
        }
    for (float s : {-1.0f, 1.0f})       // moustache
        for (int i = 0; i < (w.close ? 15 : 5); ++i) {
            const auto h = static_cast<uint32_t>(i) * 41 + 3700;
            const float t = static_cast<float>(i) / (w.close ? 14.0f : 4.0f), tone = 0.74f + 0.45f * hash01(h);
            const vec3 root = at(s * glm::mix(0.0015f, 0.0170f, t), 0.0565f - 0.003f * t, 0.0790f - 0.006f * t);
            strand(w, {root - vec3(0, 0, 0.004f), root + vec3(s * 0.008f, -0.006f, 0.0045f), at(s * (0.0265f + 0.004f * t), 0.0400f - 0.003f * t, 0.0735f), at(s * (full ? 0.0330f : 0.0360f), full ? 0.0080f : 0.0260f, 0.0600f)},
                   w.close ? 0.0036f : 0.0080f, 0.6f, {s * 0.3f, 0, 1}, vec3(0.66f) * tone, vec3(1.12f) * tone, paint);
        }
    if (full) braid(w, {at(0, -0.050f, 0.064f), at(0, -0.090f, 0.070f), at(0, -0.128f, 0.066f)}, 0.0098f, 1.0f);
}

void eyebrows(Work& w, float heavy) {
    const auto paint = [](vec3, vec3, Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.ink = 0; };
    for (float s : {-1.0f, 1.0f})
        for (int i = 0; i < 3; ++i) {      // three locks laid over each other, swept out to the temple
            const float k = static_cast<float>(i);
            std::vector<vec3> pts;
            for (int j = 0; j < 4; ++j) {
                const float t = 0.12f * k + (0.62f + 0.12f * k) * static_cast<float>(j) / 3;
                pts.push_back(kChin + vec3(s * glm::mix(0.0085f, 0.0530f, t), 0.1165f + 0.0055f * std::max(0.0f, 1.05f - heavy) * (1 - t) + 0.0130f * std::sin(t * 2.3f) * std::min(1.0f, 0.55f + 0.45f * heavy) + 0.0012f * k, glm::mix(0.0735f, 0.0440f, t * t) + 0.0006f * heavy));
            }
            const float tone = 0.8f + 0.15f * k;
            strand(w, pts, 0.0040f * heavy, 0.42f, {s * 0.35f, 0.25f, 1}, vec3(0.62f) * tone, vec3(0.95f) * tone, paint);
        }
}

void head(Work& w, const Features& f) {
    const Clay c = face(f);
    engine::cover(w.s, c, kChin + vec3(-0.095f, -0.025f, -0.12f), kChin + vec3(0.095f, 0.225f, 0.115f), w.close ? 0.00175f : w.tiny ? 0.0088f : 0.0060f, {}, [](vec3, vec3, Paint& p) { bind(p, Head, Head, 1), p.ink = 0.8f; });
    for (float s : {-1.0f, 1.0f}) bead(w, kChin + vec3(s * 0.0290f, 0.1005f, 0.0490f), vec3(0.0124f), on(Head, Head, 1, Stuff::Eye, 0));
    if (!f.young) eyebrows(w, f.brow);
    else eyebrows(w, 0.6f);
}

void flesh(Work& w, Build b) {
    const Clay c = body(b);
    const float cell = w.close ? 0.0046f : w.tiny ? 0.0145f : 0.0100f;
    engine::cover(w.s, c, {-0.40f, 0.04f, -0.16f}, {0.40f, 0.99f, 0.16f}, cell);
}

void sculpt(Work& w, Wear id) {
    switch (id) {
        case Wear::ManBody: flesh(w, Build::Man); break;
        case Wear::WomanBody: flesh(w, Build::Woman); break;
        case Wear::ChildBody: flesh(w, Build::Child); break;
        case Wear::FaceHawk: head(w, kHawk); break;
        case Wear::FaceBroad: head(w, kBroad); break;
        case Wear::FaceSharp: head(w, kSharp); break;
        case Wear::FaceSoft: head(w, kSoft); break;
        case Wear::FaceChild: head(w, kKid); break;
        case Wear::ManGarb: garbMan(w); break;
        case Wear::WomanGarb: garbWoman(w, false); break;
        case Wear::ChildGarb: garbWoman(w, true); break;
        case Wear::Cape: cape(w); break;
        case Wear::Mantle: mantle(w); break;
        case Wear::WolfHood: wolfHood(w); break;
        case Wear::Teeth: teeth(w); break;
        case Wear::Beads: beads(w); break;
        case Wear::Feathers: feathers(w); break;
        case Wear::Mane: mane(w); break;
        case Wear::Topknot: topknot(w); break;
        case Wear::Ropes: ropes(w); break;
        case Wear::Braids: braids(w); break;
        case Wear::Loose: loose(w); break;
        case Wear::Mop: mop(w); break;
        case Wear::BeardLong: beard(w, true); break;
        case Wear::BeardShort: beard(w, false); break;
        case Wear::Count: break;
    }
    // every face looks outwards, whichever way it was wound
    for (size_t i = 0; i + 2 < w.s.i.size(); i += 3) {
        const auto &a = w.s.v[w.s.i[i]], &b = w.s.v[w.s.i[i + 1]], &c = w.s.v[w.s.i[i + 2]];
        const vec3 n = vec3(a.normal[0], a.normal[1], a.normal[2]) + vec3(b.normal[0], b.normal[1], b.normal[2]) + vec3(c.normal[0], c.normal[1], c.normal[2]);
        if (glm::dot(glm::cross(b.pos - a.pos, c.pos - a.pos), n) < 0) std::swap(w.s.i[i + 1], w.s.i[i + 2]);
    }
}
}  // namespace

Rest restOf(Build b) {
    Rest r;
    const float x = b == Build::Man ? 0.158f : b == Build::Woman ? 0.124f : 0.112f;
    r.shoulder = {x, 0.856f, -0.006f};
    r.elbow = {x + 0.066f, 0.686f, -0.012f};
    r.palm = {x + 0.128f, 0.500f, 0.022f};
    r.hip = {0.064f, 0.490f, 0.0f};
    r.knee = {0.082f, 0.278f, 0.010f};
    r.ankle = {0.088f, 0.070f, -0.008f};
    return r;
}

mat4 boneFrame(vec3 from, vec3 y, vec3 front, float length) {
    y = glm::length(y) > 1e-5f ? glm::normalize(y) : vec3(0, 1, 0);
    vec3 z = front - y * glm::dot(front, y);
    if (glm::length(z) < 1e-3f) z = std::abs(y.z) < 0.9f ? vec3(0, 0, 1) - y * y.z : vec3(0, 1, 0) - y * y.y;
    z = glm::normalize(z);
    return mat4(vec4(glm::cross(y, z), 0), vec4(y * length, 0), vec4(z, 0), vec4(from, 1));
}

std::array<mat4, BoneCount> restFrames(Build b) {
    const Rest r = restOf(b);
    std::array<mat4, BoneCount> m;
    const mat4 one(1);
    m[Pelvis] = m[Chest] = glm::translate(one, r.hips);
    m[Neck] = glm::translate(one, r.neck - vec3(0, 0.03f, 0));
    m[Head] = glm::translate(one, r.skull);
    m[Apron] = glm::translate(one, vec3(0, 0.545f, 0.09f));
    m[CapeTop] = glm::translate(one, vec3(0, 0.87f, -0.06f));
    m[CapeTail] = glm::translate(one, vec3(0, 0.58f, -0.13f));
    const vec3 front(0, 0, 1);
    for (int side = 0; side < 2; ++side) {
        const vec3 k(side ? 1 : -1, 1, 1);
        const vec3 S = r.shoulder * k, E = r.elbow * k, P = r.palm * k, H = r.hip * k, K = r.knee * k, A = r.ankle * k;
        m[static_cast<size_t>(ArmR + side)] = boneFrame(S, E - S, front, glm::distance(S, E));
        m[static_cast<size_t>(ForeR + side)] = boneFrame(E, P - E, front, glm::distance(E, P));
        m[static_cast<size_t>(HandR + side)] = boneFrame(P, P - E, front);
        m[static_cast<size_t>(ThighR + side)] = boneFrame(H, K - H, front, glm::distance(H, K));
        m[static_cast<size_t>(ShinR + side)] = boneFrame(K, A - K, front, glm::distance(K, A));
        m[static_cast<size_t>(FootR + side)] = glm::translate(one, A);
    }
    return m;
}

Figures sculptFigures(bool portraits) {
    constexpr size_t N = static_cast<size_t>(Wear::Count);
    std::vector<Work> parts(N * (portraits ? Figures::kLevels : Figures::kLevels - 1));
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t i; (i = next++) < parts.size();) {
            parts[i].tiny = i < N, parts[i].close = i >= N * 2;
            sculpt(parts[i], static_cast<Wear>(i % N));
        }
    };
    std::vector<std::thread> hands;
    for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); ++i) hands.emplace_back(work);
    work();
    for (auto& t : hands) t.join();

    Figures f;
    for (size_t i = 0; i < parts.size(); ++i) {
        const Skin& s = parts[i].s;
        f.levels[i / N].range[i % N] = {static_cast<uint32_t>(f.indices.size()), static_cast<uint32_t>(s.i.size())};
        const auto base = static_cast<uint32_t>(f.vertices.size());
        f.vertices.insert(f.vertices.end(), s.v.begin(), s.v.end());
        for (uint32_t k : s.i) f.indices.push_back(base + k);
    }
    if (!portraits) f.levels[2] = f.levels[1];
    for (int b = 0; b < static_cast<int>(Build::Count); ++b) {
        const auto rest = restFrames(static_cast<Build>(b));
        for (size_t k = 0; k < rest.size(); ++k) f.unrest[b][k] = glm::inverse(rest[k]);
    }
    return f;
}

}  // namespace game
