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
    engine::addLock(w.s, {fine, width, thick, lie, root, tip, blunt, sides}, paint, 0.15f);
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

// The five kinds of beasts and what hangs on them, see creature.cpp.
void sculptBeast(Work& w, Wear id);

}  // namespace game
