// How flesh, hides and hair hang on the skeleton. What is sculpted is bound to a few bones first; here the loins get their share of the trunk,
// the shoulder its shoulder blade, the arm its turning; and every spot learns which muscle lies under it.
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include "game/workshop.h"

namespace game {
namespace {
struct Load {                   // bones and what each carries of one spot
    std::array<std::pair<int, float>, 10> on{};
    size_t n = 0;
    void add(int bone, float w) {
        if (w <= 0.001f) return;
        for (size_t i = 0; i < n; ++i) if (on[i].first == bone) { on[i].second += w; return; }
        if (n < on.size()) on[n++] = {bone, w};
    }
};

float along(vec3 p, vec3 a, vec3 b) { return glm::dot(p - a, b - a) / glm::dot(b - a, b - a); }

// The ribs above, the hips below, the loins between; and near the arms the shoulder blade.
void trunk(Load& l, vec3 p, float w) {
    const float ax = std::abs(p.x), low = step01(0.610f, 0.515f, p.y), high = step01(0.585f, 0.705f, p.y), mid = std::max(1 - low - high, 0.0f), all = low + high + mid;
    const float blade = 0.88f * step01(0.042f, 0.135f, ax) * step01(0.780f, 0.865f, p.y);
    l.add(Pelvis, w * low / all), l.add(Belly, w * mid / all), l.add(Chest, w * high / all * (1 - blade)), l.add(p.x > 0 ? ClavL : ClavR, w * high / all * blade);
}

// The lower jaw, the corners of the mouth and the brows. The lids are bound where they are cut.
void features(Load& l, vec3 p, float w) {
    const vec3 q = p - kChin;
    const float ax = std::abs(q.x), beside = step01(0.016f, 0.040f, ax) + step01(0.060f, 0.030f, q.z), soft = glm::mix(0.0012f, 0.0170f, std::min(beside, 1.0f));
    const float line = 0.0404f + std::max(0.0720f - q.z, 0.0f) * 0.40f;
    const float jaw = step01(line + soft, line - soft, q.y) * step01(-0.035f, 0.004f, q.z);
    const Rest r = restOf(Build::Man);
    const vec3 c(ax - r.lip.x, p.y - r.lip.y, (p.z - r.lip.z) * 0.6f), b((ax - r.brow.x) * 0.55f, p.y - r.brow.y, (p.z - r.brow.z) * 0.4f);
    const float corner = 0.85f * std::exp(-glm::dot(c, c) / 0.000130f) * step01(-0.01f, 0.02f, q.z), brow = std::exp(-glm::dot(b, b) / 0.000170f) * step01(-0.01f, 0.03f, q.z);
    const int side = p.x > 0;
    l.add(LipR + side, w * corner), l.add(BrowR + side, w * (1 - corner) * brow);
    w *= (1 - corner) * (1 - brow);
    l.add(JawBone, w * jaw), l.add(Head, w * (1 - jaw));
}
}  // namespace

void articulate(Skin& s, Build build, Fit fit) {
    const Rest r = restOf(build);
    std::array<Sinew, static_cast<size_t>(Muscle::Count)> sinews;
    for (size_t m = 0; m < sinews.size(); ++m) sinews[m] = sinewOf(build, static_cast<Muscle>(m));
    for (engine::SkinVertex& v : s.v) {
        const vec3 p = v.pos, q(std::abs(p.x), p.y, p.z);
        const float share = static_cast<float>(v.bone[2]) / 255;
        Load l;
        for (int k = 0; k < 2; ++k) {
            const int bone = v.bone[k], side = p.x > 0;
            const float w = k ? 1 - share : share;
            if (w <= 0) continue;
            switch (bone) {
                case Chest: case Pelvis: trunk(l, p, w); break;
                case Head: if (fit == Fit::Face && v.bone[3] != static_cast<uint8_t>(Stuff::Bone)) features(l, p, w); else l.add(Head, w); break;
                case ArmR: case ArmL: { const float t = step01(0.25f, 0.92f, along(q, r.shoulder, r.elbow)); l.add(ArmR + side, w * (1 - t)), l.add(CrookR + side, w * t); break; }
                case ForeR: case ForeL: { const float t = step01(0.18f, 0.86f, along(q, r.elbow, r.palm)); l.add(ForeR + side, w * (1 - t)), l.add(WristR + side, w * t); break; }
                case FootR: case FootL: { const float t = step01(r.ball.z - 0.016f, r.ball.z + 0.014f, p.z); l.add(FootR + side, w * (1 - t)), l.add(ToeR + side, w * t); break; }
                default: l.add(bone, w); break;
            }
        }
        const size_t n = std::min<size_t>(l.n, 3);         // the three that carry most
        for (size_t k = 0; k < n; ++k)
            for (size_t i = k + 1; i < l.n; ++i) if (l.on[i].second > l.on[k].second) std::swap(l.on[i], l.on[k]);
        float all = 1e-6f;
        for (size_t k = 0; k < n; ++k) all += l.on[k].second;
        const auto part = [&](size_t k) { return k < n ? static_cast<int>(std::lround(l.on[k].second / all * 255)) : 0; };
        v.bone[0] = static_cast<uint8_t>(l.on[0].first), v.bone[1] = static_cast<uint8_t>(n > 1 ? l.on[1].first : l.on[0].first);
        v.bone[2] = static_cast<uint8_t>(n > 1 ? part(0) : 255);
        v.flesh[2] = static_cast<uint8_t>(n > 2 ? l.on[2].first : l.on[0].first), v.flesh[3] = static_cast<uint8_t>(n > 2 ? std::min(part(2), 255 - part(0)) : 0);
        if (fit != Fit::Snug || v.bone[3] == static_cast<uint8_t>(Stuff::Bone)) continue;
        float most = 0;
        for (size_t m = 0; m < sinews.size(); ++m) {
            const Sinew& w = sinews[m];
            const float a = std::clamp(along(q, w.origin, w.belly), 0.0f, 1.0f), b = std::clamp(along(q, w.belly, w.insertion), 0.0f, 1.0f);
            const vec3 pa = glm::mix(w.origin, w.belly, a), pb = glm::mix(w.belly, w.insertion, b);
            const float da = glm::distance(q, pa), db = glm::distance(q, pb), t = da < db ? 0.5f * a : 0.5f + 0.5f * b;
            const float k = (1 - step01(0.40f * w.reach, w.reach, std::min(da, db))) * std::pow(std::sin(glm::clamp(t, 0.02f, 0.98f) * 3.14159f), 0.8f) * w.swell;
            if (k > most) most = k, v.flesh[0] = static_cast<uint8_t>(m * 2 + (p.x > 0)), v.flesh[1] = static_cast<uint8_t>(std::lround(std::min(k / 0.02f, 1.0f) * 255));
        }
    }
}

}  // namespace game
