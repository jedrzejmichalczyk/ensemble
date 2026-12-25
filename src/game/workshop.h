// The tools bodies, clothes and hides are made with: see figure.cpp and creature.cpp.
#pragma once
#include <cmath>
#include <functional>
#include <glm/glm.hpp>
#include "game/figure.h"

namespace game {
using engine::Clay, engine::Skin, engine::Paint, engine::Lock, engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

constexpr float kTiny = 0.0150f, kFar = 0.0105f, kNear = 0.0052f;

inline float step01(float a, float b, float x) { return glm::smoothstep(a, b, x); }
inline float grit(vec3 p, float f) {                   // cheap smooth-ish noise for torn edges
    return std::sin(p.x * f + 1.3f) * std::sin(p.y * f * 1.3f + 4.1f + p.x * f * 0.4f) * std::sin(p.z * f * 0.9f + 2.2f);
}

struct Work {
    Skin s;
    bool close;         // for portraits
    bool tiny;          // for the usual height of the camera, where a person is an inch tall
    float cell() const { return close ? kNear : tiny ? kTiny : kFar; }
    size_t mark() const { return s.i.size(); }
};

inline engine::Painter matter(Stuff m, vec3 color = vec3(1), float ink = 1) {
    return [=](vec3, vec3, Paint& p) { p.stuff = static_cast<int>(m), p.color *= color, p.ink = ink; };
}

inline void bind(Paint& p, int a, int b, float share) { p.bone[0] = a, p.bone[1] = b, p.share = share; }

// Fur grows out of whatever lies between two marks: clumps that follow `comb`, dark at the root and pale at the tip.
inline void fur(Work& w, size_t from, size_t count, float length, float width, uint32_t seed, const std::function<vec3(vec3, vec3)>& comb,
         vec3 dark = vec3(0.62f), vec3 light = vec3(1.08f), Stuff stuff = Stuff::Fur) {
    const float inked = w.close ? 0.35f : 0.0f;       // from afar the lines would drown the fur
    if (w.tiny) count = count * 17 / 100, width *= 2.3f, dark = glm::mix(dark, light, 0.35f), light = glm::mix(light, dark, 0.30f);        // or it would glitter
    else if (!w.close) count = count * 42 / 100, width *= 1.45f;
    else count = count * 13 / 5, width *= 0.74f;
    const size_t until = w.s.i.size();
    const std::vector<engine::Spot> spots = engine::scatter(w.s, from, count, seed);
    for (size_t k = from; k < until; ++k) {             // the skin it grows from is covered in the same hair, lying flat
        engine::SkinVertex& v = w.s.v[w.s.i[k]];
        if (v.along[0] || v.along[1] || v.along[2] || v.bone[3] != static_cast<uint8_t>(stuff)) continue;
        const vec3 n = glm::normalize(vec3(v.normal[0], v.normal[1], v.normal[2])), way = comb(v.pos, n), flat = way - n * glm::dot(way, n);
        if (glm::dot(flat, flat) < 1e-6f) continue;
        const vec3 a = glm::normalize(flat) * 127.0f;
        v.along[0] = static_cast<int8_t>(a.x), v.along[1] = static_cast<int8_t>(a.y), v.along[2] = static_cast<int8_t>(a.z);
        for (int c = 0; c < 3; ++c) v.color[c] = static_cast<uint8_t>(static_cast<float>(v.color[c]) * 0.80f);
    }
    for (const engine::Spot& at : spots) {
        const auto h = static_cast<uint32_t>(&at - &at) + static_cast<uint32_t>(std::abs(at.p.x * 91000) + std::abs(at.p.y * 57000) + std::abs(at.p.z * 77000)) + seed;
        const float a = hash01(h), b = hash01(h + 1), len = length * (0.55f + 0.8f * a);
        const vec3 way = comb(at.p, at.n);
        if (way == vec3(0)) continue;
        vec3 dir = glm::normalize(way + (vec3(hash01(h + 2), hash01(h + 3), hash01(h + 4)) - 0.5f) * 0.55f);
        dir = glm::normalize(dir - at.n * std::min(0.0f, glm::dot(dir, at.n)) + at.n * 0.12f);
        Lock l;
        const vec3 stray = (vec3(hash01(h + 6), hash01(h + 7), hash01(h + 8)) - 0.5f) * len * 0.22f;
        const vec3 rise = at.p + dir * len * 0.52f + at.n * len * 0.24f, end = at.p + dir * len - at.n * len * 0.02f - vec3(0, len * 0.18f, 0) + stray;
        const int bits = w.close ? (length > 0.045f ? 5 : 3) : w.tiny ? 2 : 3;
        for (int k = 0; k <= bits; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(bits);
            l.spine.push_back(glm::mix(glm::mix(at.p - at.n * 0.003f, rise, t), glm::mix(rise, end, t), t));
        }
        l.width = width * (0.7f + 0.6f * b), l.thick = 0.26f, l.lie = at.n, l.sides = 3, l.blunt = 0.05f;
        const float tone = 0.84f + 0.32f * hash01(h + 5);
        l.root = dark * tone, l.tip = light * tone;
        engine::addLock(w.s, l, [&](vec3, vec3, Paint& p) { bind(p, at.v.bone[0], at.v.bone[1], static_cast<float>(at.v.bone[2]) / 255), p.stuff = static_cast<int>(stuff), p.ink = inked; }, 0.78f);
    }
}

inline void strand(Work& w, std::vector<vec3> pts, float width, float thick, vec3 lie, vec3 root, vec3 tip, const engine::Painter& paint, float blunt = 0, int sides = 5) {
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
    Paint probe;            // locks of hair share the light of the head they lie on, or each would shine like a cord
    if (paint) paint(pts[0], lie, probe);
    engine::addLock(w.s, {fine, width, thick, lie, root, tip, blunt, sides}, paint, probe.stuff == static_cast<int>(Stuff::Hair) && thick < 0.6f ? 0.62f : 0.15f);
}

// A band wound along points: thongs, belts, lashings.
inline void thong(Work& w, const std::vector<vec3>& pts, float r, const engine::Painter& paint, vec3 color, float flat = 0.6f, vec3 lie = {0, 0, 1}) {
    strand(w, pts, r, flat, lie, color, color, paint, 1, 6);
}

inline void bead(Work& w, vec3 c, vec3 r, const engine::Painter& paint, vec3 turn = {0, 0, 0}) {
    Clay k;
    k.ball(c, r, turn);
    const float cell = std::max(std::min({r.x, r.y, r.z}) * (w.close ? 0.42f : w.tiny ? 1.0f : 0.8f), 0.0014f);
    engine::cover(w.s, k, c - glm::max(r.x, glm::max(r.y, r.z)) - cell * 2, c + glm::max(r.x, glm::max(r.y, r.z)) + cell * 2, cell, {}, paint);
}

inline engine::Painter on(int a, int b, float share, Stuff m, float ink = 0.6f) {
    return [=](vec3, vec3, Paint& p) { bind(p, a, b, share), p.stuff = static_cast<int>(m), p.ink = ink; };
}

// Sculptors bind to few bones: ribs, hips, one for the upper arm. This hands what they made over to the whole skeleton and its muscles, see joints.cpp.
enum class Fit { Snug /* moves with the flesh under it */, Loose /* lies on it */, Face };
void articulate(Skin& s, Build b, Fit fit);
constexpr vec3 kChin(0, 0.932f, 0.022f);                // the point all faces are measured from

// The five kinds of beasts and what hangs on them, see creature.cpp.
void sculptBeast(Work& w, Wear id);

}  // namespace game
