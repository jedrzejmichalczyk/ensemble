// The beasts, after their bones and the pictures their hunters left: the reindeer's white throat, the ruff of the wolf,
// the lion without a mane, the steep brow of the cave bear, the mammoth's two humps, sloping back and winding tusks.
#include "game/creature.h"
#include <algorithm>
#include <glm/gtc/constants.hpp>
#include "game/workshop.h"

namespace game {
using namespace joint;

namespace {
constexpr float kPi = glm::pi<float>();
constexpr int kPelt = static_cast<int>(Stuff::Pelt), kShag = static_cast<int>(Stuff::Shag), kWet = static_cast<int>(Stuff::Wet);
const vec3 kHide(1), kMouth(0.30f, 0.06f, 0.05f), kBlack(0.05f);   // masses are plain hide unless they say otherwise

vec3 curve(const std::vector<vec3>& p, float t) {       // through all the points; t counts them
    const auto n = static_cast<int>(p.size());
    const int i = std::clamp(static_cast<int>(t), 0, n - 2);
    const auto at = [&](int k) { return p[static_cast<size_t>(std::clamp(k, 0, n - 1))]; };
    const float f = t - static_cast<float>(i);
    const vec3 a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
    return 0.5f * (2.0f * b + (c - a) * f + (2.0f * a - 5.0f * b + 4.0f * c - d) * f * f + (3.0f * b - a - 3.0f * c + d) * f * f * f);
}

// Antlers, tusks, claws.
void horn(Work& w, const std::vector<vec3>& pts, const std::vector<float>& r, int bone, vec3 root, vec3 tip, Stuff stuff = Stuff::Bone) {
    const int steps = w.close ? 6 : w.tiny ? 2 : 3, n = static_cast<int>(pts.size() - 1) * steps;
    Lock l;
    l.sides = w.close ? 9 : w.tiny ? 4 : 6, l.thick = 1, l.root = root, l.tip = tip;
    for (int i = 0; i <= n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const auto k = std::min(static_cast<size_t>(t), pts.size() - 2);
        l.spine.push_back(curve(pts, t));
        l.widths.push_back(std::max(glm::mix(r[k], r[k + 1], t - static_cast<float>(k)), 0.0008f) * (w.tiny ? 1.15f : 1.0f));
    }
    const vec3 way = glm::normalize(l.spine.back() - l.spine.front());
    l.lie = std::abs(way.y) < 0.8f ? vec3(0.1f, 1, 0.1f) : vec3(0.2f, 0.1f, 1);
    engine::addLock(w.s, l, [=](vec3, vec3, Paint& p) { bind(p, bone, bone, 1), p.stuff = static_cast<int>(stuff), p.ink = 0.7f; });
}

// Fur in the colour of the hide it grows from. `comb` says which way it lies at a spot and, by its length, how long it is there.
void coat(Work& w, size_t from, size_t count, float width, uint32_t seed, const std::function<vec3(vec3, vec3)>& comb, float dark = 0.70f, float light = 1.20f) {
    if (w.tiny) count = count * 24 / 100, width *= 2.1f;
    else if (!w.close) count = count * 48 / 100, width *= 1.45f;
    if (!w.close) dark = glm::mix(dark, 1.0f, 0.55f), light = glm::mix(light, 1.0f, 0.65f);        // small, it would only glitter
    uint32_t h = seed * 7001u;
    for (const engine::Spot& at : engine::scatter(w.s, from, count, seed)) {
        h += 11;
        if (at.v.bone[3] != kPelt) continue;
        const vec3 way = comb(at.p, at.n);
        const float full = glm::length(way), len = full * (0.65f + 0.6f * hash01(h));
        if (full < (w.close ? 0.004f : 0.040f)) continue;          // from afar short hair is only a sheen, which the shader sees to
        vec3 dir = glm::normalize(way / full + (vec3(hash01(h + 2), hash01(h + 3), hash01(h + 4)) - 0.5f) * 0.45f);
        dir = glm::normalize(dir - at.n * std::min(0.0f, glm::dot(dir, at.n)) + at.n * 0.10f);
        Lock l;
        l.spine = {at.p - at.n * 0.004f, at.p + dir * len * 0.45f + at.n * len * 0.13f, at.p + dir * len + at.n * len * 0.02f - vec3(0, len * 0.16f, 0)};
        l.width = width * (0.7f + 0.6f * hash01(h + 1)) * std::min(1.0f, 0.5f + full * 8), l.thick = 0.45f, l.lie = at.n, l.sides = w.close ? 4 : 3;
        const vec3 own = vec3(at.v.color[0], at.v.color[1], at.v.color[2]) / 255.0f * (0.86f + 0.28f * hash01(h + 5));
        l.root = own * dark, l.tip = own * light;
        const float inked = w.close ? 0.10f : 0.0f;
        engine::addLock(w.s, l, [&](vec3, vec3, Paint& p) { bind(p, at.v.bone[0], at.v.bone[1], static_cast<float>(at.v.bone[2]) / 255), p.stuff = kShag, p.ink = inked; }, 0.6f);
    }
}

struct Leg { float top, mid, low, shank, foot; };       // how thick at the three joints, below the last, above the foot

void legs(Clay& c, const Anatomy& r, Leg h, Leg f) {
    c.both([&] {
        const auto& H = r.hind;
        c.bone(UpperHindL).melt(h.top * 0.55f).limb(H[0], H[1], h.top, h.mid);
        c.melt(h.top * 0.45f).ball(glm::mix(H[0], H[1], 0.42f) + vec3(0, 0, -h.top * 0.55f), {h.top * 0.60f, h.top * 1.30f, h.top * 0.80f}, {-0.25f, 0, 0});     // the haunch
        c.bone(LowerHindL).melt(h.mid * 0.6f).limb(H[1], H[2], h.mid * 0.95f, h.low);
        c.melt(h.low * 0.9f).limb(glm::mix(H[1], H[2], 0.20f) + vec3(0, 0, -h.mid * 0.50f), H[2] + vec3(0, h.low * 0.5f, -h.low * 0.60f), h.mid * 0.55f, h.low * 0.40f);   // the great tendon
        if (!r.pillars) c.bone(HindFootL).melt(h.low * 0.6f).limb(H[2], H[3] + vec3(0, h.foot * 1.2f, 0), h.shank, h.foot);
        const auto& F = r.fore;
        c.bone(UpperForeL).melt(f.top * 0.6f).limb(F[0], F[1], f.top, f.mid);
        c.melt(f.mid * 0.6f).ball(F[1] + vec3(0, f.mid * 0.2f, -f.mid * 0.55f), vec3(f.mid * 0.6f, f.mid * 0.9f, f.mid * 0.6f));
        c.bone(LowerForeL).melt(f.mid * 0.6f).limb(F[1], F[2], f.mid * 0.95f, f.low);
        c.melt(f.low * 0.6f).ball(F[2] + vec3(0, 0, f.low * 0.18f), vec3(f.low * 1.10f, f.low * 1.35f, f.low));
        if (!r.pillars) c.bone(ForeFootL).melt(f.low * 0.6f).limb(F[2], F[3] + vec3(0, f.foot * 1.2f, 0), f.shank, f.foot);
    });
}

void paws(Clay& c, const Anatomy& r, float size, float ahead) {     // a pad and four toes
    c.both([&] {
        for (const bool hind : {true, false}) {
            const vec3 s = hind ? r.hind[3] : r.fore[3];
            const float k = size * (hind ? 0.88f : 1.0f);
            c.bone(hind ? HindFootL : ForeFootL).melt(k * 0.40f).ball(s + vec3(0, k * 0.55f, ahead * 0.35f), {k * 0.95f, k * 0.62f, k * 1.05f});
            for (int i = 0; i < 4; ++i) {
                const float t = static_cast<float>(i) - 1.5f;
                c.melt(k * 0.14f).ball(s + vec3(t * k * 0.50f, k * 0.36f, ahead + k * (0.32f - 0.17f * std::abs(t))), {k * 0.30f, k * 0.36f, k * 0.50f});
            }
        }
    });
}
void claws(Work& w, const Anatomy& r, float size, float ahead, float length, vec3 color) {
    for (const bool hind : {true, false})
        for (const float side : {1.0f, -1.0f})
            for (int i = 0; i < 4; ++i) {
                const vec3 s = (hind ? r.hind[3] : r.fore[3]) * vec3(side, 1, 1);
                const float k = size * (hind ? 0.88f : 1.0f), t = static_cast<float>(i) - 1.5f, l = length * (hind ? 0.7f : 1.0f);
                const vec3 at = s + vec3(t * k * 0.50f, k * 0.44f, ahead + k * (0.68f - 0.17f * std::abs(t)));
                horn(w, {at, at + vec3(0, -l * 0.10f, l * 0.55f), at + vec3(0, -std::min(l * 0.55f, k * 0.42f), l)}, {k * 0.11f, k * 0.09f, 0.001f}, (hind ? HindFootR : ForeFootR) + (side > 0), color, color * 1.3f);
            }
}

void eyes(Work& w, const Anatomy& r, float size, vec3 iris, bool slit = false) {
    for (const float side : {1.0f, -1.0f}) {
        const vec3 c = r.eye * vec3(side, 1, 1), look = glm::normalize(vec3(side, 0.16f, 0.62f));
        bead(w, c, vec3(size), [=](vec3 p, vec3, Paint& a) {
            const vec3 q = glm::normalize(p - c);
            const float d = glm::dot(q, look), pupil = slit ? 0.965f : 0.90f;
            bind(a, Crown, Crown, 1), a.stuff = kWet, a.ink = 0;
            a.color = glm::mix(kBlack * 0.6f, iris, step01(0.60f, 0.72f, d) * (1 - step01(pupil - 0.02f, pupil + 0.02f, d)));
        });
    }
}

// Which bones a spot of skin follows, and what kind of skin it is. `hide` gives the colour of the coat.
engine::Painter skinOf(const Anatomy& r, const std::function<vec3(vec3, vec3)>& hide) {
    return [&r, hide](vec3 p, vec3 n, Paint& a) {
        const auto torso = [](int b) { return b == Loins || b == Breast; };
        const float ahead = step01(r.loins.z, r.withers.z, p.z);
        if (torso(a.bone[0]) && torso(a.bone[1])) bind(a, Breast, Loins, ahead);
        else for (int& b : a.bone) if (torso(b)) b = ahead > 0.5f ? Breast : Loins;
        a.ink = 0.75f, a.stuff = kPelt;
        const vec3 mark = a.color;
        a.color = hide(p, n);
        const float k = step01(0.92f, 0.70f, mark.g);
        if (k > 0) {
            const bool mouth = mark.r - mark.g > 0.10f;
            a.color = glm::mix(a.color, mouth ? kMouth : kBlack, k);
            if (k > 0.5f) a.stuff = mouth ? static_cast<int>(Stuff::Plain) : kWet;
        }
    };
}

float ragged(vec3 p, float f = 40) { return grit(p, f) + 0.5f * grit(p + 0.37f, f * 2.3f); }

// --- reindeer ----------------------------------------------------------------------------------

const Anatomy kDeer{.scale = 1.0f, .loins = {0, 0.665f, -0.23f}, .withers = {0, 0.665f, 0.17f}, .nape = {0, 0.675f, 0.30f}, .poll = {0, 0.895f, 0.495f}, .hinge = {0, 0.850f, 0.550f},
    .eye = {0.0435f, 0.900f, 0.578f}, .muzzle = {0, 0.790f, 0.755f}, .tail = {{{0, 0.735f, -0.365f}, {0, 0.690f, -0.410f}, {0, 0.630f, -0.425f}}},
    .fore = {{{0.080f, 0.590f, 0.215f}, {0.092f, 0.450f, 0.165f}, {0.084f, 0.262f, 0.200f}, {0.086f, 0, 0.200f}}},
    .hind = {{{0.075f, 0.640f, -0.250f}, {0.100f, 0.465f, -0.165f}, {0.084f, 0.290f, -0.325f}, {0.086f, 0, -0.275f}}}};

Clay deerClay() {
    const Anatomy& r = kDeer;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.020f).color(kHide);
    c.bone(Loins).melt(0.09f).ball({0, 0.655f, -0.230f}, {0.108f, 0.118f, 0.150f});
    c.ball({0, 0.610f, -0.030f}, {0.138f, 0.150f, 0.240f});
    c.bone(Breast).ball({0, 0.595f, 0.165f}, {0.118f, 0.172f, 0.150f});
    c.ball({0, 0.745f, 0.150f}, {0.052f, 0.060f, 0.130f});
    c.both([&] {
        c.melt(0.030f).ball({0.082f, 0.655f, 0.175f}, {0.040f, 0.105f, 0.058f}, {0.25f, 0, 0.18f});          // shoulder blade
        c.bone(Loins).ball({0.070f, 0.690f, -0.250f}, {0.052f, 0.070f, 0.105f});
        c.bone(Breast);
    });
    legs(c, r, {0.072f, 0.043f, 0.027f, 0.0200f, 0.0165f}, {0.056f, 0.035f, 0.0245f, 0.0185f, 0.0165f});
    c.both([&] {
        for (const bool hind : {true, false}) {
            const vec3 s = hind ? r.hind[3] : r.fore[3];
            c.bone(hind ? HindFootL : ForeFootL).melt(0.010f).ball(s + vec3(0, 0.050f, 0), {0.021f, 0.022f, 0.022f});
            for (const float t : {-1.0f, 1.0f}) {
                c.melt(0.004f).limb(s + vec3(t * 0.010f, 0.032f, 0.006f), s + vec3(t * 0.018f, 0.011f, 0.032f), 0.0150f, 0.0095f);  // broad hooves for snow
                c.limb(s + vec3(t * 0.013f, 0.046f, -0.020f), s + vec3(t * 0.016f, 0.026f, -0.034f), 0.0070f, 0.0050f);
            }
        }
    });
    c.bone(Throat).melt(0.055f).limb({0, 0.655f, 0.270f}, {0, 0.865f, 0.470f}, 0.098f, 0.058f);
    c.limb({0, 0.560f, 0.310f}, {0, 0.790f, 0.480f}, 0.062f, 0.036f);
    c.bone(Crown).melt(0.030f).ball({0, 0.895f, 0.530f}, {0.050f, 0.053f, 0.070f}, {0.35f, 0, 0});
    c.limb({0, 0.880f, 0.570f}, {0, 0.812f, 0.705f}, 0.041f, 0.0310f);
    c.ball({0, 0.806f, 0.718f}, {0.0360f, 0.0300f, 0.0340f}, {0.45f, 0, 0});                                 // the furry muzzle
    c.both([&] {
        c.melt(0.012f).limb({0.026f, 0.925f, 0.560f}, {0.042f, 0.918f, 0.590f}, 0.014f, 0.010f);            // brow
        c.melt(0.014f).ball({0.034f, 0.862f, 0.590f}, {0.013f, 0.024f, 0.042f}, {0.45f, 0, 0});              // cheek
        c.color(kBlack).melt(0.004f).cutBall({0.045f, 0.901f, 0.580f}, {0.012f, 0.0085f, 0.0145f}, {0.3f, 0, 0});
        c.cutBall({0.0220f, 0.812f, 0.747f}, {0.0075f, 0.0060f, 0.0100f});
        c.color(kHide).melt(0.010f).ball({0.082f, 0.925f, 0.480f}, {0.044f, 0.0135f, 0.0220f}, {0.2f, 0.35f, 0.18f});   // ear
        c.melt(0.005f).cutBall({0.092f, 0.932f, 0.492f}, {0.030f, 0.0090f, 0.0120f}, {0.2f, 0.35f, 0.18f});
    });
    c.bone(Jaw).melt(0.012f).limb({0, 0.838f, 0.565f}, {0, 0.778f, 0.690f}, 0.028f, 0.0190f);
    c.color(kBlack).bone(Crown).melt(0.003f).cutLimb({0, 0.785f, 0.742f}, {0, 0.808f, 0.640f}, 0.0025f, 0.0010f);
    c.color(kHide).bone(TailA).melt(0.030f).limb(r.tail[0], r.tail[1], 0.030f, 0.026f);
    c.bone(TailB).limb(r.tail[1], r.tail[2], 0.026f, 0.012f);
    return c;
}

vec3 deerHide(vec3 p, vec3 n) {
    const float rough = ragged(p) * 0.020f;
    const vec3 back(0.255f, 0.200f, 0.160f), flank(0.345f, 0.275f, 0.215f), belly(0.600f, 0.545f, 0.470f), cream(0.700f, 0.650f, 0.575f), dark(0.185f, 0.142f, 0.115f);
    vec3 c = glm::mix(flank, back, step01(0.10f, 0.75f, n.y + rough * 6));
    c = glm::mix(c, glm::mix(flank, cream, 0.35f), step01(0.040f, 0.0f, std::abs(p.y - 0.625f - rough)) * step01(0.20f, 0.05f, p.z) * step01(-0.22f, -0.10f, p.z) * 0.8f);    // the pale band along the flank
    c = glm::mix(c, dark, step01(0.035f, 0.0f, std::abs(p.y - 0.555f - rough)) * step01(0.18f, 0.05f, p.z) * step01(-0.20f, -0.08f, p.z) * 0.6f);
    c = glm::mix(c, belly, step01(0.525f, 0.480f, p.y - rough) * step01(0.40f, 0.44f, p.y));
    c = glm::mix(c, dark, step01(0.46f, 0.36f, p.y + rough));                                                 // dark stockings, white above the hoof
    c = glm::mix(c, cream, step01(0.105f, 0.085f, p.y + rough * 0.5f));
    c = glm::mix(c, vec3(0.055f, 0.045f, 0.040f), step01(0.050f, 0.040f, p.y));
    c = glm::mix(c, cream, step01(-0.325f, -0.365f, p.z + rough) * step01(0.52f, 0.58f, p.y));                    // the mirror
    c = glm::mix(c, cream, step01(0.225f, 0.275f, p.z + (p.y - 0.70f) * 0.30f + rough) * step01(0.40f, 0.46f, p.y));   // the white throat
    const float head = step01(0.505f, 0.550f, p.z + (p.y - 0.90f) * 0.3f);
    c = glm::mix(c, vec3(0.270f, 0.215f, 0.170f), head);
    c = glm::mix(c, dark, head * step01(0.62f, 0.68f, p.z) * 0.8f);
    c = glm::mix(c, cream, step01(0.728f, 0.742f, p.z) * 0.85f);
    return c;
}

void deer(Work& w) {
    const size_t from = w.mark();
    engine::cover(w.s, deerClay(), {-0.17f, -0.02f, -0.48f}, {0.17f, 0.99f, 0.80f}, w.close ? 0.0042f : w.tiny ? 0.0135f : 0.0090f, {}, skinOf(kDeer, deerHide));
    eyes(w, kDeer, 0.0125f, vec3(0.09f, 0.05f, 0.03f));
    coat(w, from, 4200, 0.0060f, 5, [](vec3 p, vec3 n) {
        if (p.y < 0.40f || p.z > 0.545f) return vec3(0);
        const float throat = step01(0.24f, 0.31f, p.z) * step01(0.35f, -0.35f, n.y);
        if (throat > 0) return glm::mix(vec3(0, -0.2f, -1) * 0.030f, vec3(p.x * 0.8f, -1, -0.25f) * 0.105f, throat);
        if (p.z < -0.34f) return vec3(0, -0.75f, -0.45f) * 0.050f;
        if (p.y > 0.76f && p.z > 0.02f) return vec3(p.x, 0.10f, -1) * 0.042f;
        return p.y < 0.52f ? vec3(0, -0.6f, -0.8f) * 0.042f : vec3(0, -0.28f, -1) * 0.026f;
    });
}

// Bulls carry them in autumn, sweeping back, then forward; a shovel over the brow.
void antlers(Work& w, bool bull) {
    const vec3 root(0.42f, 0.27f, 0.17f), tip(0.92f, 0.85f, 0.70f);
    const float k = bull ? 1.0f : 0.52f, t = bull ? 1.0f : 0.72f;
    for (const float s : {1.0f, -1.0f}) {
        const vec3 from(0.030f * s, 0.932f, 0.528f);
        const auto at = [&](float x, float y, float z) { return from + vec3(x * s, y, z) * k; };
        const float odd = s > 0 ? 1.0f : 0.93f;
        horn(w, {at(0, -0.02f, 0), at(0.030f, 0.055f, -0.045f), at(0.095f, 0.150f, -0.120f), at(0.165f, 0.275f, -0.140f), at(0.200f, 0.400f, -0.085f), at(0.185f, 0.500f * odd, 0.020f), at(0.150f, 0.560f * odd, 0.120f)},
             {0.0165f * t, 0.0155f * t, 0.0145f * t, 0.0140f * t, 0.0135f * t, 0.0100f * t, 0.0022f}, Crown, root, tip);
        horn(w, {at(0.198f, 0.385f, -0.095f), at(0.222f, 0.460f, -0.105f), at(0.215f, 0.545f, -0.085f)}, {0.0115f * t, 0.0090f * t, 0.0020f}, Crown, glm::mix(root, tip, 0.6f), tip);
        horn(w, {at(0.198f, 0.440f, -0.050f), at(0.208f, 0.520f, -0.020f), at(0.188f, 0.605f, 0.020f)}, {0.0125f * t, 0.0095f * t, 0.0020f}, Crown, glm::mix(root, tip, 0.65f), tip);
        horn(w, {at(0.158f, 0.262f, -0.140f), at(0.178f, 0.295f, -0.200f), at(0.172f, 0.330f, -0.235f)}, {0.0100f * t, 0.0070f * t, 0.0018f}, Crown, glm::mix(root, tip, 0.35f), tip);
        if (bull || s > 0) {
            horn(w, {at(0.020f, 0.035f, -0.030f), at(0.072f, 0.075f, 0.050f), at(0.110f, 0.130f, 0.125f), at(0.095f, 0.190f, 0.170f)}, {0.0120f * t, 0.0110f * t, 0.0105f * t, 0.0022f}, Crown, root, tip);
            horn(w, {at(0.100f, 0.112f, 0.105f), at(0.138f, 0.130f, 0.165f), at(0.140f, 0.170f, 0.205f)}, {0.0095f * t, 0.0075f * t, 0.0020f}, Crown, glm::mix(root, tip, 0.5f), tip);
        }
        if (s < 0 && bull) {        // one shovel is enough
            horn(w, {at(0.006f, 0.010f, 0.005f), at(-0.010f, 0.045f, 0.090f), at(-0.020f, 0.040f, 0.160f), at(-0.018f, 0.000f, 0.205f)}, {0.0110f, 0.0120f, 0.0150f, 0.0030f}, Crown, root, tip);
            horn(w, {at(-0.018f, 0.045f, 0.135f), at(-0.024f, 0.085f, 0.180f)}, {0.0110f, 0.0020f}, Crown, glm::mix(root, tip, 0.6f), tip);
        }
    }
}

// --- wolf ----------------------------------------------------------------------------------------

const Anatomy kWolf{.scale = 1.0f, .loins = {0, 0.425f, -0.200f}, .withers = {0, 0.425f, 0.120f}, .nape = {0, 0.435f, 0.215f}, .poll = {0, 0.530f, 0.335f}, .hinge = {0, 0.520f, 0.372f},
    .eye = {0.0285f, 0.5655f, 0.4120f}, .muzzle = {0, 0.530f, 0.520f}, .tail = {{{0, 0.440f, -0.285f}, {0, 0.330f, -0.365f}, {0, 0.190f, -0.395f}}},
    .fore = {{{0.058f, 0.390f, 0.165f}, {0.068f, 0.270f, 0.122f}, {0.060f, 0.120f, 0.152f}, {0.062f, 0, 0.158f}}},
    .hind = {{{0.055f, 0.410f, -0.205f}, {0.074f, 0.275f, -0.130f}, {0.062f, 0.145f, -0.278f}, {0.063f, 0, -0.238f}}}};

Clay wolfClay() {
    const Anatomy& r = kWolf;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.018f).color(kHide);
    c.bone(Loins).melt(0.06f).ball({0, 0.420f, -0.200f}, {0.066f, 0.076f, 0.100f});
    c.ball({0, 0.405f, -0.050f}, {0.066f, 0.072f, 0.150f});
    c.bone(Breast).ball({0, 0.385f, 0.105f}, {0.076f, 0.112f, 0.125f});
    c.ball({0, 0.475f, 0.120f}, {0.044f, 0.040f, 0.090f});
    legs(c, r, {0.050f, 0.031f, 0.0185f, 0.0150f, 0.0140f}, {0.040f, 0.027f, 0.0180f, 0.0155f, 0.0145f});
    paws(c, r, 0.027f, 0.020f);
    c.bone(Throat).melt(0.05f).limb({0, 0.425f, 0.170f}, {0, 0.520f, 0.320f}, 0.084f, 0.062f);
    c.bone(Crown).melt(0.026f).ball({0, 0.553f, 0.355f}, {0.054f, 0.047f, 0.060f});
    c.limb({0, 0.548f, 0.400f}, {0, 0.532f, 0.488f}, 0.0275f, 0.0180f);
    c.both([&] {
        c.melt(0.024f).ball({0.043f, 0.525f, 0.350f}, {0.026f, 0.036f, 0.036f});                             // whiskers of the cheek
        c.melt(0.010f).limb({0.012f, 0.580f, 0.404f}, {0.034f, 0.580f, 0.394f}, 0.0105f, 0.0085f);           // brow, drawn down towards the nose
        c.melt(0.008f).limb({0.014f, 0.527f, 0.415f}, {0.0105f, 0.521f, 0.488f}, 0.0120f, 0.0095f);          // lips
        c.melt(0.010f).limb({0.031f, 0.588f, 0.345f}, {0.0425f, 0.655f, 0.336f}, 0.0205f, 0.0040f);          // ears: short, upright, thick with fur
        c.color(vec3(0.62f)).melt(0.004f).cutLimb({0.034f, 0.600f, 0.366f}, {0.0425f, 0.640f, 0.350f}, 0.0110f, 0.0020f);
        c.color(kBlack).melt(0.003f).cutBall({0.0290f, 0.5655f, 0.4175f}, {0.0110f, 0.0058f, 0.0100f}, {0, 0.7f, 0.45f});
        c.color(kHide);
    });
    c.color(kBlack).bone(Crown).melt(0.004f).ball({0, 0.5385f, 0.5045f}, {0.0105f, 0.0090f, 0.0085f});
    c.color(kHide).bone(Jaw).melt(0.010f).limb({0, 0.512f, 0.385f}, {0, 0.502f, 0.476f}, 0.0190f, 0.0110f);
    c.color(kMouth).bone(Crown).melt(0.002f).cutBall({0, 0.5130f, 0.470f}, {0.0260f, 0.0034f, 0.066f}, {-0.10f, 0, 0});
    c.color(kHide).bone(TailA).melt(0.020f).limb(r.tail[0], r.tail[1], 0.026f, 0.036f);
    c.bone(TailB).limb(r.tail[1], glm::mix(r.tail[1], r.tail[2], 0.70f), 0.036f, 0.018f);
    return c;
}

vec3 wolfHide(vec3 p, vec3 n) {
    const float rough = ragged(p, 60) * 0.018f;
    const vec3 saddle(0.225f, 0.200f, 0.185f), grey(0.430f, 0.385f, 0.335f), pale(0.740f, 0.680f, 0.590f), rust(0.420f, 0.300f, 0.205f);
    vec3 c = glm::mix(grey, saddle, step01(0.415f, 0.470f, p.y + rough * 1.5f + 0.02f * n.y));
    c = glm::mix(c, pale, step01(0.355f, 0.300f, p.y + rough) * step01(0.24f, 0.29f, p.y) * step01(0.10f, -0.30f, n.y));
    c = glm::mix(c, glm::mix(rust, pale, 0.45f), step01(0.27f, 0.20f, p.y + rough));
    if (p.z < -0.29f) c = glm::mix(glm::mix(grey, saddle, step01(0.0f, 0.5f, n.y - n.z * 0.4f)), saddle * 0.45f, step01(0.26f, 0.21f, p.y));
    if (p.z > 0.24f && p.y > 0.40f) {
        c = glm::mix(c, pale, step01(0.47f, 0.42f, p.y - (p.z - 0.24f) * 0.5f + rough) * 0.9f);                 // throat
        const vec3 face = glm::mix(pale, grey * 0.92f, step01(0.528f, 0.560f, p.y + rough * 0.4f + (0.030f - std::abs(p.x)) * 0.3f));
        c = glm::mix(c, face, step01(0.335f, 0.375f, p.z));
        c = glm::mix(c, rust * 0.85f, step01(0.42f, 0.46f, p.z) * step01(0.535f, 0.550f, p.y) * 0.75f);
        c = glm::mix(c, saddle * 0.7f, step01(0.600f, 0.625f, p.y));                                            // backs of the ears
        const float spot = glm::length(glm::vec2(std::abs(p.x) - 0.020f, p.y - 0.5925f));
        c = glm::mix(c, pale, step01(0.011f, 0.006f, spot) * step01(0.37f, 0.39f, p.z));
    }
    return c;
}

void wolf(Work& w) {
    const size_t from = w.mark();
    engine::cover(w.s, wolfClay(), {-0.12f, -0.02f, -0.46f}, {0.12f, 0.69f, 0.55f}, w.close ? 0.0032f : w.tiny ? 0.0105f : 0.0070f, {}, skinOf(kWolf, wolfHide));
    eyes(w, kWolf, 0.0098f, vec3(0.95f, 0.58f, 0.12f));
    if (!w.tiny) claws(w, kWolf, 0.027f, 0.020f, 0.012f, vec3(0.12f, 0.10f, 0.09f));
    for (const float s : {1.0f, -1.0f}) {
        horn(w, {{0.0115f * s, 0.526f, 0.481f}, {0.0120f * s, 0.508f, 0.4835f}, {0.0105f * s, 0.496f, 0.480f}}, {0.0036f, 0.0030f, 0.0006f}, Crown, vec3(0.95f), vec3(1));
        horn(w, {{0.0085f * s, 0.504f, 0.478f}, {0.0100f * s, 0.517f, 0.4815f}, {0.0095f * s, 0.525f, 0.480f}}, {0.0030f, 0.0025f, 0.0006f}, Jaw, vec3(0.95f), vec3(1));
    }
    coat(w, from, 5200, 0.0052f, 9, [](vec3 p, vec3 n) {
        if (p.y < 0.24f && p.z > -0.29f) return vec3(0);
        if (p.z < -0.29f && p.y < 0.45f) return (glm::normalize(kWolf.tail[2] - kWolf.tail[0]) + n * 0.55f) * 0.062f;       // the brush
        if (p.z > 0.385f) return vec3(0);
        const float ruff = step01(0.10f, 0.20f, p.z) * step01(0.335f, 0.30f, p.z), nape = step01(0.45f, 0.49f, p.y) * step01(-0.02f, 0.06f, p.z);
        if (p.z > 0.335f) return p.y > 0.575f ? vec3(0) : (vec3(p.x * 6, -0.35f, -0.8f) + n * 0.3f) * 0.030f;                 // the beard of the cheek
        if (p.y < 0.35f) return vec3(0, -0.75f, -0.6f) * 0.038f;
        return glm::normalize(vec3(p.x * 2, -0.35f, -1) + n * (0.25f + 0.40f * std::max(ruff, nape))) * (0.028f + 0.034f * std::max(ruff, nape * 0.8f));
    }, 0.62f, 1.28f);
}

// --- cave lion -------------------------------------------------------------------------------------

const Anatomy kLion{.scale = 1.0f, .loins = {0, 0.510f, -0.340f}, .withers = {0, 0.510f, 0.220f}, .nape = {0, 0.540f, 0.370f}, .poll = {0, 0.640f, 0.530f}, .hinge = {0, 0.625f, 0.585f},
    .eye = {0.0390f, 0.6940f, 0.6440f}, .muzzle = {0, 0.645f, 0.745f}, .tail = {{{0, 0.545f, -0.480f}, {0, 0.290f, -0.650f}, {0, 0.130f, -0.890f}}},
    .fore = {{{0.095f, 0.485f, 0.290f}, {0.112f, 0.335f, 0.230f}, {0.098f, 0.115f, 0.280f}, {0.100f, 0, 0.290f}}},
    .hind = {{{0.085f, 0.485f, -0.350f}, {0.118f, 0.310f, -0.250f}, {0.096f, 0.150f, -0.430f}, {0.098f, 0, -0.385f}}}};

Clay lionClay() {
    const Anatomy& r = kLion;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.024f).color(kHide);
    c.bone(Loins).melt(0.09f).ball({0, 0.500f, -0.340f}, {0.102f, 0.108f, 0.150f});
    c.ball({0, 0.470f, -0.080f}, {0.106f, 0.108f, 0.260f});
    c.bone(Breast).ball({0, 0.470f, 0.200f}, {0.118f, 0.148f, 0.190f});
    c.both([&] {
        c.melt(0.030f).ball({0.062f, 0.590f, 0.200f}, {0.036f, 0.062f, 0.090f}, {0.2f, 0, 0.35f});            // shoulder blades that move above the spine
        c.bone(UpperForeL).melt(0.030f).ball({0.100f, 0.450f, 0.255f}, {0.046f, 0.100f, 0.070f}, {0.3f, 0, 0});
        c.bone(Breast);
    });
    legs(c, r, {0.082f, 0.052f, 0.0315f, 0.0275f, 0.0255f}, {0.066f, 0.047f, 0.0330f, 0.0300f, 0.0280f});
    paws(c, r, 0.048f, 0.036f);
    c.bone(Throat).melt(0.07f).limb({0, 0.520f, 0.310f}, {0, 0.635f, 0.510f}, 0.118f, 0.086f);
    c.bone(Crown).melt(0.035f).ball({0, 0.668f, 0.565f}, {0.080f, 0.074f, 0.088f});
    c.limb({0, 0.668f, 0.630f}, {0, 0.655f, 0.705f}, 0.0440f, 0.0310f);                                     // the long broad bridge of the nose
    c.both([&] {
        c.melt(0.018f).ball({0.0225f, 0.632f, 0.708f}, {0.0270f, 0.0240f, 0.0280f});                          // the pads its whiskers grow from
        c.melt(0.020f).ball({0.056f, 0.648f, 0.610f}, {0.0260f, 0.0300f, 0.0400f});                           // cheekbones
        c.melt(0.012f).limb({0.020f, 0.716f, 0.636f}, {0.050f, 0.712f, 0.622f}, 0.0140f, 0.0110f);
        c.melt(0.010f).ball({0.0660f, 0.738f, 0.545f}, {0.0270f, 0.0300f, 0.0130f}, {-0.2f, 0.35f, -0.45f});    // small round ears
        c.color(vec3(0.60f)).melt(0.006f).cutBall({0.0680f, 0.740f, 0.562f}, {0.0180f, 0.0200f, 0.0100f}, {-0.2f, 0.35f, -0.45f});
        c.color(kBlack).melt(0.004f).cutBall({0.0395f, 0.6945f, 0.6520f}, {0.0150f, 0.0075f, 0.0135f}, {0, 0.7f, 0.30f});
        c.cutLimb({0.0285f, 0.6850f, 0.6700f}, {0.0255f, 0.6660f, 0.6880f}, 0.0030f, 0.0020f);                  // the dark tear
        c.color(kHide);
    });
    c.color(kBlack).melt(0.006f).ball({0, 0.6550f, 0.7320f}, {0.0190f, 0.0110f, 0.0100f});
    c.melt(0.004f).cutLimb({0, 0.6440f, 0.7420f}, {0, 0.6180f, 0.7380f}, 0.0024f, 0.0020f);
    c.color(kHide).bone(Jaw).melt(0.016f).limb({0, 0.608f, 0.595f}, {0, 0.594f, 0.684f}, 0.0370f, 0.0250f);
    c.color(kMouth).bone(Crown).melt(0.003f).cutBall({0, 0.6100f, 0.690f}, {0.0480f, 0.0046f, 0.075f}, {-0.08f, 0, 0});
    c.color(kHide).bone(TailA).melt(0.030f).limb(r.tail[0], r.tail[1], 0.030f, 0.0190f);
    c.bone(TailB).melt(0.020f).limb(r.tail[1], glm::mix(r.tail[1], r.tail[2], 0.5f) + vec3(0, -0.035f, 0), 0.0190f, 0.0165f);
    c.limb(glm::mix(r.tail[1], r.tail[2], 0.5f) + vec3(0, -0.035f, 0), r.tail[2], 0.0165f, 0.0150f);
    c.melt(0.02f).ball(r.tail[2], vec3(0.030f, 0.030f, 0.048f), {0.3f, 0, 0});
    return c;
}

vec3 lionHide(vec3 p, vec3 n) {
    const float rough = ragged(p, 34) * 0.022f;
    const vec3 tawny(0.540f, 0.430f, 0.300f), back(0.415f, 0.320f, 0.220f), pale(0.700f, 0.625f, 0.510f), dark(0.140f, 0.100f, 0.080f);
    vec3 c = glm::mix(tawny, back, step01(0.35f, 0.90f, n.y + rough * 5));
    c = glm::mix(c, pale, step01(0.10f, -0.65f, n.y + rough * 5) * step01(0.30f, 0.36f, p.y));
    c = glm::mix(c, glm::mix(tawny, pale, 0.35f), step01(0.26f, 0.10f, p.y));
    c = glm::mix(c, dark, step01(-0.790f, -0.830f, p.z + rough));                                               // the tuft
    if (p.z > 0.54f && p.y > 0.55f) {
        const float ax = std::abs(p.x), low = step01(0.650f, 0.630f, p.y + rough * 0.3f) * step01(0.60f, 0.66f, p.z);
        c = glm::mix(c, pale * 1.06f, low);
        c = glm::mix(c, pale, step01(0.0170f, 0.0090f, glm::length(glm::vec2(ax - 0.040f, p.y - 0.6790f))) * step01(0.62f, 0.64f, p.z));
        for (int i = 0; i < 3; ++i)                                                                             // the dots a painter at Chauvet did not forget
            for (int k = 0; k < 3; ++k)
                c = glm::mix(c, dark, step01(0.0034f, 0.0016f, glm::length(glm::vec2(p.z - 0.700f - 0.0110f * static_cast<float>(k), p.y - 0.6250f - 0.0090f * static_cast<float>(i)))) * step01(0.016f, 0.024f, ax));
    }
    if (p.y > 0.735f && n.z < 0) c = glm::mix(c, dark, 0.75f);
    return c;
}

void lion(Work& w) {
    const size_t from = w.mark();
    engine::cover(w.s, lionClay(), {-0.18f, -0.02f, -0.98f}, {0.18f, 0.80f, 0.79f}, w.close ? 0.0046f : w.tiny ? 0.0140f : 0.0095f, {}, skinOf(kLion, lionHide));
    eyes(w, kLion, 0.0135f, vec3(0.95f, 0.66f, 0.18f));
    if (!w.tiny) claws(w, kLion, 0.048f, 0.036f, 0.018f, vec3(0.30f, 0.24f, 0.18f));
    for (const float s : {1.0f, -1.0f}) {
        horn(w, {{0.0190f * s, 0.628f, 0.7110f}, {0.0205f * s, 0.600f, 0.7160f}, {0.0185f * s, 0.580f, 0.7100f}}, {0.0060f, 0.0050f, 0.0008f}, Crown, vec3(0.95f), vec3(1));
        horn(w, {{0.0150f * s, 0.598f, 0.6960f}, {0.0165f * s, 0.617f, 0.7020f}, {0.0160f * s, 0.630f, 0.7000f}}, {0.0050f, 0.0040f, 0.0008f}, Jaw, vec3(0.95f), vec3(1));
    }
    coat(w, from, 3600, 0.0062f, 13, [](vec3 p, vec3 n) {
        if (p.z < -0.78f) return (vec3(0, -0.45f, -1) + n * 0.4f) * 0.062f;
        if (p.y < 0.30f || p.y > 0.715f || p.z > 0.58f || p.z < -0.50f) return vec3(0);
        if (p.z > 0.27f && p.z < 0.60f) return n.y > 0.55f ? (vec3(0, 0.15f, -1) + n * 0.25f) * 0.036f : (vec3(p.x, -0.75f, -0.55f) + n * 0.15f) * (p.y < 0.60f ? 0.050f : 0.030f);   // a ruff, no mane
        if (p.y < 0.385f) return vec3(0, -0.7f, -0.7f) * 0.044f;
        return vec3(0);        // the rest is sleek
    });
}

// --- cave bear --------------------------------------------------------------------------------------

const Anatomy kBear{.scale = 1.0f, .loins = {0, 0.600f, -0.320f}, .withers = {0, 0.650f, 0.240f}, .nape = {0, 0.670f, 0.390f}, .poll = {0, 0.720f, 0.580f}, .hinge = {0, 0.700f, 0.655f},
    .eye = {0.0500f, 0.7760f, 0.7490f}, .muzzle = {0, 0.700f, 0.905f}, .tail = {{{0, 0.600f, -0.500f}, {0, 0.545f, -0.535f}, {0, 0.500f, -0.545f}}},
    .fore = {{{0.150f, 0.590f, 0.290f}, {0.180f, 0.360f, 0.225f}, {0.168f, 0.105f, 0.285f}, {0.170f, 0, 0.300f}}},
    .hind = {{{0.130f, 0.540f, -0.320f}, {0.165f, 0.325f, -0.225f}, {0.150f, 0.100f, -0.385f}, {0.152f, 0, -0.350f}}}};

Clay bearClay() {
    const Anatomy& r = kBear;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.032f).color(kHide);
    c.bone(Loins).melt(0.13f).ball({0, 0.560f, -0.310f}, {0.178f, 0.180f, 0.200f});
    c.ball({0, 0.545f, -0.040f}, {0.200f, 0.205f, 0.320f});
    c.bone(Breast).ball({0, 0.590f, 0.235f}, {0.190f, 0.240f, 0.210f});
    c.ball({0, 0.800f, 0.210f}, {0.100f, 0.085f, 0.170f});                                                 // the hump
    c.both([&] {
        c.bone(UpperForeL).melt(0.05f).ball({0.155f, 0.560f, 0.260f}, {0.070f, 0.150f, 0.105f}, {0.2f, 0, 0});
    });
    legs(c, r, {0.125f, 0.085f, 0.062f, 0.058f, 0.056f}, {0.105f, 0.082f, 0.062f, 0.060f, 0.058f});
    paws(c, r, 0.080f, 0.062f);
    c.bone(Throat).melt(0.11f).limb({0, 0.655f, 0.350f}, {0, 0.715f, 0.560f}, 0.172f, 0.128f);
    c.bone(Crown).melt(0.045f).ball({0, 0.750f, 0.630f}, {0.116f, 0.104f, 0.118f});
    c.melt(0.030f).ball({0, 0.812f, 0.690f}, {0.075f, 0.052f, 0.050f});                                     // the steep forehead that tells it from every living bear
    c.melt(0.028f).limb({0, 0.728f, 0.730f}, {0, 0.704f, 0.862f}, 0.0620f, 0.0400f);
    c.both([&] {
        c.melt(0.030f).ball({0.078f, 0.712f, 0.665f}, {0.045f, 0.055f, 0.065f});
        c.melt(0.018f).limb({0.022f, 0.806f, 0.735f}, {0.058f, 0.800f, 0.716f}, 0.0200f, 0.0160f);
        c.melt(0.016f).ball({0.0930f, 0.845f, 0.605f}, {0.0360f, 0.0360f, 0.0170f}, {-0.2f, 0.3f, -0.5f});
        c.color(vec3(0.60f)).melt(0.008f).cutBall({0.0950f, 0.847f, 0.626f}, {0.0220f, 0.0220f, 0.0120f}, {-0.2f, 0.3f, -0.5f});
        c.color(kBlack).melt(0.006f).cutBall({0.0520f, 0.7760f, 0.7600f}, {0.0130f, 0.0095f, 0.0140f}, {0, 0.6f, 0.2f});
        c.color(kHide);
    });
    c.color(kBlack).melt(0.008f).ball({0, 0.7180f, 0.8960f}, {0.0270f, 0.0210f, 0.0170f});
    c.both([&] { c.melt(0.004f).cutBall({0.0130f, 0.7150f, 0.9130f}, {0.0070f, 0.0060f, 0.0080f}); });
    c.color(kHide).bone(Jaw).melt(0.020f).limb({0, 0.676f, 0.680f}, {0, 0.650f, 0.822f}, 0.0480f, 0.0270f);
    c.color(kMouth).bone(Crown).melt(0.004f).cutBall({0, 0.6740f, 0.815f}, {0.0600f, 0.0062f, 0.110f}, {0.10f, 0, 0});
    c.color(kHide).bone(TailA).melt(0.040f).limb(r.tail[0], r.tail[1], 0.045f, 0.040f);
    c.bone(TailB).limb(r.tail[1], r.tail[2], 0.040f, 0.024f);
    return c;
}

vec3 bearHide(vec3 p, vec3 n) {
    const float rough = ragged(p, 22) * 0.030f;
    const vec3 brown(0.265f, 0.185f, 0.135f), sun(0.390f, 0.285f, 0.200f), dark(0.150f, 0.106f, 0.084f), snout(0.420f, 0.330f, 0.250f);
    vec3 c = glm::mix(brown, sun, step01(0.35f, 0.95f, n.y + rough * 5) * 0.75f);
    c = glm::mix(c, dark, step01(0.48f, 0.26f, p.y + rough));
    if (p.z > 0.60f) {
        c = glm::mix(c, snout, step01(0.76f, 0.82f, p.z + rough * 0.4f));
        c = glm::mix(c, dark, step01(0.045f, 0.020f, glm::length(glm::vec2(std::abs(p.x) - 0.045f, p.y - 0.768f))) * 0.6f);
    }
    return c;
}

void bear(Work& w) {
    const size_t from = w.mark();
    engine::cover(w.s, bearClay(), {-0.30f, -0.02f, -0.60f}, {0.30f, 0.94f, 0.95f}, w.close ? 0.0062f : w.tiny ? 0.0185f : 0.0120f, {}, skinOf(kBear, bearHide));
    eyes(w, kBear, 0.0140f, vec3(0.22f, 0.11f, 0.05f));
    claws(w, kBear, 0.080f, 0.062f, 0.052f, vec3(0.42f, 0.34f, 0.25f));
    for (const float s : {1.0f, -1.0f}) {
        horn(w, {{0.0230f * s, 0.692f, 0.8640f}, {0.0245f * s, 0.660f, 0.8720f}, {0.0225f * s, 0.640f, 0.8660f}}, {0.0085f, 0.0070f, 0.0010f}, Crown, vec3(0.95f), vec3(1));
        horn(w, {{0.0180f * s, 0.655f, 0.8340f}, {0.0205f * s, 0.678f, 0.8420f}, {0.0195f * s, 0.692f, 0.8400f}}, {0.0075f, 0.0060f, 0.0010f}, Jaw, vec3(0.95f), vec3(1));
    }
    coat(w, from, 9000, 0.0085f, 17, [](vec3 p, vec3 n) {
        if (p.y < 0.10f || p.z > 0.70f) return vec3(0);
        if (p.y < 0.40f) return (vec3(0, -1, -0.3f) + n * 0.08f) * (p.y < 0.24f ? 0.055f : 0.095f);
        if (p.z > 0.56f) return (vec3(p.x * 4, -0.3f, -0.8f) + n * 0.08f) * 0.045f;
        const float hump = step01(0.74f, 0.82f, p.y);
        return (vec3(p.x, -0.55f, -0.8f) + n * (0.06f + 0.22f * hump)) * (0.080f + 0.020f * hump);
    }, 0.66f, 1.26f);
}

// --- mammoth ------------------------------------------------------------------------------------------

const Anatomy kMammoth{.scale = 2.0f, .loins = {0, 0.590f, -0.230f}, .withers = {0, 0.640f, 0.140f}, .nape = {0, 0.710f, 0.235f}, .poll = {0, 0.740f, 0.330f}, .hinge = {0, 0.640f, 0.430f},
    .eye = {0.0980f, 0.7420f, 0.4720f}, .muzzle = {0, 0.560f, 0.560f}, .tail = {{{0, 0.590f, -0.385f}, {0, 0.470f, -0.435f}, {0, 0.330f, -0.440f}}},
    .fore = {{{0.135f, 0.530f, 0.170f}, {0.150f, 0.300f, 0.150f}, {0.148f, 0.030f, 0.172f}, {0.148f, 0, 0.172f}}},
    .hind = {{{0.118f, 0.480f, -0.250f}, {0.138f, 0.290f, -0.210f}, {0.132f, 0.030f, -0.255f}, {0.132f, 0, -0.255f}}},
    .trunk = {{{0, 0.660f, 0.515f}, {0, 0.545f, 0.560f}, {0, 0.425f, 0.570f}, {0, 0.305f, 0.555f}, {0, 0.195f, 0.545f}, {0, 0.095f, 0.565f}}}, .pillars = true};

Clay mammothClay() {
    const Anatomy& r = kMammoth;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.030f).color(kHide);
    c.bone(Breast).melt(0.12f).ball({0, 0.600f, 0.110f}, {0.182f, 0.235f, 0.185f});
    c.ball({0, 0.830f, 0.090f}, {0.090f, 0.095f, 0.120f});                                                  // the hump over the shoulders
    c.bone(Loins).ball({0, 0.550f, -0.080f}, {0.190f, 0.205f, 0.220f});
    c.ball({0, 0.510f, -0.240f}, {0.150f, 0.175f, 0.145f});                                                 // and from there it falls away
    c.both([&] {
        c.bone(UpperForeL).melt(0.05f).ball({0.142f, 0.500f, 0.150f}, {0.062f, 0.130f, 0.090f});
        c.bone(UpperHindL).ball({0.120f, 0.460f, -0.240f}, {0.065f, 0.120f, 0.095f});
    });
    legs(c, r, {0.092f, 0.072f, 0.062f, 0, 0}, {0.090f, 0.074f, 0.064f, 0, 0});
    c.both([&] {
        for (const bool hind : {true, false}) {
            const vec3 s = hind ? r.hind[3] : r.fore[3];
            c.bone(hind ? LowerHindL : LowerForeL).melt(0.030f).ball(s + vec3(0, 0.030f, 0.004f), {0.072f, 0.034f, 0.074f});
            for (int i = 0; i < 4; ++i) {       // toenails
                const float a = (static_cast<float>(i) - 1.5f) * 0.50f;
                c.color(vec3(0.60f)).melt(0.004f).ball(s + vec3(std::sin(a) * 0.066f, 0.022f, std::cos(a) * 0.068f + 0.004f), {0.0145f, 0.0170f, 0.0110f}, {0, a, 0});
            }
            c.color(kHide);
        }
    });
    c.bone(Throat).melt(0.10f).limb({0, 0.690f, 0.210f}, {0, 0.725f, 0.330f}, 0.142f, 0.120f);
    c.bone(Crown).melt(0.060f).ball({0, 0.745f, 0.400f}, {0.112f, 0.140f, 0.100f});
    c.melt(0.045f).ball({0, 0.892f, 0.375f}, {0.066f, 0.068f, 0.066f});                                     // the knob of the head, a dip behind it
    c.both([&] {
        c.melt(0.035f).limb({0.060f, 0.700f, 0.455f}, {0.088f, 0.580f, 0.515f}, 0.046f, 0.0370f);              // the sheaths of the tusks
        c.melt(0.020f).limb({0.072f, 0.772f, 0.455f}, {0.092f, 0.760f, 0.430f}, 0.020f, 0.018f);
        c.melt(0.014f).ball({0.1270f, 0.735f, 0.375f}, {0.0150f, 0.0520f, 0.0360f}, {0.15f, -0.45f, 0.10f});     // ears small as a hand: this is the cold country
        c.color(kBlack).melt(0.004f).cutBall({0.1000f, 0.7420f, 0.4790f}, {0.0110f, 0.0075f, 0.0105f}, {0, 0.6f, 0});
        c.cutLimb({0.0930f, 0.7300f, 0.4900f}, {0.0980f, 0.7080f, 0.4850f}, 0.0020f, 0.0010f);
        c.color(kHide);
    });
    c.melt(0.030f).limb({0, 0.635f, 0.420f}, {0, 0.560f, 0.470f}, 0.058f, 0.030f);                             // the lower lip
    constexpr float kThick[] = {0.0690f, 0.0560f, 0.0470f, 0.0395f, 0.0320f, 0.0250f};
    constexpr int kBones[] = {TrunkA, TrunkB, TrunkC, TrunkD, TrunkE};
    c.limb({0, 0.765f, 0.470f}, r.trunk[0], 0.070f, kThick[0]);
    for (size_t i = 0; i < 5; ++i) c.bone(kBones[i]).melt(0.022f).limb(r.trunk[i], r.trunk[i + 1], kThick[i], kThick[i + 1]);
    c.melt(0.006f).ball(r.trunk[5] + vec3(0, -0.018f, 0.018f), {0.010f, 0.014f, 0.010f});                      // the finger, and the broad lip opposite
    c.ball(r.trunk[5] + vec3(0, -0.016f, -0.016f), {0.018f, 0.012f, 0.010f});
    c.color(kBlack).melt(0.004f).cutBall(r.trunk[5] + vec3(0, -0.026f, 0.001f), {0.012f, 0.016f, 0.010f});
    c.color(kHide).bone(TailA).melt(0.030f).limb(r.tail[0], r.tail[1], 0.030f, 0.0190f);
    c.bone(TailB).limb(r.tail[1], r.tail[2], 0.0190f, 0.0130f);
    return c;
}

vec3 mammothHide(vec3 p, vec3 n) {
    const float rough = ragged(p, 26) * 0.030f;
    const vec3 rust(0.225f, 0.143f, 0.100f), sun(0.330f, 0.220f, 0.145f), dark(0.115f, 0.079f, 0.064f), skin(0.290f, 0.222f, 0.180f);
    vec3 c = glm::mix(rust, sun, step01(0.30f, 0.95f, n.y + rough * 4) * 0.8f);
    c = glm::mix(c, dark, step01(0.46f, 0.26f, p.y + rough));
    c = glm::mix(c, dark * 1.25f, step01(0.885f, 0.930f, p.y + rough * 0.5f) * step01(0.28f, 0.32f, p.z));        // the topknot
    if (p.z > 0.490f && std::abs(p.x) < 0.09f) {
        const float ring = 0.5f + 0.5f * std::sin(p.y * 330);
        c = glm::mix(c, skin * (0.80f + 0.30f * ring), step01(0.70f, 0.58f, p.y) * 0.8f);
    }
    if (p.y < 0.055f) c = glm::mix(c, skin * 0.8f, 0.7f);
    return c;
}

void mammoth(Work& w) {
    const size_t from = w.mark();
    const Anatomy& r = kMammoth;
    engine::cover(w.s, mammothClay(), {-0.26f, -0.02f, -0.50f}, {0.26f, 1.00f, 0.64f}, w.close ? 0.0046f : w.tiny ? 0.0140f : 0.0090f, {}, skinOf(r, mammothHide));
    eyes(w, r, 0.0115f, vec3(0.32f, 0.17f, 0.07f));
    for (const float s : {1.0f, -1.0f})
        horn(w, {{0.080f * s, 0.625f, 0.490f}, {0.096f * s, 0.530f, 0.545f}, {0.140f * s, 0.415f, 0.640f}, {0.192f * s, 0.345f, 0.765f}, {0.214f * s, 0.365f, 0.895f}, {0.180f * s, 0.455f, 0.985f}, {0.108f * s, 0.560f, 1.005f}, {0.050f * s, 0.620f, 0.970f}},
             {0.0270f, 0.0290f, 0.0290f, 0.0275f, 0.0250f, 0.0210f, 0.0145f, 0.0030f}, Crown, vec3(0.74f, 0.62f, 0.46f), vec3(0.98f, 0.93f, 0.82f));
    coat(w, from, 11000, 0.0072f, 23, [](vec3 p, vec3 n) {
        const float ax = std::abs(p.x);
        if (p.y < 0.075f) return vec3(0);
        if (p.z > 0.505f && ax < 0.085f) return p.y > 0.35f ? (vec3(p.x * 3, -1, 0) + n * 0.15f) * 0.030f : vec3(0);                    // short on the trunk
        if (p.z > 0.27f && p.y > 0.86f) return (vec3(p.x * 6, 0.35f, 0.25f) + n * 0.4f) * 0.062f;                                       // the topknot
        if (p.z < -0.39f && p.y < 0.56f) return (vec3(0, -1, -0.1f) + n * 0.2f) * (p.y < 0.40f ? 0.090f : 0.030f);
        if (p.z > 0.30f) return (vec3(p.x * 1.5f, -1, -0.25f) + n * 0.15f) * (p.y < 0.70f && ax < 0.13f ? 0.100f : 0.058f);             // cheeks and throat
        if (p.y < 0.30f) return (vec3(0, -1, 0) + n * 0.12f) * 0.055f;
        const float skirt = step01(0.56f, 0.40f, p.y) * step01(0.13f, 0.18f, ax + 0.12f * step01(-0.1f, -0.6f, n.y));
        return (vec3(p.x * 0.5f, -1, -0.35f * (1 - skirt)) + n * 0.12f) * glm::mix(0.075f, 0.165f, skirt);                              // the skirt that brushes the snow
    }, 0.58f, 1.34f);
}

// --- seal ---------------------------------------------------------------------------------------------

const Anatomy kSeal{.scale = 1.0f, .loins = {0, 0.150f, -0.260f}, .withers = {0, 0.175f, 0.180f}, .nape = {0, 0.205f, 0.330f}, .poll = {0, 0.290f, 0.465f}, .hinge = {0, 0.275f, 0.510f},
    .eye = {0.0440f, 0.3200f, 0.5480f}, .muzzle = {0, 0.283f, 0.630f}, .tail = {{{0, 0.105f, -0.560f}, {0, 0.095f, -0.600f}, {0, 0.085f, -0.630f}}},
    .fore = {{{0.120f, 0.110f, 0.215f}, {0.155f, 0.065f, 0.200f}, {0.182f, 0.034f, 0.165f}, {0.225f, 0.012f, 0.090f}}},
    .hind = {{{0.034f, 0.105f, -0.500f}, {0.046f, 0.090f, -0.575f}, {0.056f, 0.072f, -0.650f}, {0.086f, 0.030f, -0.790f}}}};

Clay sealClay() {
    const Anatomy& r = kSeal;
    Clay c;
    c.pairedFrom(UpperHindR).supple(0.030f).color(kHide);
    c.bone(Loins).melt(0.12f).ball({0, 0.150f, -0.170f}, {0.158f, 0.142f, 0.270f});                          // a barrel of fat, tapering to nothing
    c.limb({0, 0.130f, -0.300f}, {0, 0.098f, -0.560f}, 0.105f, 0.044f);
    c.bone(Breast).ball({0, 0.165f, 0.120f}, {0.162f, 0.150f, 0.220f});
    c.bone(Throat).melt(0.10f).limb({0, 0.180f, 0.250f}, {0, 0.275f, 0.450f}, 0.124f, 0.082f);
    c.bone(Crown).melt(0.040f).ball({0, 0.305f, 0.500f}, {0.074f, 0.068f, 0.084f});
    c.melt(0.026f).ball({0, 0.284f, 0.580f}, {0.044f, 0.036f, 0.044f});
    c.both([&] {
        c.melt(0.014f).ball({0.0200f, 0.274f, 0.606f}, {0.0230f, 0.0200f, 0.0220f});                          // whisker pads
        c.color(kBlack).melt(0.005f).cutBall({0.0450f, 0.3200f, 0.5560f}, {0.0170f, 0.0150f, 0.0170f}, {0, 0.6f, 0.1f});
        c.color(kHide);
        c.bone(UpperForeL).melt(0.030f).limb(r.fore[0], r.fore[1], 0.040f, 0.030f);
        c.bone(LowerForeL).melt(0.014f).limb(r.fore[1], r.fore[2], 0.028f, 0.024f);
        c.bone(ForeFootL).melt(0.014f).ball(glm::mix(r.fore[2], r.fore[3], 0.45f), {0.036f, 0.0130f, 0.066f}, {0, -0.55f, -0.10f});
        c.bone(UpperHindL).melt(0.030f).limb(r.hind[0], r.hind[1], 0.036f, 0.026f);
        c.bone(LowerHindL).melt(0.014f).limb(r.hind[1], r.hind[2], 0.025f, 0.020f);
        c.bone(HindFootL).melt(0.012f);
        for (const float t : {-1.0f, 0.0f, 1.0f}) c.limb(r.hind[2], r.hind[3] + vec3(t * 0.032f, 0, -0.012f * (1 - std::abs(t))), 0.0170f, 0.0095f);    // a fan
    });
    c.color(kBlack).bone(Crown).melt(0.005f).ball({0, 0.2920f, 0.6240f}, {0.0150f, 0.0100f, 0.0090f});
    c.color(kHide).bone(Jaw).melt(0.014f).limb({0, 0.262f, 0.520f}, {0, 0.252f, 0.592f}, 0.0310f, 0.0200f);
    return c;
}

// Rings of pale hair on slate, as on the seals of the ice. Below, silver.
vec3 sealHide(vec3 p, vec3 n) {
    const float rough = ragged(p, 30) * 0.030f;
    const vec3 slate(0.175f, 0.170f, 0.165f), silver(0.560f, 0.540f, 0.500f), ring(0.430f, 0.410f, 0.375f);
    vec3 c = glm::mix(slate, silver, step01(0.05f, -0.55f, n.y + rough * 4));
    if (p.z < 0.42f && p.z > -0.55f) {
        const float cell = 0.082f;
        const glm::vec2 q(std::atan2(p.x, p.y - 0.12f) * 0.15f / cell, p.z / cell), base = glm::floor(q);
        float near = 9;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                const auto h = static_cast<uint32_t>(static_cast<int>(base.x) + x + 64) * 92821u + static_cast<uint32_t>(static_cast<int>(base.y) + y + 64) * 689287u;
                near = std::min(near, std::abs(glm::distance(q, base + glm::vec2(static_cast<float>(x) + 0.2f + 0.6f * hash01(h), static_cast<float>(y) + 0.2f + 0.6f * hash01(h + 1))) - 0.30f));
            }
        c = glm::mix(c, ring, step01(0.13f, 0.05f, near + rough * 0.6f) * step01(-0.45f, 0.15f, n.y) * 0.75f);
    }
    if (std::abs(p.x) > 0.17f || p.z < -0.60f) c = glm::mix(c, slate * 0.75f, 0.7f);                         // flippers
    return c;
}

void seal(Work& w) {
    const size_t from = w.mark();
    engine::cover(w.s, sealClay(), {-0.32f, -0.02f, -0.86f}, {0.32f, 0.42f, 0.68f}, w.close ? 0.0046f : w.tiny ? 0.0140f : 0.0090f, {}, skinOf(kSeal, sealHide));
    eyes(w, kSeal, 0.0165f, vec3(0.05f, 0.035f, 0.030f));
    if (!w.tiny)
        for (const float s : {1.0f, -1.0f})
            for (int i = 0; i < 5; ++i) {
                const float k = static_cast<float>(i);
                horn(w, {{0.026f * s, 0.272f + 0.005f * k, 0.616f}, {(0.060f + 0.004f * k) * s, 0.262f + 0.006f * k, 0.628f - 0.006f * k}, {(0.094f + 0.004f * k) * s, 0.240f + 0.009f * k, 0.620f - 0.010f * k}}, {0.0016f, 0.0011f, 0.0004f}, Crown, vec3(0.75f), vec3(0.9f), Stuff::Plain);
            }
    coat(w, from, 1400, 0.0050f, 29, [](vec3, vec3) { return vec3(0); });           // wet and sleek
}
}  // namespace

const Anatomy& anatomyOf(Beast b) {
    static const Anatomy* all[] = {&kDeer, &kWolf, &kLion, &kBear, &kMammoth, &kSeal};
    return *all[static_cast<size_t>(b)];
}

void sculptBeast(Work& w, Wear id) {
    switch (id) {
        case Wear::Deer: deer(w); break;
        case Wear::Antlers: antlers(w, true); break;
        case Wear::Spikes: antlers(w, false); break;
        case Wear::Wolf: wolf(w); break;
        case Wear::Lion: lion(w); break;
        case Wear::Bear: bear(w); break;
        case Wear::Mammoth: mammoth(w); break;
        case Wear::Seal: seal(w); break;
        default: break;
    }
}

}  // namespace game
