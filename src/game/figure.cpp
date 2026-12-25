#include "game/figure.h"
#include "game/fuzz.h"
#include "engine/hands.h"
#include "game/workshop.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace game {
using engine::Clay, engine::Skin, engine::Paint, engine::Lock, engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>();
struct Shapeliness {            // what makes one body unlike another
    float muscle, chest, waist, hips, limb, neck, bust;
};
Shapeliness of(Build b) {
    if (b == Build::Man) return {1.0f, 1.06f, 0.97f, 1.0f, 1.10f, 1.12f, 0.0f};
    if (b == Build::Woman) return {0.45f, 0.82f, 0.78f, 1.04f, 0.86f, 0.72f, 1.0f};
    return {0.0f, 0.78f, 0.94f, 0.88f, 0.86f, 0.68f, 0.0f};
}

// --- flesh -----------------------------------------------------------------------------------

// The trunk is not a pillar: the ribs lean back over the loins, the seat sits behind them, and the neck comes forward out of the shoulders.
Clay body(Build build, bool arms = true) {
    const Shapeliness s = of(build);
    const Rest r = restOf(build);
    const float m = s.muscle, L = s.limb, X = r.shoulder.x;
    const vec3 plain(1), flush(1.05f, 0.90f, 0.86f), pale(1.06f, 1.05f, 1.02f);
    Clay c;
    c.pairedFrom(kPaired);

    // trunk
    c.bone(Chest).melt(0.050f).color(plain);
    c.ball({0, 0.750f, -0.010f}, {0.112f * s.chest, 0.122f, 0.076f * s.chest}, {-0.14f, 0, 0});
    c.ball({0, 0.838f, -0.016f}, {0.130f * s.chest, 0.046f, 0.056f * s.chest});
    c.ball({0, 0.640f, 0.002f}, {0.086f * s.waist, 0.085f, 0.058f * s.waist});
    c.bone(Pelvis).ball({0, 0.565f, 0.004f}, {0.086f * s.waist, 0.060f, 0.061f * s.waist});
    c.ball({0, 0.505f, -0.006f}, {0.100f * s.hips, 0.058f, 0.071f * s.hips});

    c.bone(Chest);
    if (m > 0) c.both([&] {
        c.melt(0.028f).ball({0.092f * s.chest, 0.758f, -0.034f}, {0.034f + 0.009f * m, 0.096f, 0.040f}, {0, 0, 0.24f});            // the wings of the back
        c.melt(0.024f).limb({0.020f, 0.940f, -0.028f}, {X - 0.026f, 0.880f, -0.020f}, 0.026f + 0.009f * m, 0.020f + 0.009f * m);    // from the neck to the shoulder
        c.melt(0.018f).ball({0.058f, 0.808f, -0.074f}, {0.044f, 0.054f, 0.018f}, {0, 0.3f, 0.2f});                                 // shoulder blade
        c.melt(0.016f).ball({0.027f, 0.665f, -0.054f}, {0.018f, 0.095f, 0.018f});
        c.melt(0.009f).limb({0.012f, 0.870f, 0.042f}, {X - 0.018f, 0.884f, 0.010f}, 0.0088f, 0.0105f);                             // collar bone
    });
    if (s.bust > 0) c.both([&] { c.melt(0.024f).ball({0.041f, 0.772f, 0.052f}, {0.037f, 0.038f, 0.034f}, {0.15f, 0.2f, 0}); });
    if (build == Build::Man) c.both([&] {
        c.color(pale).melt(0.012f);                                                                                                // chest: a fan of cords gathered at the armpit
        c.limb({0.021f, 0.776f, 0.0560f}, {X - 0.034f, 0.834f, 0.024f}, 0.0225f, 0.0150f);
        c.limb({0.018f, 0.804f, 0.0565f}, {X - 0.030f, 0.846f, 0.024f}, 0.0225f, 0.0155f);
        c.limb({0.020f, 0.834f, 0.0465f}, {X - 0.028f, 0.860f, 0.020f}, 0.0195f, 0.0145f);
        c.ball({0.062f, 0.794f, 0.0530f}, {0.040f, 0.026f, 0.0215f}, {0.10f, 0.35f, 0.30f});
        for (int i = 0; i < 3; ++i) {                                                                                             // the belly: broad plates, flatter the lower they lie
            const float t = static_cast<float>(i);
            c.melt(0.0085f).ball({0.0225f, 0.714f - 0.041f * t, 0.0560f - 0.0010f * t}, {0.0235f, 0.0230f, 0.0150f - 0.0010f * t}, {0, 0.22f, 0});
        }
        c.ball({0.0200f, 0.585f, 0.0540f}, {0.021f, 0.034f, 0.0130f});
        for (int i = 0; i < 4; ++i) {                                                                                             // the saw of the ribs
            const float t = static_cast<float>(i);
            c.melt(0.0065f).limb({0.106f - 0.005f * t, 0.752f - 0.025f * t, 0.018f}, {0.068f - 0.002f * t, 0.732f - 0.026f * t, 0.050f}, 0.0115f, 0.0065f);
        }
        c.melt(0.016f).ball({0.069f, 0.600f, 0.018f}, {0.021f, 0.056f, 0.036f}, {0, 0, 0.12f});
        c.bone(Pelvis).melt(0.012f).limb({0.090f, 0.545f, 0.018f}, {0.030f, 0.492f, 0.058f}, 0.012f, 0.006f);
        c.bone(Chest);
    });
    c.color(plain).bone(Pelvis).both([&] { c.melt(0.022f).ball({0.046f * s.hips, 0.496f, -0.055f}, {0.049f * s.hips, 0.050f, 0.043f * s.hips}); });
    c.bone(Chest).melt(0.018f);
    if (m > 0) c.cutLimb({0, 0.850f, -0.102f}, {0, 0.560f, -0.079f}, 0.012f, 0.011f);
    if (build == Build::Man) {
        c.melt(0.006f).cutLimb({0, 0.842f, 0.086f}, {0, 0.765f, 0.093f}, 0.010f, 0.010f);
        c.cutLimb({0, 0.735f, 0.082f}, {0, 0.620f, 0.080f}, 0.0060f, 0.0060f);
        c.cutBall({0, 0.606f, 0.0745f}, {0.0055f, 0.0075f, 0.010f});
    }
    c.cutBall({0, 0.883f, 0.050f}, {0.013f, 0.013f, 0.013f});

    // neck
    c.bone(Neck).melt(0.026f).limb({0, 0.865f, -0.022f}, {0, 0.970f, 0.002f}, 0.053f * glm::mix(0.6f, 1.0f, s.neck), 0.047f * glm::mix(0.72f, 1.0f, s.neck));
    if (build == Build::Man) {
        c.both([&] { c.melt(0.009f).limb({0.013f, 0.882f, 0.040f}, {0.046f, 0.966f, -0.004f}, 0.0100f, 0.0130f); });
        c.melt(0.008f).ball({0, 0.922f, 0.042f}, {0.010f, 0.013f, 0.010f});
    }

    // arms
    const vec3 S = r.shoulder, E = r.elbow, P = r.palm, along = glm::normalize(P - E);
    const HandRest hr = handOf(build);
    const float H = hr.size;
    const vec3 wrist = P - along * 0.044f * H, ua = E - S, out = glm::normalize(vec3(1, 0.35f, 0)), front(0, 0, 1);
    if (arms) c.both([&] {
        c.bone(ArmL).melt(0.024f).ball(S + vec3(0.006f, -0.012f, 0), vec3(0.041f, 0.056f, 0.041f) * (L * glm::mix(0.88f, 1.04f, m)), {0, 0, 0.36f});
        if (m > 0.8f) {                                                        // three heads of the shoulder
            c.melt(0.0060f).ball(S + vec3(0.013f, -0.018f, 0.032f), {0.021f, 0.060f, 0.022f}, {-0.16f, 0, 0.40f});
            c.ball(S + vec3(0.039f, -0.013f, 0.001f), {0.022f, 0.064f, 0.024f}, {0, 0, 0.30f});
            c.ball(S + vec3(0.013f, -0.018f, -0.032f), {0.021f, 0.058f, 0.021f}, {0.16f, 0, 0.40f});
        }
        c.melt(0.018f).limb(S + ua * 0.05f, E, 0.033f * L, 0.0255f * L);
        if (m > 0) {
            c.color(pale).melt(0.0065f).ball(S + ua * 0.62f + front * 0.020f * L, {0.020f * L + 0.007f * m, 0.054f, 0.020f * L + 0.009f * m}, {0, 0, 0.36f});
            c.color(plain).ball(S + ua * 0.52f - front * 0.019f * L + out * 0.009f, {0.022f * L + 0.007f * m, 0.064f, 0.018f * L + 0.009f * m}, {0, 0, 0.36f});
        }
        c.color(flush).bone(ForeL).melt(0.012f).ball(E - front * 0.019f * L, vec3(0.014f, 0.015f, 0.013f) * L);
        c.color(plain).melt(0.016f).limb(E, wrist, 0.0275f * L, 0.0190f * L * glm::mix(1.0f, H, 0.4f));
        if (m > 0) {                                                            // thick below the elbow, thin at the wrist
            c.melt(0.0075f).limb(E + out * 0.013f - ua * 0.12f + front * 0.010f, glm::mix(E, wrist, 0.48f) + out * 0.006f + front * 0.008f, 0.012f + 0.010f * m, 0.009f);
            c.limb(E - out * 0.011f + front * 0.006f + along * 0.02f, glm::mix(E, wrist, 0.56f) - out * 0.006f, 0.013f + 0.009f * m, 0.008f);
            c.limb(E - front * 0.010f + out * 0.008f + along * 0.02f, glm::mix(E, wrist, 0.62f) - front * 0.006f, 0.011f + 0.008f * m, 0.007f);
        }
        // the hand as it hangs when nobody thinks of it; the animator closes and opens it
        auto at = [&](float d, float md, float z) { return P + (hr.along * d + hr.inward * md + hr.across * z) * H; };
        const auto turned = [](float a) { return vec2(std::cos(a), std::sin(a)); };         // along, inward
        for (int i = 0; i < 4; ++i) {
            const float k = static_cast<float>(i), z = 0.0225f - 0.0148f * k, shorter = i == 3 ? 0.78f : i == 1 ? 1.08f : i == 2 ? 1.02f : 0.96f;
            const float back = i == 3 ? -0.0045f : i == 0 ? -0.0015f : 0.0f;                // the row of the knuckles is an arch
            const vec2 one = turned(kKnuckleBend) * (0.0250f * shorter), two = turned(kKnuckleBend + 0.60f) * (0.0190f * shorter), three = turned(kKnuckleBend + 1.02f) * (0.0150f * shorter);
            vec2 p(0.003f + back, -0.0205f);
            c.bone(HandL).color(plain).melt(0.009f).limb(at(-0.046f, -0.004f, z * 0.55f), at(p.x - 0.004f, p.y + 0.003f, z), 0.0128f * H, 0.0098f * H);
            c.color(flush).melt(0.004f).ball(at(p.x, p.y - 0.0010f, z), vec3(0.0086f, 0.0086f, 0.0078f) * H);
            c.bone(KnuckleL).color(plain).melt(0.0028f).limb(at(p.x, p.y, z), at(p.x + one.x, p.y + one.y, z * 0.96f), 0.0079f * H, 0.0070f * H);
            p += one;
            c.bone(FingerL).color(flush).ball(at(p.x, p.y - 0.0004f, z * 0.96f), vec3(0.0073f) * H);
            c.color(plain).limb(at(p.x, p.y, z * 0.96f), at(p.x + two.x, p.y + two.y, z * 0.92f), 0.0069f * H, 0.0062f * H);
            p += two;
            c.color(flush).limb(at(p.x, p.y, z * 0.92f), at(p.x + three.x, p.y + three.y, z * 0.90f), 0.0062f * H, 0.0050f * H);
        }
        c.bone(HandL).color(plain).melt(0.010f).limb(at(-0.040f, 0.003f, 0.013f), at(-0.020f, 0.010f, 0.027f), 0.0135f * H, 0.0102f * H);      // ball of the thumb
        c.melt(0.008f).ball(at(-0.024f, 0.004f, -0.012f), vec3(0.0130f, 0.0200f, 0.0130f) * H);
        c.bone(ThumbL).melt(0.0035f).limb(at(-0.018f, 0.011f, 0.029f), at(0.004f, 0.016f, 0.036f), 0.0090f * H, 0.0076f * H);
        c.color(flush).limb(at(0.004f, 0.016f, 0.036f), at(0.021f, 0.017f, 0.033f), 0.0076f * H, 0.0056f * H);
        c.color(plain);
    });

    // legs
    const vec3 T = r.hip, K = r.knee, A = r.ankle, th = K - T, sh = A - K;
    c.both([&] {
        c.bone(ThighL).color(plain).melt(0.030f).limb(T + vec3(0.002f, -0.012f, 0), K, 0.060f * glm::mix(0.86f, 1.0f, m) * (s.hips + L) * 0.5f, 0.0350f * L);
        if (m > 0) {
            c.melt(0.007f).ball(T + th * 0.50f + vec3(0.024f * L, 0, 0.012f), {0.026f, 0.078f, 0.031f}, {0, 0, 0.08f});
            c.ball(T + th * 0.46f + vec3(-0.002f, 0, 0.032f), {0.024f, 0.082f, 0.020f + 0.008f * m});
            c.melt(0.006f).ball(T + th * 0.80f + vec3(-0.020f, 0, 0.017f), {0.019f * L, 0.034f, 0.019f});
            c.ball(T + th * 0.80f + vec3(0.019f, 0, 0.017f), {0.016f * L, 0.028f, 0.017f});
            c.melt(0.016f).ball(T + th * 0.52f + vec3(0.002f, 0, -0.032f), {0.034f, 0.080f, 0.022f + 0.008f * m});
        }
        c.bone(ShinL).color(flush).melt(0.009f).ball(K + vec3(0, 0.002f, 0.024f * L), vec3(0.018f, 0.021f, 0.013f) * L);
        c.color(plain).melt(0.018f).limb(K, A, 0.0315f * L, 0.0200f * L);
        if (m > 0) {
            c.melt(0.010f).ball(K + sh * 0.29f + vec3(-0.012f, 0, -0.022f), {0.022f * L, 0.052f, 0.023f + 0.003f * m});
            c.ball(K + sh * 0.26f + vec3(0.015f, 0, -0.019f), {0.020f * L, 0.047f, 0.021f + 0.003f * m});
        }
    });
    return c;
}

// --- faces -----------------------------------------------------------------------------------

struct Features {
    float brow, jaw, cheek, noseLong, noseWide, noseHook, lips, chin, wide, full /* how much flesh is on the bones */, open /* the eyes */, slant, age /* 0 a child, 1 grown, 2.5 old */;
    bool man = false;
    bool young() const { return age < 0.5f; }
};

// Faces are carved for people who look at them from a hilltop away: large eyes, brows one can read, a nose and a jaw with planes to catch the light.
const vec3 kEye = restOf(Build::Man).eye - kChin;       // the left one
constexpr float kEyeball = 0.0152f, kMouth = 0.0268f, kSmallMouth = 0.78f;    // how large the eye is, half the width of the mouth, and how much smaller that of a child is: see person.frag

// The slit between the lids, seen from the front: less than 0 inside. q is measured from the middle of the eye, outwards and up.
struct Lids { float slit, above; };
Lids lids(vec2 q, const Features& f) {
    const float wide = q.x > 0 ? 0.0176f : 0.0166f, u = q.x / wide, y = q.y - f.slant * 0.11f * q.x, k = std::max(1 - u * u, 0.0f);
    const float upper = 0.0076f * f.open * std::pow(k, 0.60f) * (1 - 0.18f * u), lower = -0.0056f * std::pow(k, 0.86f) * (1 + 0.24f * u);
    return {std::abs(u) < 1 ? std::max(y - upper, lower - y) : std::max(glm::length(vec2(std::abs(q.x) - wide, y)), 0.0002f), y - upper};
}

Clay face(const Features& f) {
    const vec3 plain(1), warm(1.08f, 0.88f, 0.82f), dark(0.46f, 0.36f, 0.34f), shade(0.95f, 0.91f, 0.90f);
    const float w = f.wide, old = std::max(f.age - 1, 0.0f), J = 1 + (f.jaw - 1) * 0.55f, corner = w * (1 + (f.jaw - 1) * 0.42f);        // how thick the jaw is, and how far apart its corners are
    Clay c;
    auto at = [](float x, float y, float z) { return kChin + vec3(x, y, z); };
    // the skull, and the middle of the face hanging from it
    c.bone(Head).color(plain).melt(0.030f);
    c.ball(at(0, 0.142f, -0.020f), {0.0700f, 0.0655f, 0.0850f});
    c.ball(at(0, 0.150f, 0.020f), {0.0565f, 0.0440f, 0.0425f});
    c.ball(at(0, 0.080f, 0.006f), {0.0495f * w, 0.0660f, 0.0575f});
    c.melt(0.026f).ball(at(0, 0.0490f, 0.0375f), {0.0345f, 0.0280f, 0.0290f});
    c.melt(0.024f).limb(at(0, 0.0250f, 0.0260f), at(0, 0.0340f, -0.0260f), 0.0235f, 0.0330f);                                 // the floor of the mouth, running back into the throat
    c.both([&] {
        c.melt(0.026f).limb(at(0.0440f * corner, 0.0440f, -0.0060f), at(0.0170f * f.chin, 0.0130f, 0.0440f), 0.0110f * J, 0.0100f * J);        // jaw
        c.limb(at(0.0445f * corner, 0.0440f, -0.0070f), at(0.0530f * w, 0.0880f, -0.0120f), 0.0118f * J, 0.0110f);
        c.melt(0.017f).limb(at(0.0350f * w, 0.0795f, 0.0480f), at(0.0580f * w, 0.0875f, 0.0100f), 0.0104f * f.cheek, 0.0080f * f.cheek);      // cheekbone
        if (f.young()) c.melt(0.026f).ball(at(0.0330f * w, 0.0580f, 0.0370f), {0.0225f, 0.0215f, 0.0215f});                                     // cheek
        else c.melt(0.026f).ball(at(0.0340f * w, 0.0580f, 0.0320f), vec3(0.0180f, 0.0250f, 0.0190f) * f.full);
        c.melt(0.014f).limb(at(0.0090f, 0.1165f, 0.0590f), at(0.0350f, 0.1240f, 0.0520f), 0.0070f * f.brow, 0.0078f * f.brow);                 // brow
        c.limb(at(0.0350f, 0.1240f, 0.0510f), at(0.0560f, 0.1140f, 0.0300f), 0.0076f * f.brow, 0.0060f * f.brow);
        c.melt(0.020f).cutBall(at(0.0780f, 0.1300f, 0.0300f), {0.0130f, 0.0220f, 0.0230f});                                                     // temple
        if (old > 0) c.melt(0.014f).cutBall(at(0.0540f * w, 0.0540f, 0.0480f), vec3(0.0100f, 0.0200f, 0.0140f) * (0.7f + 0.3f * old), {0, 0.6f, 0.35f});       // cheeks fall in
    });
    c.melt(0.013f).color(plain).ball(at(0, 0.0120f, 0.0530f), vec3(0.0185f, 0.0130f, 0.0135f) * f.chin);
    c.color(shade).both([&] { c.melt(0.012f).cutBall(at(0.0300f, 0.1025f, 0.0730f), {0.0205f, 0.0128f, 0.0135f}, {0, 0.24f, -0.08f}); });      // sockets

    // mouth: an upper lip with its bow, a fuller lower one, and the line between them. person.frag gives them their colour: here it would run
    const float M = f.young() ? kSmallMouth : 1.0f;
    c.color(plain).both([&] {
        c.melt(0.0048f).limb(at(M * 0.0040f, 0.0452f, 0.0706f), at(M * 0.0150f, 0.0436f, 0.0672f), 0.0034f * f.lips, 0.0026f * f.lips);
        c.limb(at(M * 0.0150f, 0.0436f, 0.0672f), at(M * kMouth, 0.0418f, 0.0585f), 0.0026f * f.lips, 0.0010f);
        c.melt(0.0056f).limb(at(0.0000f, 0.0354f, 0.0692f), at(M * 0.0130f, 0.0366f, 0.0660f), 0.0046f * f.lips, 0.0038f * f.lips);
        c.limb(at(M * 0.0130f, 0.0366f, 0.0660f), at(M * kMouth - 0.002f, 0.0408f, 0.0590f), 0.0036f * f.lips, 0.0012f);
    });
    c.melt(0.0024f).both([&] {
        c.cutLimb(at(0, 0.0404f, 0.0755f), at(M * 0.0145f, 0.0401f, 0.0708f), 0.0015f, 0.0015f);
        c.cutLimb(at(M * 0.0145f, 0.0401f, 0.0708f), at(M * kMouth + 0.0012f, 0.0418f - 0.0014f * old + (f.young() ? 0.0004f : 0.0f), 0.0592f), 0.0015f, 0.0015f);
    });
    c.color(shade).both([&] {
        const float fold = f.young() ? 0.0f : (f.man ? 0.0007f : 0.0003f) + 0.0011f * old;
        if (fold > 0) c.melt(0.010f).cutLimb(at(0.0185f, 0.0630f, 0.0700f), at(0.0315f, 0.0410f, 0.0600f), fold, fold);                          // from the nose down past the mouth
        c.melt(0.005f).cutLimb(at(0.0028f, 0.0520f, 0.0775f), at(0.0030f, 0.0570f, 0.0765f), 0.0007f, 0.0007f);
        if (old > 0.8f) c.melt(0.007f).cutLimb(at(0.0275f, 0.0370f, 0.0620f), at(0.0270f, 0.0240f, 0.0560f), 0.0014f, 0.0008f);
    });
    c.melt(0.010f).cutBall(at(0, 0.0245f, 0.0760f), {0.0150f, 0.0040f, 0.0050f});

    // nose
    const float nz = 0.0805f + 0.0135f * f.noseLong, W = f.noseWide, bz = 0.0690f + 0.0050f * f.noseHook + 0.0065f * f.noseLong;
    c.color(plain).melt(0.0110f).limb(at(0, 0.1170f, 0.0580f), at(0, 0.0880f, bz - 0.0028f), 0.0058f, 0.0066f * W);
    c.limb(at(0, 0.0960f, bz - 0.0115f), at(0, 0.0680f, nz - 0.0150f), 0.0066f, 0.0088f * W);             // what a hooked nose stands on
    c.melt(0.0080f).limb(at(0, 0.0935f, bz - 0.0022f), at(0, 0.0705f, nz), 0.0060f * W, 0.0078f * W);
    c.color(warm).melt(0.0060f).ball(at(0, 0.0705f, nz), vec3(0.0076f * W));
    c.melt(0.0050f).limb(at(0, 0.0670f, nz - 0.0045f), at(0, 0.0595f, 0.0680f), 0.0040f, 0.0046f);
    c.both([&] {
        c.color(warm).melt(0.0085f).ball(at(0.0108f * W, 0.0655f, nz - 0.0135f), {0.0052f, 0.0058f, 0.0090f}, {0, 0.25f, 0});
        c.color(dark).melt(0.0020f).cutBall(at(0.0066f * W, 0.0588f, nz - 0.0085f), {0.0036f, 0.0030f, 0.0056f}, {0, 0.25f, 0});
    });
    // lids over the balls of the eyes; the slit is cut in head()
    c.color(vec3(0.96f, 0.88f, 0.85f)).both([&] {
        c.melt(0.0070f).ball(kChin + kEye, vec3(kEyeball + 0.0024f));
        if (old > 0.5f) c.color(shade).melt(0.006f).cutLimb(at(0.0170f, 0.0845f, 0.0665f), at(0.0400f, 0.0840f, 0.0575f), 0.0019f, 0.0019f);
        c.color(vec3(0.96f, 0.88f, 0.85f));
    });
    if (old > 0.5f) c.color(shade).both([&] {     // what the years wrote: frown, furrows, and the feet of the crow
        c.melt(0.009f).cutLimb(at(0.0044f, 0.1170f, 0.0700f), at(0.0056f, 0.1290f, 0.0675f), 0.0004f, 0.0002f);
        for (const float y : {0.1435f, 0.1530f}) c.melt(0.007f).cutLimb(at(0.0075f, y, 0.0650f), at(0.0360f, y + 0.0020f, 0.0525f), 0.0004f, 0.0002f);
        for (const float k : {-1.0f, 0.0f, 1.0f}) c.melt(0.004f).cutLimb(at(0.0465f, 0.0990f + 0.0022f * k, 0.0470f), at(0.0560f, 0.0985f + 0.0072f * k, 0.0350f), 0.0008f, 0.0004f);
    });

    // ears
    c.both([&] {
        const float E = 1 + 0.12f * old;
        c.color(warm).melt(0.0050f).ball(at(0.0690f, 0.0930f, -0.0170f), vec3(0.0060f, 0.0200f, 0.0128f) * E, {0.15f, -0.40f, -0.16f});
        c.color(dark).melt(0.0035f).cutBall(at(0.0752f, 0.0955f, -0.0125f), {0.0055f, 0.0125f, 0.0075f}, {0.15f, -0.35f, -0.12f});
        c.color(warm).melt(0.0030f).ball(at(0.0690f, 0.0930f, -0.0085f), {0.0030f, 0.0045f, 0.0032f});
    });
    return c;
}

//                    brow   jaw    cheek  long   wide   hook   lips   chin   wide   full   open   slant  age
const Features kHawk{ 1.42f, 1.34f, 1.36f, 1.05f, 1.16f, 1.15f, 0.96f, 1.30f, 1.05f, 0.94f, 0.82f,  0.7f, 1.25f, true};      // the same jaw as the next one: beards fit both
const Features kBroad{1.48f, 1.38f, 1.22f, 0.45f, 1.50f, 0.3f,  1.14f, 1.36f, 1.06f, 1.04f, 0.84f,  0.3f, 1.15f, true};
const Features kSharp{0.70f, 0.90f, 1.26f, 0.28f, 0.92f, 0.3f,  1.12f, 0.92f, 0.96f, 1.02f, 1.12f,  1.3f, 0.95f};
const Features kSoft{ 0.64f, 0.92f, 1.06f, 0.05f, 1.06f, 0.0f,  1.30f, 0.94f, 1.00f, 1.20f, 1.16f,  0.7f, 0.90f};
const Features kKid{  0.40f, 0.66f, 0.66f, -0.75f, 0.88f, -0.9f, 0.86f, 0.70f, 1.00f, 1.22f, 1.20f, 0.5f, 0.0f};
const Features kSage{ 1.46f, 1.30f, 1.36f, 1.25f, 1.26f, 1.2f,  0.76f, 1.30f, 1.04f, 0.80f, 0.72f, -0.5f, 2.6f, true};
const Features kCrone{0.92f, 0.94f, 1.30f, 0.80f, 1.14f, 1.0f,  0.82f, 1.06f, 0.96f, 0.82f, 0.84f, -0.3f, 2.6f};

// --- clothes -----------------------------------------------------------------------------------


// Tall ones, bound up the shin, with fur inside; or a piece of hide tied round the foot.
void boots(Work& w, Build build, bool tall) {
    const Rest r = restOf(build);
    const float L = of(build).limb, top = r.ankle.y + (!tall ? 0.026f : build == Build::Child ? 0.085f : 0.125f);
    Clay c;
    c.pairedFrom(kPaired);
    const vec3 A = r.ankle;
    c.both([&] {
        const float x = A.x;
        c.bone(ShinL).melt(0.02f).limb(A + vec3(0, 0.005f, 0), glm::mix(A, r.knee, 0.72f), 0.031f * L, 0.042f * L);
        c.bone(FootL).melt(0.024f).ball({x, 0.030f, A.z - 0.020f}, vec3(0.030f, 0.030f, 0.034f));
        c.limb({x, 0.050f, A.z + 0.004f}, {x + 0.009f, 0.028f, A.z + 0.074f}, 0.033f, 0.023f);
        c.ball({x + 0.011f, 0.022f, A.z + 0.082f}, {0.032f, 0.020f, 0.034f});
    });
    const float cell = w.cell();
    engine::cover(w.s, c, {-0.16f, -0.02f, -0.10f}, {0.16f, top + 0.03f, 0.15f}, cell,
        [&](vec3 p, float d) {
            const float wrap = 0.0016f * std::sin((p.y + std::abs(p.x) * 0.3f) * 210.0f);
            return std::max({d + wrap, p.y - top - 0.008f * grit(p, 120), 0.002f - p.y});
        },
        [&](vec3 p, vec3, Paint& a) { a.stuff = static_cast<int>(Stuff::Hide), a.color = vec3(0.62f, 0.52f, 0.46f) * (p.y < 0.012f ? 0.55f : 1.0f); });
    if (!tall) {        // gathered round the ankle
        for (float side : {-1.0f, 1.0f})
            for (const float y : {0.006f, 0.014f}) {
                std::vector<vec3> pts;
                for (int i = 0; i <= 12; ++i) {
                    const float a = 2 * kPi * static_cast<float>(i) / 12;
                    pts.push_back(vec3(A.x * side, A.y + y + 0.006f * std::sin(a), A.z - 0.004f) + vec3(std::cos(a), 0, std::sin(a)) * 0.0345f * L);
                }
                thong(w, pts, 0.0034f, on(side > 0 ? ShinL : ShinR, side > 0 ? FootL : FootR, 0.7f, Stuff::Hide), vec3(0.34f, 0.26f, 0.22f), 0.8f);
            }
        return;
    }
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
}

void inside(vec3 p, vec3 n, Paint& a) { if (p.x * n.x + p.z * n.z < 0) a.ink = 0, a.color *= 0.5f; }     // the lining casts no outline

// The side of the chest stays with the chest when the arm is raised; only what lies beyond the armpit goes with it.
float armpit(float y, const Rest& r, float limb) { return glm::mix(r.shoulder.x, r.elbow.x, std::clamp((r.shoulder.y - y) / (r.shoulder.y - r.elbow.y), 0.0f, 1.0f)) - 0.040f * limb; }
void ribs(vec3 p, Paint& a, const Rest& r, float limb, float soft = 0.012f) {
    if (p.y > 0.845f || p.y < 0.56f) return;
    const float edge = armpit(p.y, r, limb), x = std::abs(p.x);
    const auto moves = [](int b) { return b == ArmR || b == ArmL || b == ForeR || b == ForeL || b == HandR || b == HandL; };
    if (x > edge + soft || (!moves(a.bone[0]) && !moves(a.bone[1]))) return;
    const float was = moves(a.bone[0]) && moves(a.bone[1]) ? 1.0f : moves(a.bone[0]) ? a.share : 1 - a.share, now = std::min(was, step01(edge - soft, edge + soft, x));
    bind(a, p.x > 0 ? ArmL : ArmR, Chest, glm::mix(was, now, step01(0.845f, 0.800f, p.y)));
}

void skirtBones(vec3 p, Paint& a, float top, float hem) {     // cloth over the thighs goes with the thighs
    bind(a, p.x > 0 ? ThighL : ThighR, Pelvis, 0.86f * step01(top, hem, p.y) * step01(0.0f, 0.065f, std::abs(p.x)));
}

// Hide is too stiff to follow a seat all the way in: it is stretched across, and from the widest part it falls straight down. How far outside of that p is.
float drape(vec3 p, Build b) {
    const float k = of(b).hips;
    const vec3 q(std::max(std::abs(p.x) - 0.046f * k, 0.0f) / (0.049f * k), std::max(p.y - 0.496f, 0.0f) / 0.050f, (p.z + 0.055f) / (0.043f * k));
    return (glm::length(q) - 1) * 0.043f * k;
}
float merge(float a, float b, float k = 0.016f) { const float h = std::max(k - std::abs(a - b), 0.0f) / k; return std::min(a, b) - h * h * k * 0.25f; }

void garbMan(Work& w) {
    const Clay flesh = body(Build::Man);
    const Rest r = restOf(Build::Man);
    const float cell = w.cell(), thick = std::max(0.0098f, cell * 1.5f);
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
            const float close = merge(std::min(d, body_ - 0.007f), drape(p, Build::Man) - 0.008f);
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
    // over it a broad cloth in the tribe's colour, tucked under the belt at the hip. It lies on the kilt and goes where that goes.
    engine::cover(w.s, none, {-0.03f, 0.24f, -0.04f}, {0.20f, 0.56f, 0.20f}, cell,
        [&](vec3 p, float) {
            const float t = std::clamp((0.545f - p.y) / 0.27f, 0.0f, 1.0f), a = std::atan2(p.z, p.x);
            const float fold = 0.0060f * std::sin(a * 11 + p.y * 9) * t + 0.004f * std::sin(a * 5 + 1) * t, out = std::max(0.0075f, cell * 0.8f);
            const vec2 rad(glm::mix(0.107f, 0.146f, std::sqrt(t)) + fold + out, glm::mix(0.082f, 0.122f, std::sqrt(t)) + fold + out);
            const float d = (glm::length(vec2(p.x, p.z) / rad) - 1) * std::min(rad.x, rad.y), across = (0.62f - std::atan2(p.x, p.z)) * glm::mix(0.095f, 0.135f, t);
            const float half = glm::mix(0.034f, 0.056f, t), hem = 0.285f + 0.018f * std::abs(std::sin(across * 95)) + 0.45f * std::abs(across + 0.012f);
            return std::max({std::abs(d) - thick * 0.42f, std::abs(across) - half, p.y - 0.55f, hem - p.y});
        },
        [&](vec3 p, vec3 n, Paint& a) {
            skirtBones(p, a, 0.54f, 0.36f), a.stuff = static_cast<int>(Stuff::Pigment), a.color = vec3(p.y < 0.325f + 0.10f * std::abs(p.x - 0.07f) ? 0.60f : p.y < 0.345f && p.y > 0.335f ? 0.60f : 1.0f);
            inside(p, n, a);
        });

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
    const Clay flesh = body(build, false);
    const float cell = w.cell(), thick = std::max(0.0098f, cell * 1.5f);
    const float hips = child ? 0.088f : 0.103f;
    // a tunic of two hides laced over one shoulder, belted, ragged at the thigh
    engine::cover(w.s, flesh, {-0.22f, 0.24f, -0.18f}, {0.22f, 0.93f, 0.18f}, cell,
        [&](vec3 p, float d) {
            const float a = std::atan2(p.z, p.x), t = std::clamp((0.56f - p.y) / 0.25f, 0.0f, 1.0f);
            const float fold = 0.0050f * std::sin(a * 12 + p.y * 14) * t + 0.0010f * std::sin(p.y * 90 + p.x * 70 + 2 * std::sin(p.x * 40)) * (1 - t);
            const vec2 rad(glm::mix(hips, hips + 0.038f, std::sqrt(t)), glm::mix(0.079f, 0.110f, std::sqrt(t)));
            const float skirt = (glm::length(vec2(p.x, p.z) / rad) - 1) * rad.y;
            const float seat = drape(p, build) - 0.008f, form = merge(glm::mix(std::min(skirt, d - 0.007f), d - 0.006f, step01(0.50f, 0.60f, p.y)), seat);
            const float hem = 0.318f + 0.016f * std::sin(a * 9) * std::sin(a * 21 + 2) + 0.05f * std::pow(std::abs(std::cos(a)), 4.0f);
            const float neckline = child ? p.y - 0.865f + 0.05f * std::abs(p.z) : p.y - 0.842f - 0.42f * p.x;     // bare right shoulder
            const float arm = std::abs(p.x) - (child ? 0.108f : 0.112f) - std::max(0.0f, p.y - 0.80f) * 0.1f - 2.2f * std::clamp(0.795f - p.y, 0.0f, 0.04f);      // the armhole ends at the armpit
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
            const float skirt = merge((glm::length(vec2(p.x, p.z) / rad) - 1) * rad.y, drape(p, build) - 0.008f), hem = p.y - 0.330f - 0.05f * std::pow(std::abs(std::cos(a)), 4.0f);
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

// --- cut and sewn: what the needle brought. Everything follows the body, a little away from it.
struct Tailor {
    Build build;
    Rest r;
    Clay flesh, torso;                          // with arms, and without
    float ease, hem, flare, hips, waist;        // room inside; where it ends; how much wider it is there
    static constexpr int kRows = 22;
    float wide[kRows], front[kRows], back[kRows];          // of the trunk, from the waist to the collarbones: hide hangs from its highest points
    Tailor(Build b, float ease_, float hem_, float flare_, float waist_) : build(b), r(restOf(b)), flesh(body(b)), torso(body(b, false)), ease(ease_), hem(hem_), flare(flare_), hips(b == Build::Man ? 0.107f : b == Build::Woman ? 0.103f : 0.090f), waist(waist_) {
        const auto from = [&](vec3 p, vec3 way) { for (int k = 0; k < 24; ++k) p += way * torso.dist(p) * 0.9f; return p; };
        float raw[3][kRows];
        for (int i = 0; i < kRows; ++i) {
            const float y = rowY(i);
            raw[0][i] = std::min(std::abs(from({0.30f * step01(0.70f, 0.60f, y) + 0.10f, y, 0}, {-1, 0, 0}).x), r.shoulder.x - 0.030f), raw[1][i] = raw[2][i] = 0;
            if (y > 0.66f) raw[0][i] = std::max(raw[0][i], r.shoulder.x - 0.036f);
            for (const float x : {0.0f, 0.03f, 0.055f, 0.075f, 0.09f}) {
                const float side = x / (raw[0][i] + 0.0025f), round = side < 0.92f ? std::cbrt(1 - side * side * side) : 9.0f;      // so that no rib shows through
                raw[1][i] = std::max(raw[1][i], from({x, y, 0.25f}, {0, 0, -1}).z / round), raw[2][i] = std::max(raw[2][i], -from({x, y, -0.25f}, {0, 0, 1}).z / round);
            }
        }
        float* out[3] = {wide, front, back};
        for (int k = 0; k < 3; ++k) {
            for (int i = kRows - 2; i >= 0; --i) raw[k][i] = std::max(raw[k][i], raw[k][i + 1] - 0.0034f);          // it falls from the chest to the belt, and does not follow the waist
            float over = 0;
            for (int i = 0; i < kRows; ++i) {
                float sum = 0, all = 0;
                for (int j = 0; j < kRows; ++j) { const float f = std::exp(-static_cast<float>((i - j) * (i - j)) / 9.0f); sum += raw[k][j] * f, all += f; }
                out[k][i] = sum / all, over = std::max(over, raw[k][i] - out[k][i]);
            }
            for (int i = 0; i < kRows; ++i) out[k][i] += std::min(over, 0.006f) + 0.0015f;
        }
    }
    static float rowY(int i) { return 0.55f + 0.32f * static_cast<float>(i) / (kRows - 1); }
    float trunk(vec3 p) const {
        const float f = std::clamp((p.y - 0.55f) / 0.32f * (kRows - 1), 0.0f, kRows - 1.001f);
        const auto i = static_cast<size_t>(f);
        const float k = f - static_cast<float>(i), x = glm::mix(wide[i], wide[i + 1], k), z = p.z > 0 ? glm::mix(front[i], front[i + 1], k) : glm::mix(back[i], back[i + 1], k);
        const vec2 q(std::abs(p.x) / x, std::abs(p.z) / z);
        return (std::cbrt(q.x * q.x * q.x + q.y * q.y * q.y) - 1) * std::min(x, z) * 0.9f + 0.06f * step01(0.83f, 0.89f, p.y);
    }
    bool sleeve(vec3 p) const { return std::abs(p.x) > (p.y < 0.60f ? hips + 0.075f : r.shoulder.x + 0.030f); }
    // along the forearm: 0 at the elbow, 1 in the palm
    float reach(vec3 p) const {
        const vec3 q(std::abs(p.x), p.y, p.z), dir = r.palm - r.elbow;
        return glm::dot(q - r.elbow, dir) / glm::dot(dir, dir);
    }
    float fall(vec3 p) const { return std::clamp((0.57f - p.y) / (0.57f - hem), 0.0f, 1.0f); }      // below the waist
    float hemAt(vec3 p) const { return hem + 0.010f * std::sin(std::atan2(p.z, p.x) * 2 + 0.6f) - (p.z < 0 ? 0.020f : 0.0f) * std::min(1.0f, -p.z * 14); }     // longer behind
    // How far outside of the garment p is, if it had no openings.
    float form(vec3 p, float d, bool armless = false) const {
        const float t = fall(p), a = std::atan2(p.z, p.x);
        if (!armless && sleeve(p)) return d - ease - 0.0019f * std::sin(p.y * 105 + p.x * 60 + 2.2f * std::sin(p.x * 44 + p.z * 31));
        const vec2 pit(std::abs(p.x) - armpit(0.79f, r, of(build).limb), p.y - 0.79f);          // it is drawn together at the armpits, and gathered above the belt
        const float creases = 0.0017f * std::sin(std::atan2(pit.y, pit.x) * 9 + 1.5f * std::sin(p.x * 31)) * std::exp(-glm::dot(pit, pit) / 0.0060f) * step01(0.012f, 0.055f, glm::length(pit))
                            + 0.0026f * std::sin(a * 15 + 1.3f * std::sin(a * 4 + p.y * 20)) * std::exp(-(p.y - 0.605f) * (p.y - 0.605f) / 0.0016f);
        const float folds = 0.0060f * std::sin(a * 9 + p.y * 12 + 0.5f) * t + 0.0035f * std::sin(a * 17 + 2) * t;
        const vec2 rad(glm::mix(hips, hips + flare, std::sqrt(t)) + ease, glm::mix(0.080f, 0.080f + flare * 0.9f, std::sqrt(t)) + ease);
        const float skirt = (glm::length(vec2(p.x, p.z) / rad) - 1) * rad.y, chest = std::min(d, trunk(p)) - ease - creases * (1 - t) - waist * std::exp(-(p.y - 0.60f) * (p.y - 0.60f) / 0.004f);
        return merge(glm::mix(std::min(skirt - folds, d - ease), chest, step01(0.52f, 0.62f, p.y)), drape(p, build) - ease - 0.002f);
    }
    // Between the sleeve and the side, or they would grow together: more than 0 inside the gap.
    float slit(vec3 p, float cell) const { return std::min(std::max(cell * 0.55f, 0.0035f) - std::abs(std::abs(p.x) - armpit(p.y, r, of(build).limb)), std::min(0.785f - p.y, p.y - 0.58f)); }
    float round(vec3 p) const { return glm::length(vec2(p.x * 0.94f, p.z + 0.014f)); }                    // how far from the neck
    float neck(vec3 p) const { return std::min(kNeck * (build == Build::Child ? 0.80f : 1.0f) - round(p), p.y - 0.825f); }
    static constexpr float kNeck = 0.066f;
    void bones(vec3 p, Paint& a, bool armless = false) const {
        if ((!armless && sleeve(p)) || p.y > 0.62f) {                             // as the flesh under it
            ribs(p, a, r, of(build).limb, 0.004f);
            return;
        }
        if (p.y < 0.54f) skirtBones(p, a, 0.54f, hem + 0.05f);
        else bind(a, Chest, Pelvis, step01(0.52f, 0.64f, p.y));
    }
    vec3 lo() const { return {-r.palm.x - 0.05f, hem - 0.05f, -0.20f}; }
    vec3 hi() const { return {r.palm.x + 0.05f, 0.965f, 0.20f}; }
};

// Bands round the body or an arm, laid on top of the garment.
void band(Work& w, const Tailor& t, bool arms, const std::function<float(vec3)>& where /* distance from its middle */, float half, float proud, Stuff stuff, vec3 color, vec3 lo, vec3 hi) {
    const float thick = std::max(proud, w.cell() * 0.55f);
    engine::cover(w.s, arms ? t.flesh : t.torso, lo, hi, w.cell(),
        [&](vec3 p, float d) { return std::max(std::abs(t.form(p, d, !arms) - proud * 0.3f) - thick, (std::abs(where(p)) - half) * 0.9f); },
        [&](vec3 p, vec3 n, Paint& a) { t.bones(p, a, !arms), a.stuff = static_cast<int>(stuff), a.color = color, a.ink = 0.4f, inside(p, n, a); });
}

// A string hanging from a hem or a seam.
void fringe(Work& w, vec3 from, vec3 way, float length, uint32_t h, const engine::Painter& paint, vec3 color) {
    const vec3 stray = (vec3(hash01(h), 0, hash01(h + 1)) - 0.5f) * length * 0.35f;
    strand(w, {from, from + way * length * 0.5f + stray * 0.4f, from + way * length + stray}, w.close ? 0.0021f : 0.0036f, 0.6f, {0.3f, 0.2f, 1}, color, color * 0.8f, paint, 0.6f, 4);
}

void leggings(Work& w, Build build) {
    const Rest r = restOf(build);
    const Clay flesh = body(build);
    engine::cover(w.s, flesh, {-0.18f, r.ankle.y, -0.14f}, {0.18f, 0.58f, 0.15f}, w.cell(),
        [&](vec3 p, float d) {
            const float ax = std::abs(p.x), knee = std::exp(-(p.y - r.knee.y) * (p.y - r.knee.y) / 0.0030f), foot = step01(0.16f, 0.09f, p.y);
            const float crease = 0.0022f * std::sin(p.y * 170 + ax * 60 + p.z * 40) * (0.35f + knee + foot);
            const float seam = 0.0022f * std::exp(-p.z * p.z / 0.000016f) * (ax > r.knee.x ? 1.0f : 0.0f);
            return std::max({d - 0.0068f - crease - seam - 0.004f * foot, p.y - 0.560f, r.ankle.y + 0.006f - p.y});
        },
        [&](vec3 p, vec3, Paint& a) {
            a.stuff = static_cast<int>(Stuff::Hide), a.color = vec3(0.70f, 0.60f, 0.52f) * (1 - 0.25f * step01(0.20f, 0.08f, p.y));
        });
    for (float side : {-1.0f, 1.0f}) {          // tied under the knee, and a fringe down the outer seam
        const int shin = side > 0 ? ShinL : ShinR, thigh = side > 0 ? ThighL : ThighR;
        const float L = of(build).limb;
        std::vector<vec3> pts;
        for (int i = 0; i <= 14; ++i) {
            const float a = 2 * kPi * static_cast<float>(i) / 14;
            pts.push_back(vec3(glm::mix(r.knee.x, r.ankle.x, 0.16f) * side, r.knee.y - 0.034f + 0.004f * std::sin(a), r.knee.z - 0.008f) + vec3(std::cos(a) * 0.0455f, 0, std::sin(a) * 0.0470f) * L);
        }
        thong(w, pts, 0.0042f, on(shin, thigh, 0.8f, Stuff::Hide), vec3(0.36f, 0.27f, 0.22f), 0.8f);
        if (w.tiny) continue;
        const int many = w.close ? 26 : 9;
        for (int i = 0; i < many; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(many), y = glm::mix(0.500f, 0.120f, t);
            const vec3 mid = y > r.knee.y ? glm::mix(r.knee, r.hip, (y - r.knee.y) / (r.hip.y - r.knee.y)) : glm::mix(r.ankle, r.knee, (y - r.ankle.y) / (r.knee.y - r.ankle.y));
            vec3 p(mid.x + 0.10f, y, mid.z);
            for (int k = 0; k < 8; ++k) p.x -= flesh.dist(p) - 0.0066f;
            fringe(w, vec3(p.x * side, p.y, p.z), glm::normalize(vec3(side * 0.55f, -1, 0)), 0.026f, static_cast<uint32_t>(i) * 7 + 300, on(y > r.knee.y ? thigh : shin, y > r.knee.y ? thigh : shin, 1, Stuff::Hide, 0.2f), vec3(0.62f, 0.52f, 0.45f));
        }
    }
}

Tailor shirtFor(Build b) { return {b, 0.0080f, b == Build::Child ? 0.350f : b == Build::Woman ? 0.300f : 0.365f, b == Build::Woman ? 0.040f : 0.034f, -0.004f}; }

// Along the seam of a sleeve, from the shoulder to the cuff: it swings with every move of the arm.
void sleeveFringe(Work& w, const Tailor& t) {
    const Rest& r = t.r;
    for (float side : {-1.0f, 1.0f})
        for (int i = 0, many = w.close ? 34 : 13; i < many; ++i) {
            const float k = (static_cast<float>(i) + 0.5f) / static_cast<float>(many) * 1.62f;                 // 0 at the shoulder, 1 at the elbow
            const vec3 mid = k < 1 ? glm::mix(r.shoulder, r.elbow, 0.22f + 0.78f * k) : glm::mix(r.elbow, r.palm, k - 1);
            const vec3 along = glm::normalize(k < 1 ? r.elbow - r.shoulder : r.palm - r.elbow);
            vec3 out(0.45f, 0, -1);
            out = glm::normalize(out - along * glm::dot(out, along));
            vec3 p = mid + out * 0.07f;
            for (int j = 0; j < 8; ++j) p -= out * (t.flesh.dist(p) - t.ease);
            const auto mirror = [&](vec3 v) { return vec3(v.x * side, v.y, v.z); };
            const int upper = side > 0 ? ArmL : ArmR, fore = side > 0 ? ForeL : ForeR;
            fringe(w, mirror(p - out * 0.003f), mirror(glm::normalize(out * 0.75f + along * 0.65f)), 0.036f, static_cast<uint32_t>(i) * 13 + 1700, on(k < 1 ? upper : fore, k < 1 ? upper : fore, 1, Stuff::Hide, 0.2f), vec3(0.74f, 0.62f, 0.52f));
        }
}

void shirt(Work& w, Build build) {
    const Tailor t = shirtFor(build);
    const float cell = w.cell(), roomy = w.tiny ? 0.003f : 0.0f;
    engine::cover(w.s, t.flesh, t.lo(), t.hi(), cell,
        [&](vec3 p, float d) {
            const bool arm = t.sleeve(p);
            const float ax = std::abs(p.x), over_ = std::abs(ax - t.r.shoulder.x + 0.012f - 0.10f * (p.y - 0.80f)), side = std::abs(p.z + 0.004f);
            float seam = p.y > 0.76f && !arm ? 0.0016f * std::exp(-over_ * over_ / 0.000012f) : 0.0f;         // where the sleeve is set in
            if (!arm && p.y < 0.76f) seam = std::max(seam, 0.0016f * std::exp(-side * side / 0.000012f));    // and down the side
            const float end = arm ? (t.reach(p) - 0.80f) * 0.19f : std::max(t.hemAt(p) - p.y, t.neck(p));
            return std::max({t.form(p, d) - roomy - seam, end, t.slit(p, cell)});
        },
        [&](vec3 p, vec3 n, Paint& a) {
            t.bones(p, a), a.stuff = static_cast<int>(Stuff::Hide), a.ink = 0.8f;
            // the sleeves are of a browner hide, or an arm in front of the breast would not be seen
            const bool set = std::abs(p.x) > (p.y > 0.785f ? t.r.shoulder.x - 0.012f + 0.10f * (p.y - 0.80f) : armpit(p.y, t.r, of(build).limb));
            const float low = set ? step01(0.0f, 0.9f, t.reach(p)) : t.fall(p);
            a.color = (set ? glm::mix(vec3(0.54f, 0.47f, 0.43f), vec3(0.44f, 0.38f, 0.35f), low) : glm::mix(vec3(1.06f, 1.04f, 1.0f), vec3(0.76f, 0.68f, 0.61f), low * low)) * (n.y < -0.85f && !set ? 0.35f : 1.0f);
        });
    // a yoke, cuffs and a border at the hem rubbed with the tribe's ochre
    const vec3 lo = t.lo(), hi = t.hi();
    band(w, t, false, [&](vec3 p) { return p.y - t.hemAt(p) - 0.030f; }, 0.0125f, 0.0042f, Stuff::Pigment, vec3(0.92f), {-0.20f, lo.y, -0.20f}, {0.20f, t.hem + 0.08f, 0.20f});
    band(w, t, true, [&](vec3 p) { return t.sleeve(p) || p.y > 0.60f ? (t.reach(p) - 0.71f) * 0.19f : 1.0f; }, 0.0085f, 0.0042f, Stuff::Pigment, vec3(0.92f), {lo.x, 0.48f, -0.08f}, {hi.x, 0.62f, 0.10f});
    band(w, t, false, [&](vec3 p) { return std::max(std::abs(t.round(p) - t.kNeck * (build == Build::Child ? 0.80f : 1.0f) - 0.0150f) + 0.6f * std::max(0.0f, 0.850f - p.y), p.y < 0.815f ? 1.0f : 0.0f); }, 0.0095f, 0.0062f, Stuff::Pigment, vec3(0.95f), {-0.10f, 0.80f, -0.12f}, {0.10f, hi.y, 0.10f});
    // belt, pouch and knife
    band(w, t, false, [&](vec3 p) { return p.y - 0.572f - 0.05f * p.z; }, 0.0130f, 0.0060f, Stuff::Hide, vec3(0.42f, 0.32f, 0.26f), {-0.19f, 0.53f, -0.17f}, {0.19f, 0.62f, 0.17f});
    if (build != Build::Child) {
        const float x = t.hips + 0.012f;
        bead(w, {0.012f, 0.574f, 0.099f}, {0.020f, 0.0070f, 0.0065f}, on(Pelvis, Chest, 0.7f, Stuff::Bone));
        bead(w, {x - 0.004f, 0.520f, 0.052f}, {0.021f, 0.027f, 0.014f}, on(Pelvis, ThighL, 0.6f, Stuff::Hide), {0, 0.9f, 0});
        strand(w, {{-x - 0.012f, 0.585f, 0.026f}, {-x - 0.022f, 0.52f, 0.024f}, {-x - 0.034f, 0.44f, 0.016f}}, 0.0125f, 0.45f, {-1, 0, 0}, vec3(0.45f, 0.34f, 0.28f), vec3(0.38f, 0.28f, 0.23f), on(Pelvis, ThighR, 0.5f, Stuff::Hide));
        strand(w, {{-x - 0.010f, 0.620f, 0.028f}, {-x - 0.012f, 0.580f, 0.026f}}, 0.0080f, 0.9f, {-1, 0, 0}, vec3(1), vec3(0.8f), on(Pelvis, ThighR, 0.6f, Stuff::Bone), 1);
    }
    if (w.tiny) return;
    sleeveFringe(w, t);
    for (int i = 0, many = w.close ? 120 : 44; i < many; ++i) {
        const float a = 2 * kPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(many);
        vec3 p(std::cos(a) * 0.24f, 0, std::sin(a) * 0.24f);
        p.y = t.hemAt(p) + 0.004f;
        for (int k = 0; k < 12; ++k) p -= vec3(std::cos(a), 0, std::sin(a)) * t.form(p, t.torso.dist(p), true);
        fringe(w, p - vec3(std::cos(a), 0, std::sin(a)) * 0.003f, {std::cos(a) * 0.12f, -1, std::sin(a) * 0.12f}, 0.034f, static_cast<uint32_t>(i) * 11 + 900, [&](vec3 q, vec3, Paint& p_) { skirtBones(q, p_, 0.54f, t.hem + 0.05f), p_.stuff = static_cast<int>(Stuff::Hide), p_.ink = 0.2f; }, vec3(0.74f, 0.64f, 0.56f));
    }
}

// As on the man of Sungir: strings of ivory beads across the breast and round the arms, thousands of them, years of work.
void ivory(Work& w, Build build) {
    const Tailor t = shirtFor(build);
    const float step = w.close ? 0.0092f : w.tiny ? 0.040f : 0.0170f;
    const auto string = [&](const std::function<vec3(float)>& ray, vec3 toward, int bone, int other, float share, bool arm) {   // points outside, each let down onto the cloth
        vec3 last(9);
        std::vector<vec3> line;
        for (float a = 0; a < 1; a += w.close ? 0.004f : 0.010f) {
            vec3 p = ray(a);
            const vec3 middle(arm ? toward.x : 0.0f, p.y, arm ? toward.z : 0.0f), in = glm::normalize(middle - p);
            for (int k = 0; k < 14; ++k) p += in * std::min(t.form(p, (arm ? t.flesh : t.torso).dist(p), !arm) * 0.95f, 0.05f);
            if (glm::distance(p, last) < step || std::abs(t.form(p, (arm ? t.flesh : t.torso).dist(p), !arm)) > 0.003f || (arm && (p.x * toward.x < 0 || std::abs(p.x) < armpit(p.y, t.r, of(build).limb) + 0.012f || t.flesh.dist(p) > t.ease + 0.004f))) continue;
            last = p, line.push_back(p - in * 0.0016f);
        }
        if (w.tiny) { if (line.size() > 1) thong(w, line, 0.0062f, on(bone, other, share, Stuff::Bone, 0), vec3(0.95f), 0.7f, {0, 1, 0}); return; }
        for (const vec3& p : line) {
            const vec3 out = glm::normalize(p - vec3(arm ? toward.x : 0.0f, p.y, arm ? toward.z : 0.0f));
            strand(w, {p - vec3(0, 0.0042f, 0), p + out * 0.0008f, p + vec3(0, 0.0042f, 0)}, w.close ? 0.0036f : 0.0066f, 0.8f, out, vec3(1.0f), vec3(1.0f), on(bone, other, share, Stuff::Bone, 0.25f), 0.80f, w.close ? 6 : 4);
        }
    };
    for (int i = 0; i < 4; ++i) {
        const float y = 0.800f - 0.040f * static_cast<float>(i);
        string([&](float a) { const float k = 2 * kPi * a; return vec3(std::cos(k) * 0.128f, y + 0.012f * std::cos(2 * k), std::sin(k) * 0.20f); }, {}, Chest, Pelvis, step01(0.52f, 0.64f, y), false);
    }
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 3; ++i) {
            const float s = side ? 1.0f : -1.0f, k = i == 0 ? 0.42f : i == 1 ? 0.54f : 0.22f;
            const vec3 mid = (i < 2 ? glm::mix(t.r.shoulder, t.r.elbow, k) : glm::mix(t.r.elbow, t.r.palm, k)) * vec3(s, 1, 1);
            string([&](float a) { const float q = 2 * kPi * a; return mid + vec3(std::cos(q) * 0.065f, 0, std::sin(q) * 0.065f); }, mid, (i < 2 ? ArmR : ForeR) + side, (i < 2 ? ArmR : ForeR) + side, 1, true);
        }
}

constexpr vec3 kBrown(0.52f, 0.41f, 0.34f);          // winter furs are the brown of the bear, set off by pale wolf hair: they have to stand out against the snow

// The hair outside, a second skin with the hair inside under it: the warmest thing people ever made before houses.
void coat(Work& w, Build build) {
    const Tailor t{build, build == Build::Child ? 0.016f : 0.0185f, build == Build::Child ? 0.330f : build == Build::Woman ? 0.300f : 0.330f, 0.040f, -0.002f};
    const size_t from = w.mark();
    const auto down = [&](vec3 p, vec3 n) { return t.sleeve(p) ? n * 0.10f + glm::normalize(t.r.palm - t.r.elbow) * vec3(p.x > 0 ? 1 : -1, 1, 1) : n * 0.12f + vec3(p.x * 0.7f, -1, p.z * 0.4f); };
    engine::cover(w.s, t.flesh, t.lo(), t.hi() + vec3(0.02f), w.cell(),
        [&](vec3 p, float d) {
            const float end = t.sleeve(p) ? (t.reach(p) - 0.82f) * 0.19f : std::max(t.hemAt(p) - p.y, t.neck(p));
            return std::max({t.form(p, d), end, t.slit(p, w.cell())});
        },
        [&](vec3 p, vec3 n, Paint& a) {
            t.bones(p, a), a.stuff = static_cast<int>(Stuff::Fur), a.ink = 0.7f;
            const float low = t.sleeve(p) ? 0.5f * step01(0.0f, 0.9f, t.reach(p)) : t.fall(p);
            a.color = kBrown * glm::mix(vec3(1.0f), vec3(0.74f, 0.68f, 0.63f), low) * (n.y < -0.85f ? 0.35f : 1.0f);
        });
    fur(w, from, build == Build::Child ? 1100 : 1900, 0.030f, 0.0070f, 71, down, kBrown * 0.72f, kBrown * 1.18f);
    // inlaid bands of dyed skin, and long wolf hair at the cuffs and the hem
    const vec3 lo = t.lo(), hi = t.hi();
    band(w, t, false, [&](vec3 p) { return p.y - t.hemAt(p) - 0.066f; }, 0.0230f, 0.0095f, Stuff::Pigment, vec3(0.95f), {-0.22f, lo.y, -0.22f}, {0.22f, t.hem + 0.10f, 0.22f});
    band(w, t, true, [&](vec3 p) { return p.y > 0.60f && std::abs(p.x) > std::max(t.r.shoulder.x - 0.01f, armpit(p.y, t.r, of(build).limb) + std::max(0.004f, w.cell() * 0.6f)) ? glm::dot(vec3(std::abs(p.x), p.y, p.z) - glm::mix(t.r.shoulder, t.r.elbow, 0.46f), glm::normalize(t.r.elbow - t.r.shoulder)) : 1.0f; }, 0.0210f, 0.0095f, Stuff::Pigment, vec3(0.95f), {lo.x, 0.68f, -0.10f}, {hi.x, 0.84f, 0.10f});
    const size_t trim = w.mark();
    band(w, t, false, [&](vec3 p) { return p.y - t.hemAt(p) - 0.016f; }, 0.0100f, 0.0060f, Stuff::Fur, vec3(0.75f), {-0.22f, lo.y, -0.22f}, {0.22f, t.hem + 0.06f, 0.22f});
    band(w, t, true, [&](vec3 p) { return t.sleeve(p) || p.y > 0.60f ? (t.reach(p) - 0.77f) * 0.19f : 1.0f; }, 0.0080f, 0.0060f, Stuff::Fur, vec3(0.55f), {lo.x, 0.48f, -0.10f}, {hi.x, 0.60f, 0.12f});
    fur(w, trim, 620, 0.040f, 0.0066f, 77, [&](vec3 p, vec3 n) { return down(p, n) + n * 0.40f; }, vec3(0.62f), vec3(1.20f));
    // a belt over it all, and a toggle at the throat
    band(w, t, false, [&](vec3 p) { return p.y - 0.585f - 0.05f * p.z; }, 0.0105f, 0.0110f, Stuff::Hide, vec3(0.42f, 0.32f, 0.26f), {-0.20f, 0.54f, -0.18f}, {0.20f, 0.63f, 0.18f});
    if (build == Build::Child) return;
    bead(w, {0.010f, 0.588f, 0.118f}, {0.022f, 0.0075f, 0.0070f}, on(Pelvis, Chest, 0.6f, Stuff::Bone));
    strand(w, {{-t.hips - 0.036f, 0.590f, 0.026f}, {-t.hips - 0.050f, 0.52f, 0.024f}, {-t.hips - 0.064f, 0.44f, 0.016f}}, 0.0130f, 0.45f, {-1, 0, 0}, vec3(0.45f, 0.34f, 0.28f), vec3(0.38f, 0.28f, 0.23f), on(Pelvis, ThighR, 0.5f, Stuff::Hide));
    strand(w, {{-t.hips - 0.032f, 0.630f, 0.028f}, {-t.hips - 0.036f, 0.586f, 0.026f}}, 0.0085f, 0.9f, {-1, 0, 0}, vec3(1), vec3(0.8f), on(Pelvis, ThighR, 0.6f, Stuff::Bone), 1);
}

// The hood of the coat: up, a tunnel of long wolf hair with a face at its end; or down, heaped on the neck.
void hood(Work& w, bool up) {
    const auto at = [](float x, float y, float z) { return kChin + vec3(x, y, z); };
    Clay c;
    c.bone(Head).melt(0.030f);
    const auto paint = [&](vec3 p, vec3, Paint& a) { bind(a, Head, Chest, up ? 0.10f + 0.90f * step01(0.885f, 0.985f, p.y) : 0.10f), a.stuff = static_cast<int>(Stuff::Fur), a.color = kBrown, a.ink = 0.7f; };
    if (up) {
        c.ball(at(0, 0.128f, -0.030f), {0.0960f, 0.0960f, 0.1040f});
        c.ball(at(0, 0.075f, -0.010f), {0.0900f, 0.0950f, 0.0900f});
        c.melt(0.04f).limb(at(0, 0.020f, -0.040f), at(0, -0.040f, -0.040f), 0.082f, 0.100f);
        const vec3 mouth = at(0, 0.094f, 0.052f);                   // the rim round the face
        const auto rim = [&](vec3 p) { const vec2 q((p.x - mouth.x) / 0.0850f, (p.y - mouth.y) / 0.1040f); return glm::length(q) - 1; };
        const size_t from = w.mark();
        engine::cover(w.s, c, at(-0.13f, -0.10f, -0.17f), at(0.13f, 0.25f, 0.10f), w.close ? 0.0042f : w.tiny ? 0.0130f : 0.0085f,
            [&](vec3 p, float d) {
                const vec3 q = p - kChin;
                const float in = glm::length((q - vec3(0, 0.092f, 0.024f)) / vec3(0.0760f, 0.0950f, 0.1000f)) - 1;
                return std::max({d, -in * 0.076f, (p.z - mouth.z) * 0.9f + 0.10f * (p.y - mouth.y)});
            }, paint);
        fur(w, from, 900, 0.026f, 0.0068f, 81, [&](vec3 p, vec3 n) { return p.z > 0.045f + kChin.z || glm::dot(n, p - at(0, 0.092f, 0.024f)) < 0 ? vec3(0) : n * 0.15f + vec3(p.x * 1.5f, -0.75f, -0.55f); }, kBrown * 0.75f, kBrown * 1.2f);
        const size_t ruff = w.mark();
        engine::cover(w.s, c, at(-0.13f, -0.05f, 0.0f), at(0.13f, 0.24f, 0.10f), w.close ? 0.0050f : w.tiny ? 0.0130f : 0.0085f,
            [&](vec3 p, float) { return glm::length(vec2(rim(p) * 0.086f, p.z - mouth.z + 0.10f * (p.y - mouth.y))) - 0.0150f; }, [&](vec3 p, vec3 n, Paint& a) { paint(p, n, a), a.color = vec3(0.46f), a.ink = 0; });
        fur(w, ruff, 760, 0.052f, 0.0066f, 83, [&](vec3 p, vec3 n) {
            const vec2 out = glm::normalize(vec2(p.x - mouth.x, p.y - mouth.y) + vec2(1e-4f));
            if (n.x * out.x + n.y * out.y < -0.25f) return vec3(0);          // none into the face
            return vec3(out.x, out.y * 0.85f - 0.10f, 0.34f) + n * 0.10f;
        }, vec3(0.50f), vec3(1.25f));
    } else {
        c.both([&] {
            c.limb(at(0.076f, -0.040f, 0.030f), at(0.074f, 0.000f, -0.050f), 0.021f, 0.032f);
            c.limb(at(0.074f, 0.000f, -0.050f), at(0, 0.004f, -0.105f), 0.032f, 0.044f);
            c.limb(at(0, 0.004f, -0.105f), at(0, -0.060f, -0.128f), 0.042f, 0.026f);
        });
        const size_t from = w.mark();
        engine::cover(w.s, c, at(-0.14f, -0.13f, -0.20f), at(0.14f, 0.08f, 0.08f), w.cell(), {}, paint);
        fur(w, from, 620, 0.048f, 0.0072f, 87, [](vec3 p, vec3 n) { return n * 0.45f + vec3(p.x, -0.35f, -0.25f); }, vec3(0.55f), vec3(1.15f));
    }
}

// The pelt down the back.
void cape(Work& w) {
    constexpr int kCols = 18, kRows = 16;
    auto at = [](float c, float v) {
        v = std::max(v, 0.0f);
        const float a = kPi * glm::mix(glm::mix(0.02f, 0.10f, std::min(v * 2, 1.0f)), glm::mix(0.98f, 0.90f, std::min(v * 2, 1.0f)), c);
        const float wide = glm::mix(0.150f, 0.215f, std::sqrt(v)), deep = glm::mix(0.080f, 0.178f, std::pow(v, 0.42f)) + 0.021f * std::exp(-(v - 0.21f) * (v - 0.21f) / 0.020f);      // room for a shirt over the shoulder blades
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
        return edge > 0.5f ? n * 0.30f + vec3(p.x * 0.8f, -1, 0) : vec3(0);
    }, vec3(0.50f), vec3(1.12f));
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
    fur(w, from, 1500, 0.066f, 0.0080f, 41, [](vec3 p, vec3 n) { return n * 0.30f + vec3(p.x * 2.4f, -0.80f, p.z > 0 ? 0.22f : -0.32f); }, vec3(0.50f), vec3(1.18f));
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
        return glm::mix(glm::mix(vec3(q.x * 3, -0.35f, -0.9f), vec3(0, 0.05f, -1), snout), vec3(q.x, 1, -0.3f), ear) * (snout > 0.5f ? 0.8f : 1.0f) + n * (snout > 0.5f ? 0.02f : 0.14f);
    }, vec3(0.52f), vec3(1.12f));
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
    return [m](vec3 p, vec3, Paint& a) { bind(a, Head, Chest, 0.12f + 0.88f * step01(0.86f, 0.965f, p.y)), a.stuff = static_cast<int>(m), a.ink = m == Stuff::Hair ? 0.18f : 0.5f; };
}

// The scalp, down to a hairline where the hair thins out. Combed towards `to`.
// The skull as hair sees it.
Clay cranium() {
    Clay c;
    c.bone(Head).melt(0.03f);
    c.ball(kChin + vec3(0, 0.142f, -0.020f), {0.0700f, 0.0655f, 0.0850f});
    c.ball(kChin + vec3(0, 0.150f, 0.020f), {0.0565f, 0.0440f, 0.0425f});
    c.ball(kChin + vec3(0, 0.080f, -0.050f), {0.0560f, 0.0500f, 0.0500f});
    return c;
}

void scalp(Work& w, float line, float lift, float sides = 0, float recede = 0.012f, float temple = 0, vec3 to = {0, 0.150f, -0.112f}, float shaved = 0) {
    const Clay c = cranium();
    // the hairline: across the brow, down before the ear, round behind it to the nape
    const auto edge = [=](vec3 q) {
        const float ahead = step01(0.005f, 0.042f, q.z), ax = std::abs(q.x);
        const float brow = line + recede * step01(0.008f, 0.036f, ax) - temple * step01(temple > 0.06f ? 0.002f : 0.022f, 0.058f, ax) - 0.33f * recede * step01(0.012f, 0.0f, ax), ear = 0.066f + sides, back = 0.034f + sides;
        return glm::mix(glm::mix(back, ear, step01(-0.045f, -0.012f, q.z)), brow, ahead) - q.y;
    };
    engine::cover(w.s, c, kChin + vec3(-0.10f, 0.0f, -0.13f), kChin + vec3(0.10f, 0.24f, 0.09f), w.close ? 0.0036f : w.tiny ? 0.0120f : 0.0082f,
        [=](vec3 p, float d) {
            const vec3 q = p - kChin;
            const float over_ = edge(q), groove = 0.0005f * std::sin(std::atan2(q.x, 0.05f + std::abs(q.z + 0.02f)) * 46 + q.z * 40);
            return std::max(d - lift * step01(0.004f, -0.016f, over_) - 0.0010f + groove, over_ * 0.7f - 0.004f);
        },
        [=](vec3 p, vec3 n, Paint& a) {
            const vec3 q = p - kChin, way = to - q;
            bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.color = vec3(0.66f), a.ink = 0.35f;
            a.comb = way - n * glm::dot(way, n) + vec3(0, -0.004f, 0);
            a.bald = std::max(step01(-0.012f, 0.005f, edge(q)), shaved * step01(0.030f, 0.050f, std::abs(q.x)) * step01(0.200f, 0.172f, q.y));
        });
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

// Many fine locks near by, few broad ones from afar.
int locks(const Work& w, int n) { return w.close ? n * 5 / 2 : w.tiny ? n / 3 : n * 3 / 4; }
float broad(const Work& w, float width) { return width * (w.close ? 0.62f : w.tiny ? 1.9f : 1.15f); }

void lockFrom(Work& w, vec3 root, vec3 flow, float length, float drop, float width, uint32_t h, float thick = 0.38f) {
    const vec3 n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f)), wave = (vec3(hash01(h), hash01(h + 1), hash01(h + 2)) - 0.5f) * 0.024f;
    const float tone = 0.82f + 0.34f * hash01(h + 3);
    strand(w, {root - n * 0.006f, root + flow * length * 0.30f + n * 0.007f, root + flow * length * 0.62f + n * 0.004f - vec3(0, drop * 0.35f, 0) + wave,
               root + flow * length * 0.85f - vec3(0, drop, 0) - wave * 0.6f}, width, thick, n, vec3(0.70f) * tone, vec3(1.04f) * tone, hairy(), 0.3f);
}

// Hair combed from the hairline over the skull towards `to`, close to the head, falling free after that when `fall` > 0.
void swept(Work& w, int count, float line, vec3 to, float fall, uint32_t seed, float spread = 1) {
    count = locks(w, count);
    for (int i = 0; i < count; ++i) {
        const auto h = static_cast<uint32_t>(i) * 43 + seed;
        const float a = (static_cast<float>(i) + hash01(h)) / static_cast<float>(count) * 2 * spread - spread, ax = std::abs(a), layer = hash01(h + 1);
        const float x = std::sin(a * 1.45f) * 0.066f, y = glm::mix(line - 0.004f - 0.005f * step01(0.16f, 0.0f, ax) + 0.012f * step01(0.15f, 0.6f, ax), 0.085f, step01(0.72f, 1.0f, ax)) + 0.030f * layer * (1 - ax);
        const vec3 root = over(kChin + vec3(x, y, glm::mix(0.050f, 0.004f, ax * ax) - 0.03f * layer * (1 - ax)), 0.005f), n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f));
        const float tone = 0.82f + 0.32f * hash01(h + 2), high = (fall > 0 ? 0.0085f : 0.0040f) + 0.005f * hash01(h + 3);
        std::vector<vec3> pts{root - n * 0.004f};
        for (int k = 1; k < 7; ++k) pts.push_back(over(glm::mix(root, to, static_cast<float>(k) / 7), high + 0.0007f * static_cast<float>(k)));
        pts.push_back(to + vec3(root.x * 0.35f, 0, 0) + n * 0.003f);
        if (fall > 0) pts.push_back(to + vec3(root.x * 0.7f + (hash01(h + 4) - 0.5f) * 0.04f, -fall * (0.6f + 0.6f * hash01(h + 5)), -0.028f - 0.02f * hash01(h + 6)));
        strand(w, pts, broad(w, 0.0095f), 0.34f, n, vec3(0.78f) * tone, vec3(1.02f) * tone, hairy(), fall > 0 ? 0.25f : 0.5f);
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
    for (int i = 0; i < locks(w, 190); ++i) {
        const auto h = static_cast<uint32_t>(i) * 11 + 700;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.02f + 1.45f * std::pow(hash01(h + 1), 0.8f);
        if (std::abs(around) < 1.7f || up > 0.85f) continue;
        const vec3 root = onSkull(around, up), back(root.x * 5.0f, -0.10f - 0.5f * step01(0.8f, 2.4f, std::abs(around)), -1.0f);
        const float len = 0.10f + 0.075f * hash01(h + 2);
        lockFrom(w, root, glm::normalize(back), len, 0.055f + 0.09f * hash01(h + 4), broad(w, 0.0088f), h + 5);
    }
    braid(w, {onSkull(1.45f, 0.10f, 0.006f), kChin + vec3(0.086f, 0.060f, 0.004f), kChin + vec3(0.090f, 0.000f, 0.020f), kChin + vec3(0.082f, -0.055f, 0.050f)}, 0.0078f, 0.95f);
}

void topknot(Work& w) {     // shaved at the sides, the rest bound high with a bone through it
    scalp(w, 0.170f, 0.0006f, 0, 0.012f, 0, {0, 0.226f, -0.052f}, 0.72f);
    swept(w, 70, 0.170f, kChin + vec3(0, 0.226f, -0.052f), 0, 5200, 0.62f);
    for (int i = 0; i < locks(w, 50); ++i) {
        const auto h = static_cast<uint32_t>(i) * 13 + 900;
        const float around = (hash01(h) * 2 - 1) * kPi, up = 0.86f + 0.45f * hash01(h + 1);
        const vec3 root = onSkull(around, up, 0.003f), knot = kChin + vec3(0, 0.226f, -0.052f);
        const float tone = 0.72f + 0.45f * hash01(h + 2);
        const vec3 n = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f));
        strand(w, {root - n * 0.004f, over(glm::mix(root, knot, 0.35f), 0.006f), over(glm::mix(root, knot, 0.7f), 0.009f), knot}, broad(w, 0.0085f), 0.36f, n, vec3(0.80f) * tone, vec3(0.96f) * tone, hairy(), 0.4f);
    }
    const vec3 knot = kChin + vec3(0, 0.226f, -0.052f);
    bead(w, knot, {0.0165f, 0.012f, 0.0165f}, on(Head, Head, 1, Stuff::Hide));
    for (int i = 0; i < locks(w, 46); ++i) {
        const auto h = static_cast<uint32_t>(i) * 17 + 1200;
        const float a = hash01(h) * 2 * kPi, r = hash01(h + 1);
        const vec3 out(std::cos(a) * r, 0.9f, std::sin(a) * r - 0.55f);
        const float tone = 0.75f + 0.5f * hash01(h + 2), len = 0.055f + 0.05f * hash01(h + 3);
        strand(w, {knot, knot + out * len * 0.5f + vec3(0, 0.006f, 0), knot + out * len + vec3(0, -0.022f, -0.028f), knot + out * len * 1.15f + vec3(0, -0.062f, -0.045f)}, broad(w, 0.0085f), 0.36f, {0, 0.3f, 1}, vec3(0.76f) * tone, vec3(1.05f) * tone, hairy(), 0.2f);
    }
    strand(w, {knot + vec3(-0.052f, -0.004f, 0.004f), knot, knot + vec3(0.056f, 0.012f, -0.002f)}, 0.0046f, 1, {0, 1, 0}, vec3(0.9f), vec3(1.1f), on(Head, Head, 1, Stuff::Bone), 0.7f);
}

void ropes(Work& w) {       // long matted ropes, some ringed with bone
    scalp(w, 0.170f, 0.004f);
    for (int i = 0; i < 60; ++i) {
        const auto h = static_cast<uint32_t>(i) * 19 + 1500;
        const bool crown = i % 2 == 0;          // these grow from a whorl and lie on the skull before they fall, the others come out from under them
        const float around = (static_cast<float>(i) / 59 * 2 - 1) * 3.05f, up = crown ? 0.98f + 0.14f * hash01(h + 4) : i % 4 == 1 ? 0.58f : 0.16f;
        if (std::abs(around) < 1.05f && up < 0.9f) continue;
        const vec3 root = onSkull(around, up), out = glm::normalize(vec3(root.x, 0, root.z + 0.01f));
        const float len = 0.17f + 0.09f * hash01(h), tone = 0.76f + 0.4f * hash01(h + 1);
        vec3 swing(out.x * 0.035f, 0, std::min(out.z, 0.0f) * 0.045f - 0.03f);
        if (std::abs(around) < 1.4f) swing.z -= 0.075f, swing.x += root.x > 0 ? 0.028f : -0.028f;
        const vec3 a = root + swing * 0.6f + vec3(0, 0.010f, 0), b = root + swing * 1.2f - vec3(0, len * 0.48f, 0), c = root + swing * 1.35f - vec3(0, len, 0) + (vec3(hash01(h + 2), 0, hash01(h + 3)) - 0.5f) * 0.025f;
        std::vector<vec3> pts{root - out * 0.010f + vec3(0, 0.012f, 0), root + swing * 0.30f - vec3(0, 0.012f, 0), b - swing * 0.25f, c};
        if (crown) pts = {onSkull(around, 1.50f, -0.003f), onSkull(around, 1.32f, 0.0075f), onSkull(around, up, 0.0095f), glm::mix(root, a, 0.75f) + out * 0.006f, b, c};
        strand(w, pts, 0.0086f, 0.95f, out, vec3(0.74f) * tone, vec3(1.02f) * tone, hairy(), 0.62f, 6);
        if (i % 4 == 1) bead(w, glm::mix(b, c, 0.35f), {0.0105f, 0.0075f, 0.0105f}, hairy(i % 8 == 1 ? Stuff::Bone : Stuff::Pigment));
    }
}

// One half of the hair, combed from the parting down over the ear and gathered behind it.
void parted(Work& w, float s) {
    const Clay bone = cranium();
    const int n = locks(w, 46);
    for (int i = 0; i < n; ++i) {
        const auto h = static_cast<uint32_t>(i) * 23 + 1800;
        const float t = (static_cast<float>(i) + hash01(h)) / static_cast<float>(n), tone = 0.82f + 0.32f * hash01(h + 1);
        const vec3 part = onSkull(glm::mix(0.0f, kPi, t), glm::mix(0.72f, 1.5f, std::sin(t * kPi)) * (t > 0.6f ? 1.4f - 0.9f * t : 1.0f)) + vec3(s * 0.003f, 0.002f, 0), gather = kChin + vec3(s * 0.066f, 0.052f, -0.026f);
        std::vector<vec3> pts{part};
        for (int k = 1; k < 7; ++k) pts.push_back(over(glm::mix(part, gather, static_cast<float>(k) / 7), (w.close ? 0.0095f : 0.0130f) + 0.0035f * hash01(h + 2)));
        for (int k = 0; k < 6; ++k)          // or the temples show through
            for (vec3& p : pts) p += glm::normalize(p - kChin - vec3(0, 0.12f, -0.02f)) * std::max(0.0f, (w.close ? 0.0085f : 0.0115f) - bone.dist(p)) * step01(0.060f, 0.100f, p.y - kChin.y);
        pts.push_back(gather);
        strand(w, pts, broad(w, 0.0110f), 0.34f, glm::normalize(pts[3] - kChin - vec3(0, 0.12f, -0.02f)), vec3(0.80f) * tone, vec3(0.98f) * tone, hairy(), 0.6f);
    }
}

void braids(Work& w) {      // parted in the middle, two heavy plaits over the breast
    scalp(w, 0.187f, 0.003f, 0, 0.0f, 0.088f, {0, 0.040f, -0.090f});
    for (float s : {-1.0f, 1.0f}) {
        parted(w, s);
        braid(w, {kChin + vec3(s * 0.066f, 0.050f, -0.024f), kChin + vec3(s * 0.070f, -0.010f, 0.000f), kChin + vec3(s * 0.068f, -0.060f, 0.044f), kChin + vec3(s * 0.064f, -0.095f, 0.060f), kChin + vec3(s * 0.066f, -0.140f, 0.066f)}, 0.0125f, 1.0f);
        bead(w, kChin + vec3(s * 0.067f, 0.044f, -0.022f), {0.0145f, 0.008f, 0.0145f}, on(Head, Head, 1, Stuff::Pigment));
    }
}

void loose(Work& w) {       // a wild fall of hair to the ribs, one side held by a comb of bone
    scalp(w, 0.187f, 0.003f, 0, 0.0f, 0.088f, {0, 0.040f, -0.090f});
    for (float s : {-1.0f, 1.0f}) parted(w, s);
    for (int i = 0; i < locks(w, 190); ++i) {
        const auto h = static_cast<uint32_t>(i) * 29 + 2100;
        const float n = static_cast<float>(i), around = (glm::fract(n * 0.7549f) * 2 - 1) * kPi, up = 0.02f + 1.45f * glm::fract(n * 0.5698f + 0.1f * hash01(h));      // spread evenly, or the scalp shows
        if (std::abs(around) < 0.62f && up < 0.80f) continue;
        const vec3 root = onSkull(around, up);
        const float side = root.x > 0.004f ? 1.0f : -1.0f, ahead = step01(1.9f, 0.9f, std::abs(around));
        lockFrom(w, root, glm::normalize(vec3(side * (0.55f + 0.5f * ahead) + root.x * 5, -0.55f, -0.62f - 0.3f * ahead)), 0.085f + 0.03f * hash01(h + 2), 0.10f + 0.11f * hash01(h + 4), broad(w, 0.0095f), h + 5);
    }
    for (int i = 0; i < 6; ++i) {
        const vec3 p = onSkull(1.25f + 0.07f * static_cast<float>(i), 0.62f, 0.010f);
        strand(w, {p + vec3(0.004f, 0.016f, 0), p, p + vec3(0.002f, -0.020f, -0.004f)}, 0.0028f, 1, {1, 0, 0}, vec3(1.05f), vec3(0.9f), on(Head, Head, 1, Stuff::Bone));
    }
}

// The point of this clay nearest to p, lifted off it.
vec3 onto(const Clay& c, vec3 p, float lift, vec3* normal = nullptr) {
    vec3 n(0, 0, 1);
    for (int i = 0; i < 4; ++i) {
        constexpr float h = 0.0012f;
        const float d = c.dist(p);
        n = vec3(c.dist(p + vec3(h, 0, 0)) - d, c.dist(p + vec3(0, h, 0)) - d, c.dist(p + vec3(0, 0, h)) - d);
        n = glm::length(n) > 1e-7f ? glm::normalize(n) : vec3(0, 0, 1);
        p -= n * (d - lift);
    }
    if (normal) *normal = n;
    return p;
}

void mop(Work& w) {         // a child's: it grows from the whorl at the crown in every direction, falls over the forehead, and no comb has ever been through it
    scalp(w, 0.170f, 0.003f, 0, 0.0f, 0.050f, {0.012f, 0.205f, -0.050f});
    const vec3 whorl = kChin + vec3(0.012f, 0.207f, -0.045f);
    const Clay bone = cranium();
    const int n = locks(w, w.close ? 170 : 130);
    for (int i = 0; i < n; ++i) {
        const auto h = static_cast<uint32_t>(i) * 31 + 2500;
        const float k = static_cast<float>(i), around = (glm::fract(k * 0.7549f) * 2 - 1) * kPi, ahead = std::abs(around);
        const float low = ahead < 0.80f ? 0.42f : ahead < 1.45f ? 0.18f : ahead < 1.9f ? 0.0f : -0.95f;      // above the brow, before the ear, behind it, down to the nape
        const vec3 root = onto(bone, onSkull(around, std::asin(glm::mix(low, 0.99f, glm::fract(k * 0.5698f + 0.03f * hash01(h))))), 0.003f), up = glm::normalize(root - kChin - vec3(0, 0.12f, -0.02f)), away = root - whorl;
        vec3 flow = glm::normalize(away - up * glm::dot(away, up) + vec3(0, -0.004f, 0));
        flow = glm::normalize(flow + glm::cross(up, flow) * (0.25f + 1.5f * (hash01(h + 1) - 0.5f)));
        float length = 0.048f + 0.036f * hash01(h + 2);
        if (ahead < 1.0f) length = std::min(length, std::max(root.y - kChin.y - 0.133f - 0.018f * hash01(h + 3), 0.012f) / std::max(-flow.y, 0.3f));        // out of the eyes
        const float cocky = hash01(h + 4), out = 0.007f + 0.030f * cocky * cocky * cocky, tone = 0.78f + 0.40f * hash01(h + 5);
        const vec3 curl = glm::cross(up, flow) * 0.012f * (hash01(h + 7) - 0.5f);
        strand(w, {root - up * 0.005f, onto(bone, root + flow * length * 0.35f, 0.0060f + 0.004f * hash01(h + 6)), onto(bone, root + flow * length * 0.70f + curl, 0.0070f + 0.5f * out), onto(bone, root + flow * length - curl, out) - vec3(0, 0.004f, 0)},
               broad(w, 0.0084f), 0.42f, up, vec3(0.40f) * tone, vec3(0.64f) * tone, hairy(), 0.08f);
    }
}

// It grows from the ears down over the jaw and round the mouth: a dark ground that thins out towards the cheek, and locks over that.
void beard(Work& w, bool full) {
    const Clay flesh = face(kBroad);
    const auto edge = [](vec3 q) {          // more than 0 where it grows
        const float ax = std::abs(q.x), cheek = ax < 0.0245f ? 0.0290f : 0.0400f + (ax - 0.0245f) * 1.30f - 0.004f * std::sin((ax - 0.0245f) * 90.0f);
        const float below = cheek - q.y, lip = std::min(q.y - 0.0480f, 0.0590f - q.y - 0.10f * ax) + (ax < 0.029f ? 0.0f : -0.02f), beside = std::min({0.0320f - ax, ax - 0.0245f, 0.0560f - q.y});
        return std::min(std::max({below, lip, beside}), (q.z + 0.018f + 0.25f * (q.y - 0.03f)) * 0.8f);
    };
    const auto ground = [](Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.ink = 0.25f; };
    engine::cover(w.s, flesh, kChin + vec3(-0.080f, -0.030f, -0.040f), kChin + vec3(0.080f, 0.100f, 0.100f), w.close ? 0.0030f : w.tiny ? 0.0100f : 0.0062f,
        [&](vec3 p, float d) {
            const vec3 q = p - kChin;
            const float in = edge(q);
            return std::max(d - (full ? 0.0026f : 0.0020f) * step01(0.0f, 0.020f, in), -in - 0.001f);
        },
        [&](vec3 p, vec3 n, Paint& a) {
            const vec3 q = p - kChin, way(q.x * 2.0f, -1, 0.10f);
            ground(a), a.color = vec3(0.74f), a.comb = way - n * glm::dot(way, n), a.bald = step01(0.013f, 0.0005f, edge(q));
        });
    const auto paint = [](vec3, vec3, Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.ink = 0.25f; };
    const int many = (full ? 420 : 330) * (w.close ? 260 : w.tiny ? 10 : 45) / 100;
    for (int i = 0; i < many; ++i) {
        const auto h = static_cast<uint32_t>(i) * 37 + 3000;
        const float t = hash01(h) * 2 - 1, a = t * (1.25f - 0.25f * std::abs(t)), s = std::abs(a);          // from ear to ear, thicker at the sides, where there is more to cover
        const vec3 guess = kChin + vec3(a * 0.066f, glm::mix(-0.008f, 0.052f, hash01(h + 1)) + 0.040f * s * s, 0.075f - 0.085f * s * s);
        vec3 n;
        const vec3 root = onto(flesh, guess, 0.0015f, &n), q = root - kChin;
        const float in = edge(q);
        if (in < 0.0035f) continue;
        const float len = (full ? glm::mix(0.066f, 0.030f, s) : glm::mix(0.024f, 0.019f, s)) * (0.75f + 0.5f * hash01(h + 2)) * step01(0.0f, 0.016f, in), tone = 0.82f + 0.36f * hash01(h + 3);
        const float inward = 1 - step01(0.35f, 0.75f, s);        // beside the ears it hangs straight, or it would grow into the cheek
        const vec3 flow = glm::normalize(vec3(-q.x * (full ? 4.0f : 1.0f) * inward, -1, full ? 0.05f : 0.10f) + n * glm::mix(0.72f, 0.45f, inward) + (vec3(hash01(h + 4), hash01(h + 5), hash01(h + 6)) - 0.5f) * 0.70f);
        const vec3 low = glm::normalize(vec3(-q.x * (full ? 7.0f : 3.0f) * inward, -1, -0.05f) + n * 0.25f * (1 - inward));
        strand(w, {root - n * 0.002f, root + flow * len * 0.34f + n * 0.0035f, root + flow * len * 0.55f + low * len * 0.22f, root + flow * len * 0.62f + low * len * 0.50f},
               w.close ? 0.0025f : w.tiny ? 0.0115f : 0.0066f, 0.34f, n, vec3(0.74f) * tone, vec3(0.98f) * tone, paint, 0.04f, 3);
    }
    for (float s : {-1.0f, 1.0f})       // moustache
        for (int i = 0; i < (w.close ? 60 : w.tiny ? 2 : 9); ++i) {
            const auto h = static_cast<uint32_t>(i) * 41 + 3700;
            const float t = (static_cast<float>(i) + 0.5f) / (w.close ? 60.0f : w.tiny ? 2.0f : 9.0f), tone = 0.80f + 0.35f * hash01(h), x = glm::mix(0.0010f, 0.0240f, t);
            vec3 n;
            const vec3 root = onto(flesh, kChin + vec3(s * x, 0.0560f - 0.0045f * t + 0.0030f * (hash01(h + 1) - 0.5f), 0.080f), 0.0010f, &n);
            const vec3 mid = onto(flesh, kChin + vec3(s * (x + 0.0070f), 0.0480f - 0.0030f * t, 0.078f), 0.0035f), end = onto(flesh, kChin + vec3(s * (x * 0.6f + 0.0200f), (full ? 0.0330f : 0.0420f) - 0.0060f * t, 0.070f), 0.0030f);
            strand(w, {root - n * 0.001f, mid, end}, w.close ? 0.0016f : w.tiny ? 0.0090f : 0.0048f, 0.36f, n, vec3(0.78f) * tone, vec3(0.98f) * tone, paint, 0.2f, 4);
        }
    if (full && !w.tiny) braid(w, {kChin + vec3(0, -0.034f, 0.056f), kChin + vec3(0, -0.066f, 0.060f), kChin + vec3(0, -0.096f, 0.058f)}, 0.0085f, 0.95f);
}

// Brows of single hairs, rising from the nose and laid over towards the temple.
void eyebrows(Work& w, const Features& f, const Clay& c) {
    const auto paint = [](vec3, vec3, Paint& a) { bind(a, Head, Head, 1), a.stuff = static_cast<int>(Stuff::Hair), a.ink = 0; };
    const float heavy = f.young() ? 1.05f : f.man ? 0.95f + 0.62f * f.brow : 0.75f + 0.62f * f.brow, lift = f.man ? 0.0012f : f.young() ? 0.0062f : 0.0046f;
    const int n = w.close ? 90 : w.tiny ? 3 : 8;
    for (float s : {-1.0f, 1.0f})
        for (int i = 0; i < n; ++i) {
            const auto h = static_cast<uint32_t>(i) * 53 + 4100;
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n), row = w.close ? (hash01(h) - 0.5f) * 0.0050f * (1 - 0.7f * t) * heavy : 0.0f;
            const auto along = [&](float k) {
                k = std::min(k, 1.12f);
                return kChin + vec3(s * glm::mix(0.0095f, 0.0510f, k), 0.1168f + lift - (f.man ? 0.0036f : f.young() ? -0.0022f : 0.0010f) * std::max(1 - 2.2f * k, 0.0f) + 0.0105f * std::sin(k * 2.25f) - 0.0040f * f.slant * -0.2f * k + 0.0012f, glm::mix(0.0705f, 0.0415f, k * k * (0.55f + 0.45f * k)) + 0.0028f * f.brow);
            };
            const float len = w.close ? 0.23f : 1.15f / static_cast<float>(n);
            const vec3 a = onto(c, along(t) + vec3(0, row - 0.0008f, 0), 0.0002f), b = onto(c, along(t + len * 0.55f) + vec3(0, row * 0.7f + 0.0010f * (1 - t), 0), 0.0012f), e = onto(c, along(t + len) + vec3(0, row * 0.4f, 0), 0.0005f);
            const float tone = 0.80f + 0.3f * hash01(h + 1);
            strand(w, {a, b, e}, (w.close ? 0.0011f : w.tiny ? 0.0042f : 0.0034f) * heavy, 0.30f, {s * (0.2f + 0.5f * t), 0.25f, 1}, vec3(0.58f) * tone, vec3(0.72f) * tone, paint, 0.1f, 3);
        }
}

// Lays the skin between two corners anew, much finer.
void finer(Work& w, vec3 lo, vec3 hi, const Clay& c, const engine::Shape& shape, const engine::Painter& paint) {
    const auto within = [&](uint32_t k) { return glm::all(glm::greaterThan(w.s.v[k].pos, lo + 0.0030f)) && glm::all(glm::lessThan(w.s.v[k].pos, hi - 0.0030f)); };
    size_t kept = 0;
    for (size_t t = 0; t + 2 < w.s.i.size(); t += 3) {
        if (within(w.s.i[t]) && within(w.s.i[t + 1]) && within(w.s.i[t + 2])) continue;
        for (size_t k = 0; k < 3; ++k) w.s.i[kept++] = w.s.i[t + k];
    }
    w.s.i.resize(kept);
    engine::cover(w.s, c, lo, hi, 0.0010f, shape, paint);
}

// In a portrait one looks between the lips, and behind them are teeth, a tongue and the dark. person.frag leaves out the skin that is stretched from one
// lip to the other when the jaw drops.
void mouth(Work& w, bool small) {
    const auto made = [](int bone, Stuff m, vec3 color) { return [=](vec3, vec3, Paint& a) { bind(a, bone, bone, 1), a.stuff = static_cast<int>(m), a.color = color, a.ink = 0; }; };
    bead(w, kChin + vec3(0, 0.0405f, 0.0490f), {small ? 0.0185f : 0.0250f, 0.0150f, 0.0120f}, made(Head, Stuff::Wet, {0.085f, 0.022f, 0.020f}));
    bead(w, kChin + vec3(0, 0.0335f, 0.0545f), {0.0130f, 0.0050f, 0.0100f}, made(JawBone, Stuff::Wet, {0.44f, 0.15f, 0.12f}));
    const auto tooth = [&](vec3 at, vec3 half, const engine::Painter& as) {         // blunt: a bead pressed square
        const size_t from = w.s.v.size();
        bead(w, at, half, as);
        for (size_t k = from; k < w.s.v.size(); ++k) {
            const vec3 q = (w.s.v[k].pos - at) / half;
            w.s.v[k].pos = at + glm::sign(q) * glm::pow(glm::abs(q), vec3(0.42f, 0.36f, 0.75f)) * half;
        }
    };
    for (int i = small ? -3 : -4; i < (small ? 3 : 4); ++i) {
        const float x = (static_cast<float>(i) + 0.5f) * 0.0045f, back = 19 * x * x, big = std::abs(x) < 0.004f ? 1.12f : std::abs(std::abs(x) - 0.0112f) < 0.001f ? 1.10f : 0.95f;     // the middle ones and the eye teeth are longer
        tooth(kChin + vec3(x, 0.0422f, 0.0662f - back), vec3(0.00215f, 0.0044f * big, 0.0019f), made(Head, Stuff::Bone, vec3(1.0f, 0.96f, 0.86f)));
        tooth(kChin + vec3(x * 0.92f, 0.0374f, 0.0640f - back), vec3(0.00198f, 0.0031f, 0.0017f), made(JawBone, Stuff::Bone, vec3(0.94f, 0.88f, 0.76f)));
    }
}

// The upper lids of a portrait slide out from under the fold and down over the ball of the eye. The skin above them stays where it is.
void eyelids(Work& w, const Features& f) {
    constexpr int kAcross = 28, kUp = 14;
    constexpr float wide = 0.0184f, round = kEyeball + 0.0009f;
    for (const float side : {1.0f, -1.0f}) {
        const uint32_t base = static_cast<uint32_t>(w.s.v.size());
        for (int i = 0; i <= kAcross; ++i) {
            const float x = -0.0172f + 0.0350f * static_cast<float>(i) / kAcross, ring = round * std::sqrt(1 - x * x / (wide * wide));
            const float rim = -lids({x, 0}, f).above, from = std::asin(std::clamp((rim - 0.0011f) / ring, -0.9f, 0.9f));
            for (int k = 0; k <= kUp; ++k) {
                const float up = from + (k < 2 ? 0 : k == 2 ? 0.105f : 0.115f + 1.72f * std::pow(static_cast<float>(k - 3) / (kUp - 3), 1.5f)), r = k == 0 ? ring - 0.0016f : ring;       // its edge has some thickness
                engine::SkinVertex v{};
                const vec3 q(x, std::sin(up) * r, std::cos(up) * r);
                Paint a;
                bind(a, side > 0 ? LidL : LidR, Head, 1), a.stuff = static_cast<int>(Stuff::Skin), a.ink = 0;
                a.color = k < 3 ? vec3(0.055f, 0.035f, 0.030f) : glm::mix(vec3(0.84f, 0.70f, 0.67f), vec3(0.96f, 0.86f, 0.83f), step01(0.0f, 0.5f, up - from));
                v = engine::pack(kChin + (kEye + q) * vec3(side, 1, 1), glm::normalize(q / vec3(wide * wide, round * round, round * round)) * vec3(side, 1, 1), a, 0.80f);
                w.s.v.push_back(v);
            }
        }
        for (uint32_t i = 0; i < kAcross; ++i)
            for (uint32_t k = 0; k < kUp; ++k) {
                const uint32_t a = base + i * (kUp + 1) + k, b = a + kUp + 1;
                const uint32_t left[6] = {a, b, a + 1, b, b + 1, a + 1}, right[6] = {a, a + 1, b, b, a + 1, b + 1};
                w.s.i.insert(w.s.i.end(), side > 0 ? left : right, (side > 0 ? left : right) + 6);
            }
    }
}

void head(Work& w, const Features& f) {
    const Clay c = face(f);
    const auto near = [](vec3 p) { const vec3 q = p - kChin; return vec3(std::abs(q.x), q.y, q.z) - kEye; };       // from the middle of the nearer eye
    const engine::Shape shape = [&](vec3 p, float d) {
        const vec3 e = near(p);
        if (e.z < 0 || std::abs(e.x) > 0.026f || std::abs(e.y) > 0.021f) return d;
        const Lids l = lids(vec2(e), f);
        const float fold = (l.above - 0.0046f) / 0.0014f;
        d += (f.young() ? 0.0006f : 0.0013f) * std::exp(-fold * fold) * step01(0.0205f, 0.012f, std::abs(e.x));         // the crease above
        return std::max(d, -std::max(l.slit, kEyeball - 0.0011f - glm::length(e)));
    };
    const engine::Painter paint = [&](vec3 p, vec3, Paint& a) {
        const vec3 q = p - kChin, e = near(p);
        bind(a, Head, Head, 1), a.ink = 0.45f * step01(0.070f, 0.050f, q.z);           // no line round the nose
        const float ax = std::abs(q.x), blood = std::exp(-glm::dot(vec3(ax, q.y, q.z) - vec3(0.038f, 0.066f, 0.046f), vec3(ax, q.y, q.z) - vec3(0.038f, 0.066f, 0.046f)) / 0.00034f);
        a.color *= glm::mix(vec3(1), vec3(1.10f, 0.88f, 0.84f), blood * (f.man ? 0.55f : 0.85f));
        const float hollow = std::exp(-glm::dot(e, e) / 0.00052f);
        a.color *= glm::mix(vec3(1), vec3(0.84f, 0.76f, 0.75f), hollow * (0.55f + 0.25f * std::max(f.age - 1, 0.0f)));
        if (f.man) a.color *= glm::mix(vec3(1), vec3(0.84f, 0.84f, 0.88f), step01(0.062f, 0.046f, q.y - 0.35f * std::max(ax - 0.030f, 0.0f)) * step01(-0.03f, 0.0f, q.z) * 0.75f);     // where the beard comes through
        if (e.z > 0 && std::abs(e.x) < 0.024f && std::abs(e.y) < 0.019f) {                  // lashes, and the wet rims
            const Lids l = lids(vec2(e), f);
            const float rim = step01(0.0030f, 0.0008f, l.slit) * (w.close && e.y > 0.0005f ? 0.55f : 1.0f);     // in a portrait the lashes are on the lid itself
            a.color = glm::mix(a.color, e.y > 0.0005f ? vec3(0.06f, 0.04f, 0.035f) : vec3(0.52f, 0.33f, 0.30f), rim * (e.y > 0.0005f ? 0.92f : 0.60f));
            if (l.above > -0.001f && l.above < 0.0060f) bind(a, p.x > 0 ? LidL : LidR, Head, (w.close ? 0.10f : 0.7f) * step01(0.0060f, 0.0010f, l.above) * step01(0.022f, 0.012f, std::abs(e.x)));
        }
    };
    engine::cover(w.s, c, kChin + vec3(-0.095f, -0.030f, -0.12f), kChin + vec3(0.095f, 0.225f, 0.115f), w.close ? 0.0029f : w.tiny ? 0.0088f : 0.0054f, shape, paint);
    if (w.close) {
        finer(w, kChin + vec3(-0.0335f, 0.0265f, 0.0440f), kChin + vec3(0.0335f, 0.0545f, 0.0860f), c, shape, paint), mouth(w, f.young());
        for (const float side : {-1.0f, 1.0f}) {
            const vec3 a = kEye * vec3(side, 1, 1) - vec3(0.0225f, 0.0130f, 0), b = kEye * vec3(side, 1, 1) + vec3(0.0225f, 0.0190f, 0.0230f);
            finer(w, kChin + a, kChin + b, c, shape, paint);
        }
        eyelids(w, f);
    }
    for (float s : {-1.0f, 1.0f}) bead(w, kChin + kEye * vec3(s, 1, 1), vec3(kEyeball), on(Head, Head, 1, Stuff::Eye, 0));
    eyebrows(w, f, c);
}

void flesh(Work& w, Build b) {
    const Clay c = body(b);
    const float cell = w.close ? 0.0046f : w.tiny ? 0.0145f : 0.0100f;
    const Rest r = restOf(b);
    engine::cover(w.s, c, {-0.40f, 0.04f, -0.16f}, {0.40f, 0.99f, 0.16f}, cell, {}, [&](vec3 p, vec3, Paint& a) { ribs(p, a, r, of(b).limb); });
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
        case Wear::FaceSage: head(w, kSage); break;
        case Wear::FaceCrone: head(w, kCrone); break;
        case Wear::ManGarb: garbMan(w); break;
        case Wear::WomanGarb: garbWoman(w, false); break;
        case Wear::ChildGarb: garbWoman(w, true); break;
        case Wear::ManShoes: boots(w, Build::Man, false); break;
        case Wear::WomanShoes: boots(w, Build::Woman, false); break;
        case Wear::ChildShoes: boots(w, Build::Child, false); break;
        case Wear::ManBoots: boots(w, Build::Man, true); break;
        case Wear::WomanBoots: boots(w, Build::Woman, true); break;
        case Wear::ChildBoots: boots(w, Build::Child, true); break;
        case Wear::ManLegs: leggings(w, Build::Man); break;
        case Wear::WomanLegs: leggings(w, Build::Woman); break;
        case Wear::ChildLegs: leggings(w, Build::Child); break;
        case Wear::ManShirt: shirt(w, Build::Man); break;
        case Wear::WomanShirt: shirt(w, Build::Woman); break;
        case Wear::ChildShirt: shirt(w, Build::Child); break;
        case Wear::ManCoat: coat(w, Build::Man); break;
        case Wear::WomanCoat: coat(w, Build::Woman); break;
        case Wear::ChildCoat: coat(w, Build::Child); break;
        case Wear::Hood: hood(w, true); break;
        case Wear::Cowl: hood(w, false); break;
        case Wear::ManIvory: ivory(w, Build::Man); break;
        case Wear::WomanIvory: ivory(w, Build::Woman); break;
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
        default: sculptBeast(w, id); break;
    }
    if (id < Wear::Deer) {
        const auto k = static_cast<int>(id);
        const auto among = [&](Wear a, Wear b) { return k >= static_cast<int>(a) && k <= static_cast<int>(b); };
        const auto third = [&](Wear man) { return static_cast<Build>((k - static_cast<int>(man)) % 3); };
        if (id <= Wear::ChildBody) articulate(w.s, third(Wear::ManBody), Fit::Snug);
        else if (among(Wear::ManGarb, Wear::ChildCoat)) articulate(w.s, third(Wear::ManGarb), Fit::Snug);
        else if (among(Wear::ManIvory, Wear::WomanIvory)) articulate(w.s, id == Wear::ManIvory ? Build::Man : Build::Woman, Fit::Snug);
        else articulate(w.s, id == Wear::FaceChild ? Build::Child : Build::Man, among(Wear::FaceHawk, Wear::FaceCrone) || among(Wear::BeardLong, Wear::BeardShort) ? Fit::Face : Fit::Loose);
    }
    // every face looks outwards, whichever way it was wound
    for (size_t i = 0; i + 2 < w.s.i.size(); i += 3) {
        const auto &a = w.s.v[w.s.i[i]], &b = w.s.v[w.s.i[i + 1]], &c = w.s.v[w.s.i[i + 2]];
        const vec3 n = vec3(a.normal[0], a.normal[1], a.normal[2]) + vec3(b.normal[0], b.normal[1], b.normal[2]) + vec3(c.normal[0], c.normal[1], c.normal[2]);
        if (glm::dot(glm::cross(b.pos - a.pos, c.pos - a.pos), n) < 0) std::swap(w.s.i[i + 1], w.s.i[i + 2]);
    }
}
}  // namespace

namespace {
// A portrait ends at the breast: what hangs from the hips and the legs is thrown away again.
void bust(Skin& s) {
    const auto low = [&](uint32_t k) {
        const engine::SkinVertex& v = s.v[k];
        const int bone = v.bone[2] > 127 ? v.bone[0] : v.bone[1];
        return v.pos.y < 0.60f && (bone == Pelvis || bone == Belly || bone == Chest || bone == CapeTop || bone == CapeTail || bone == Apron || (bone >= ThighR && bone <= ToeL));
    };
    std::vector<uint32_t> now(s.v.size(), ~0u), indices;
    std::vector<engine::SkinVertex> kept;
    for (size_t t = 0; t + 2 < s.i.size(); t += 3) {
        if (low(s.i[t]) && low(s.i[t + 1]) && low(s.i[t + 2])) continue;
        for (size_t k = t; k < t + 3; ++k) {
            uint32_t& to = now[s.i[k]];
            if (to == ~0u) to = static_cast<uint32_t>(kept.size()), kept.push_back(s.v[s.i[k]]);
            indices.push_back(to);
        }
    }
    s.v = std::move(kept), s.i = std::move(indices);
}
}  // namespace

Figures sculptFigures(Fine fine) {
    constexpr size_t N = static_cast<size_t>(Wear::Count);
    std::vector<Work> parts(N * (fine != Fine::None ? Figures::kLevels : Figures::kLevels - 1));
    const auto left = [&](size_t i) {           // below the edge of a portrait, or not of this kind
        const auto w = static_cast<Wear>(i % N);
        if (i < N * 2 || fine == Fine::All) return false;
        return fine == Fine::Heads ? w < Wear::FaceHawk || w > Wear::FaceCrone : (w >= Wear::ManShoes && w <= Wear::ChildLegs) || w >= Wear::Deer;
    };
    std::vector<std::vector<engine::SkinVertex>> hairs(N);
    engine::manyHands(parts.size(), [&](size_t i) {
        if (left(i)) return;
        parts[i].tiny = i < N, parts[i].close = i >= N * 2;
        sculpt(parts[i], static_cast<Wear>(i % N));
        if (parts[i].close && fine == Fine::Busts) bust(parts[i].s);
        if (i / N == 1) hairs[i % N] = growFuzz(parts[i].s, static_cast<uint32_t>(i));
    });

    Figures f;
    for (size_t i = 0; i < parts.size(); ++i) {
        const Skin& s = parts[i].s;
        if (left(i)) { f.levels[2].range[i % N] = f.levels[1].range[i % N]; continue; }
        f.levels[i / N].range[i % N] = {static_cast<uint32_t>(f.indices.size()), static_cast<uint32_t>(s.i.size())};
        const auto base = static_cast<uint32_t>(f.vertices.size());
        f.vertices.insert(f.vertices.end(), s.v.begin(), s.v.end());
        for (uint32_t k : s.i) f.indices.push_back(base + k);
    }
    if (fine == Fine::None) f.levels[2] = f.levels[1];
    for (size_t i = 0; i < N; ++i) {
        f.coat[i] = {static_cast<uint32_t>(f.fuzz.size()), static_cast<uint32_t>(hairs[i].size())};
        f.fuzz.insert(f.fuzz.end(), hairs[i].begin(), hairs[i].end());
    }
    for (int b = 0; b < static_cast<int>(Build::Count); ++b) {
        const auto rest = restFrames(static_cast<Build>(b));
        for (size_t k = 0; k < rest.size(); ++k) f.unrest[b][k] = glm::inverse(rest[k]);
    }
    return f;
}

}  // namespace game
