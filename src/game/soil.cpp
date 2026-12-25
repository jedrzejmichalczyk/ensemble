#include "game/soil.h"
#include <algorithm>
#include <array>
#include <cmath>
#include "engine/mesh.h"

namespace game {
using glm::vec2, glm::vec3;
using sim::Map, sim::World, sim::Tile, sim::Type;

namespace {
constexpr int N = Map::N, kFine = 6;            // steps along the side of a tile that was dug

size_t corner(int x, int y) { return static_cast<size_t>(std::clamp(y, 0, N) * (N + 1) + std::clamp(x, 0, N)); }

float clod(vec2 p, uint32_t seed) {             // smooth noise, -1..1
    const vec2 cell = glm::floor(p), f = glm::smoothstep(vec2(0), vec2(1), p - cell);
    auto at = [&](int dx, int dy) {
        return engine::hash01(seed + static_cast<uint32_t>(static_cast<int>(cell.x) + dx + 4096) * 7349u + static_cast<uint32_t>(static_cast<int>(cell.y) + dy + 4096) * 9151u);
    };
    return glm::mix(glm::mix(at(0, 0), at(1, 0), f.x), glm::mix(at(0, 1), at(1, 1), f.x), f.y) * 2 - 1;
}

float pitOf(const World& w, Tile t) {           // how deep a pit lies open here
    const sim::Entity* o = Map::inside(t) ? w.occupantOf(t) : nullptr;
    if (o && o->type == Type::EarthHouse) return o->built() && sim::tileOf(o->pos).x + 1 == t.x && sim::tileOf(o->pos).y + 1 == t.y ? -0.42f : 0.0f;       // below 0: the way down to its door
    if (!o || (o->type != Type::TrapPit && o->type != Type::StoragePit && o->type != Type::RoastPit)) return 0;
    const float deep = o->type == Type::TrapPit ? 1.05f : o->type == Type::RoastPit ? 0.45f : 0.80f;
    if (!o->built()) return deep * std::clamp(static_cast<float>(o->progress) / static_cast<float>(sim::def(o->type).makeTicks), 0.0f, 1.0f);
    return (o->type == Type::TrapPit && o->amount) || (o->type == Type::RoastPit && !o->amount) ? deep : 0;
}
float hollow(float deep, vec2 q) {              // `deep` as above, q from the middle of the tile
    if (deep < 0) return -deep * glm::smoothstep(0.36f, 0.24f, std::abs(q.x - q.y) * 0.7071f) * glm::smoothstep(0.46f, -0.34f, (q.x + q.y) * 0.7071f);
    const vec2 s = q * q;
    return deep * (1 - glm::smoothstep(0.30f, 0.47f, std::pow(glm::dot(s, s), 0.25f)));
}

// The land around one spot: what the rules say of it, and how much of it was dug.
struct Spot {
    float land = 0, dug = 0, much = 0, loose = 0;       // height; how much of that people have added; 1 where they have dug at all; 1 where they left it uneven
};
Spot spotAt(const World& w, vec2 p) {
    const Map& m = w.map();
    const auto& dug = w.ground().dug;
    p = glm::clamp(p, vec2(0), vec2(static_cast<float>(N) - 0.0001f));
    const int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
    const float fx = p.x - static_cast<float>(x), fy = p.y - static_cast<float>(y);
    auto blend = [&](auto&& v) { return glm::mix(glm::mix(v(x, y), v(x + 1, y), fx), glm::mix(v(x, y + 1), v(x + 1, y + 1), fx), fy); };
    Spot s;
    s.land = blend([&](int a, int b) { return m.vertex(a, b).toFloat(); });
    if (!(dug[corner(x, y)] | dug[corner(x + 1, y)] | dug[corner(x, y + 1)] | dug[corner(x + 1, y + 1)])) return s;
    auto by = [&](int a, int b) { return static_cast<float>(dug[corner(a, b)]) / 100; };
    auto much = [&](int a, int b) { return std::min(std::abs(by(a, b)) / 0.12f, 1.0f); };
    s.much = blend(much);
    s.loose = blend([&](int a, int b) {
        const float here = by(a, b), most = std::max({std::abs(by(a - 1, b) - here), std::abs(by(a + 1, b) - here), std::abs(by(a, b - 1) - here), std::abs(by(a, b + 1) - here)});
        return much(a, b) * std::clamp(most / 0.6f, 0.12f, 1.0f);
    });
    // Round off what the grid of the tiles would leave with straight edges. Nothing moves where nobody dug, so the turf round about still fits.
    const auto cubic = [](float t) { return std::array{0.5f * ((2 - t) * t - 1) * t, 0.5f * ((3 * t - 5) * t * t + 2), 0.5f * ((4 - 3 * t) * t + 1) * t, 0.5f * (t - 1) * t * t}; };
    const auto across = cubic(fx), down = cubic(fy);
    float round = 0;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) round += across[static_cast<size_t>(i)] * down[static_cast<size_t>(j)] * m.vertex(std::clamp(x + i - 1, 0, N), std::clamp(y + j - 1, 0, N)).toFloat();
    const float was = s.land;
    s.land = glm::mix(s.land, round, s.much * 0.85f) + s.loose * (clod(p * 2.3f, 5) * 0.055f + clod(p * 6.1f, 6) * 0.030f);
    s.dug = blend(by) + s.land - was;
    return s;
}

float holeAt(const World& w, vec2 p) {
    const Tile t{static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y))};
    const float deep = pitOf(w, t);
    return deep != 0 ? hollow(deep, p - vec2(t.x, t.y) - 0.5f) : 0.0f;
}
}  // namespace

float landAt(const World& w, vec2 p) { return spotAt(w, p).land - holeAt(w, p); }

float turned(const World& w, Tile t) {
    int most = 0;
    for (int k = 0; k < 4; ++k) most = std::max(most, std::abs(static_cast<int>(w.ground().dug[corner(t.x + k % 2, t.y + k / 2)])));
    return static_cast<float>(most) / 100;
}

void Soil::rock(std::vector<GroundVertex>& out) const {
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) if (crags_.at(x, y)) crags_.build(x, y, out);
}

void Soil::build(const World& w, int field, std::vector<GroundVertex>& out) const {
    const Map& m = w.map();
    const int x0 = field % kAcross * kSpan, y0 = field / kAcross * kSpan;
    auto plain = [&](int x, int y) { return GroundVertex{{static_cast<float>(x), m.vertex(x, y).toFloat(), static_cast<float>(y)}, crags_.smooth(x, y), crags_.foot(x, y), 0}; };
    for (int y = y0; y < y0 + kSpan; ++y)
        for (int x = x0; x < x0 + kSpan; ++x) {
            if (crags_.at(x, y)) continue;
            const GroundVertex a = plain(x, y), b = plain(x, y + 1), c = plain(x + 1, y + 1), d = plain(x + 1, y);
            if (turned(w, {x, y}) <= 0 && pitOf(w, {x, y}) == 0) {
                if (std::abs(a.pos.y - c.pos.y) > std::abs(b.pos.y - d.pos.y)) for (const auto& q : {a, b, d, b, c, d}) out.push_back(q);     // see Crags::build
                else for (const auto& q : {a, b, c, a, c, d}) out.push_back(q);
                continue;
            }
            std::array<GroundVertex, (kFine + 1) * (kFine + 1)> fine;
            for (int j = 0; j <= kFine; ++j)
                for (int i = 0; i <= kFine; ++i) {
                    const vec2 f = vec2(i, j) / static_cast<float>(kFine), p = vec2(x, y) + f;
                    const Spot s = spotAt(w, p);
                    auto hole = [&](vec2 q) { return hollow(pitOf(w, {x, y}), q - vec2(x, y) - 0.5f); };
                    auto high = [&](vec2 q) { return spotAt(w, q).land - hole(q); };
                    auto blend = [&](auto&& v) { return glm::mix(glm::mix(v(a), v(d), f.x), glm::mix(v(b), v(c), f.x), f.y); };
                    constexpr float e = 0.07f;
                    const vec3 turf = glm::normalize(blend([](const GroundVertex& v) { return v.normal; })), earth = glm::normalize(vec3(high(p - vec2(e, 0)) - high(p + vec2(e, 0)), 2 * e, high(p - vec2(0, e)) - high(p + vec2(0, e))));
                    const float deep = hole(p);
                    fine[static_cast<size_t>(j * (kFine + 1) + i)] = {{p.x, s.land - deep, p.y}, glm::normalize(glm::mix(turf, earth, glm::smoothstep(0.0f, 0.30f, std::max(s.much, deep * 6)))),
                                                                      blend([](const GroundVertex& v) { return v.foot; }), s.dug - deep};
                }
            for (int j = 0; j < kFine; ++j)
                for (int i = 0; i < kFine; ++i) {
                    auto at = [&](int di, int dj) -> const GroundVertex& { return fine[static_cast<size_t>((j + dj) * (kFine + 1) + i + di)]; };
                    const GroundVertex &p = at(0, 0), &q = at(0, 1), &r = at(1, 1), &s = at(1, 0);
                    if (std::abs(p.pos.y - r.pos.y) > std::abs(q.pos.y - s.pos.y)) for (const auto* v : {&p, &q, &s, &q, &r, &s}) out.push_back(*v);
                    else for (const auto* v : {&p, &q, &r, &p, &r, &s}) out.push_back(*v);
                }
        }
}

std::vector<int> Soil::changed(const World& w) {
    std::array<bool, static_cast<size_t>(kAcross) * kAcross> touched{};
    auto touch = [&](int x, int y, int reach) {     // whatever is rounded off with it
        for (int j = std::max(y - reach, 0) / kSpan; j <= std::min(y + reach, N - 1) / kSpan; ++j)
            for (int i = std::max(x - reach, 0) / kSpan; i <= std::min(x + reach, N - 1) / kSpan; ++i) touched[static_cast<size_t>(j * kAcross + i)] = true;
    };
    const auto& dug = w.ground().dug;
    sunk = dug != dug_;
    if (sunk) {
        for (int y = 0; y <= N; ++y)
            for (int x = 0; x <= N; ++x)
                if (dug[corner(x, y)] != dug_[corner(x, y)]) touch(x, y, 2);
        dug_ = dug;
    }
    std::vector<uint8_t> pits(pits_.size());
    for (const sim::Entity& e : w.entities()) {
        if (e.type != Type::TrapPit && e.type != Type::StoragePit && e.type != Type::RoastPit && e.type != Type::EarthHouse) continue;
        const int in = e.type == Type::EarthHouse;
        const Tile t{sim::tileOf(e.pos).x + in, sim::tileOf(e.pos).y + in};
        pits[static_cast<size_t>(Map::idx(t))] = static_cast<uint8_t>(std::lround(std::abs(pitOf(w, t)) * 30));
    }
    if (pits != pits_) {
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (const auto i = static_cast<size_t>(Map::idx({x, y})); pits[i] != pits_[i]) touch(x, y, 0);
        pits_ = std::move(pits);
    }
    std::vector<int> out;
    for (size_t i = 0; i < touched.size(); ++i) if (touched[i]) out.push_back(static_cast<int>(i));
    return out;
}

}  // namespace game
