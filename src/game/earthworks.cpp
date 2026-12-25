#include "game/earthworks.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <span>

namespace game {
using namespace sim;
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>();
constexpr Tile kWays[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}};       // the last four aslant

vec2 middle(Tile t) { return {static_cast<float>(t.x) + 0.5f, static_cast<float>(t.y) + 0.5f}; }

// Which ways a wall goes on from here. `more`: tiles where one is planned.
struct Joints { Tile way[8]; int n = 0; };
Joints jointsOf(const World& w, Tile t, std::span<const Tile> more = {}) {
    const auto wall = [&](int dx, int dy) {
        const Tile u{t.x + dx, t.y + dy};
        if (std::find(more.begin(), more.end(), u) != more.end()) return true;
        const Entity* o = Map::inside(u) ? w.occupantOf(u) : nullptr;
        return o && isBarrier(o->type);
    };
    Joints j;
    for (const Tile d : kWays)
        if (wall(d.x, d.y) && (!d.x || !d.y || (!wall(d.x, 0) && !wall(0, d.y)))) j.way[j.n++] = d;
    if (j.n > 1) return j;
    // An end: up to a rock or the water if there is any, else straight on, so that nothing slips past.
    const auto shut = [&](Tile d) { return !w.map().passableGround({t.x + d.x, t.y + d.y}); };
    Tile on = j.n ? Tile{-j.way[0].x, -j.way[0].y} : Tile{0, 1};
    if (!j.n) {
        for (const Tile d : {Tile{1, 0}, Tile{0, 1}}) if (shut(d) || shut({-d.x, -d.y})) { on = d; break; }
        j.way[j.n++] = {-on.x, -on.y};
    } else if (!shut(on)) {
        for (const Tile d : std::span(kWays).first(4)) if (shut(d) && !(d.x == j.way[0].x && d.y == j.way[0].y)) { on = d; break; }
    }
    j.way[j.n++] = on;
    return j;
}

// Half a tile of wall from `at` towards its edge, along the slope of the ground; `lean` tips it over.
mat4 half(const Ctx& c, vec3 at, Tile way, float tall, float lean) {
    const vec3 d = vec3(way.x, 0, way.y);
    const float edge = c.ground(vec2(at.x, at.z) + vec2(d.x, d.z) * 0.5f), across = 1 / glm::length(d);
    const vec3 side = vec3(d.z, 0, -d.x) * across;
    return mat4(vec4(side, 0), vec4(vec3(0, tall * std::cos(lean), 0) + side * (tall * std::sin(lean)), 0), vec4(d + vec3(0, (edge - at.y) * 2, 0), 0), vec4(at, 1));
}

void wall(Ctx& c, Type type, vec3 at, const Joints& j, vec4 tint, vec4 params, float lean) {
    const uint32_t spot = static_cast<uint32_t>(at.x) * 71u + static_cast<uint32_t>(at.z) * 193u;
    for (int i = 0; i < j.n; ++i) {
        const uint32_t h = spot + static_cast<uint32_t>(j.way[i].x * 3 + j.way[i].y + 5) * 29u;
        const bool other = hash01(h) < 0.5f;
        c.out.add(type == Type::Fence ? other ? M::FenceB : M::FenceA : other ? M::PalisadeB : M::PalisadeA, instance(half(c, at, j.way[i], 0.94f + 0.12f * hash01(h + 1), lean), tint, params));
    }
}

// A gate stands in line with the wall it is in.
float gateYaw(const Joints& j) {
    vec2 along(0);
    for (int i = 0; i < j.n; ++i) {
        const vec2 d(j.way[i].x, j.way[i].y);
        along += glm::dot(d, along) < 0 ? -d : d;
    }
    return glm::length(along) < 0.1f ? 0.0f : std::atan2(along.x, along.y);
}

bool knownTo(const World& w, const Entity& e, const ViewState& v) { return v.revealAll || !w.secret(e, v.player); }

}  // namespace

bool Earthworks::owns(Type t) { return isBarrier(t) || isEarthwork(t) || t == Type::StoragePit || t == Type::TrapPit || t == Type::RoastPit || t == Type::EarthHouse; }

float Earthworks::height(Type t) {
    switch (t) {
        case Type::EarthHouse: return 1.25f;
        case Type::Palisade: return 1.60f;
        case Type::Gate: return 1.85f;
        case Type::Fence: return 1.05f;
        default: return 0.35f;
    }
}

// How far the door stands open: for its own people and their friends, away from whoever comes.
float Earthworks::swing(Ctx& c, const Entity& gate, vec3 at, vec3 across) {
    Door& d = doors_[gate.id.v];
    if (c.time - d.seen > 0.5f) d.open = 0;
    d.seen = c.time;
    float want = 0;
    for (const Entity& e : c.w.entities()) {
        if (!isHuman(e.type) || e.within || !c.w.lets(gate, gaitOf(e.type, e.owner))) continue;
        const vec3 off(e.pos.x.toFloat() - at.x, 0, e.pos.y.toFloat() - at.z);
        if (glm::dot(off, off) > 1.35f * 1.35f) continue;
        if (d.open < 0.05f) d.way = glm::dot(off, across) > 0 ? -1.0f : 1.0f;
        want = 1;
    }
    d.open += (want - d.open) * std::min(1.0f, c.dt * (want > 0 ? 7.0f : 3.0f));
    return d.open * d.way;
}

void Earthworks::draw(Ctx& c, const Entity& e, vec3 at) {
    if (!knownTo(c.w, e, c.view)) return;
    const Def& d = def(e.type);
    const vec4 tint(tribeColor(e.owner), 1);
    vec4 params(static_cast<float>(e.seed % 100) * 0.1f, 0, 1e6f, 1);
    const Tile t = tileOf(e.pos);
    const float done = e.built() ? 1.0f : glm::clamp(static_cast<float>(e.progress) / static_cast<float>(d.makeTicks), 0.0f, 1.0f), high = height(e.type);
    const auto peg = [&](vec2 p, uint32_t n) { c.out.add(M::Peg, instance(place({p.x, c.ground(p), p.y}, hash01(e.seed + n) * 6.28f, 0.9f + 0.2f * hash01(e.seed + n + 1)), tint)); };
    const auto shadow = [&](float size, float dark) { c.out.decals.push_back({at + vec3(0, 0.03f, 0), size, {0.07f, 0.045f, 0.03f, dark}, Shadow, 0, 0, 1}); };

    if (isEarthwork(e.type)) {                      // the land itself is the picture; pegs tell how far it shall go
        const auto more = [&](Tile way) { const Entity* o = c.w.occupantOf({t.x + way.x, t.y + way.y}); return o && o->type == e.type; };
        const vec2 mid = middle(t);
        for (uint32_t k = 0; k < 4; ++k) {
            const Tile a{k % 2 ? 1 : -1, 0}, b{0, k / 2 ? 1 : -1};
            const bool edge = e.type == Type::Ditch ? more(a) != more(b) && (t.x + t.y) % 3 == 0 : !more(a) && !more(b);
            if (edge || (!more(a) && !more(b))) peg(mid + vec2(static_cast<float>(a.x), static_cast<float>(b.y)) * 0.44f, k * 7);
        }
        return;
    }
    if (!e.built() && done < 1) params.z = at.y + 0.04f + high * done;        // it grows out of the ground
    const float health = static_cast<float>(e.hp) / static_cast<float>(d.hp), hurt = glm::clamp((0.7f - health) / 0.7f, 0.0f, 1.0f);
    if (e.built()) params.w = 1 - 0.3f * hurt;

    if (isBarrier(e.type)) {
        const Joints j = jointsOf(c.w, t);
        if (!e.built()) {
            if (e.type != Type::Fence && done < 0.8f) c.out.add(M::LogBundle, instance(place(at + vec3(0.12f, 0.10f, -0.10f), hash01(e.seed) * 6.28f, 1.25f * (1 - 0.5f * done)), {1, 1, 1, 1}));
            if (done <= 0.02f) peg({at.x, at.z}, 1);
        }
        if (e.type != Type::Gate) {
            wall(c, e.type, at, j, tint, params, hurt * 0.34f * (e.seed & 1 ? 1.0f : -1.0f));
            return;
        }
        const float yaw = gateYaw(j), wide = std::abs(std::sin(yaw * 2)) > 0.5f ? 1.32f : 1.0f;
        mat4 base = place(at, yaw);
        base = glm::rotate(base, hurt * 0.16f, vec3(0, 0, 1)) * glm::scale(mat4(1), vec3(1, 1, wide));
        c.out.add(M::Gate, instance(base, tint, params));
        if (e.built()) {
            const float open = swing(c, e, at, vec3(std::cos(yaw), 0, -std::sin(yaw)));
            c.out.add(M::GateDoor, instance(glm::rotate(glm::translate(base, vec3(0, 0, -0.33f)), open * 1.45f, vec3(0, 1, 0)), tint, params));
        }
        return;
    }

    if (e.type == Type::EarthHouse) {
        mat4 base = place(at, 0);
        if (e.built()) {
            shadow(2.2f, 0.45f);
            base = glm::scale(base, vec3(1, 1 - 0.25f * hurt, 1));
            c.out.add(M::EarthHouse, instance(base, tint, params));
            if (c.w.night() || c.w.temperature() < 6)
                for (int i = static_cast<int>(2.4f * c.dt + Effects::random()); i > 0; --i)
                    c.fx.spawn({.look = {at + vec3(-0.1f, 1.0f, -0.1f) - Camera::forward() * c.fx.forward, 0.20f, {0.40f, 0.37f, 0.34f, 0.40f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                                .velocity = c.fx.wind * Effects::random(0.6f, 1.2f) + vec3(0, 0.45f, 0), .drag = 0.05f, .life = Effects::random(5, 8), .grow = 0.13f});
            return;
        }
        for (uint32_t k = 0; k < 4; ++k) peg(vec2(at.x, at.z) + vec2(k % 2 ? 1.4f : -1.4f, k / 2 ? 1.4f : -1.4f), k * 7);
        if (done <= 0) return;
        const float dug = std::min(done * 2.5f, 1.0f);                         // first a hollow and a heap, then rafters, then turf
        c.out.decals.push_back({at + vec3(0, 0.05f, 0), 1.55f * dug, {0.20f, 0.14f, 0.09f, 0.85f}, Puff, 0, 0.3f, 1});
        c.out.add(M::Earth, instance(glm::scale(place(at + vec3(-1.15f, 0, -1.05f), 0.7f), vec3(0.7f + 0.8f * dug) * (1 - 0.7f * std::max(0.0f, done * 2 - 1)))));
        if (done > 0.3f) {
            c.out.add(M::Scaffold, instance(glm::scale(base, vec3(2.3f, 0.95f, 2.3f)), tint));
            params.z = at.y + high * (done - 0.3f) / 0.7f;
            c.out.add(M::EarthHouse, instance(base, tint, params));
        }
        return;
    }

    // --- pits
    if (!e.built()) {
        if (done <= 0.03f) peg({at.x, at.z}, 1);
        if (done > 0) c.out.add(M::Earth, instance(place(at + vec3(-0.52f, 0, -0.42f), 0.8f + hash01(e.seed), 0.25f + 0.55f * done)));
        return;
    }
    const mat4 base = place(at, 0);
    if (e.type == Type::StoragePit) {
        shadow(0.66f, 0.35f);
        c.out.add(M::PitLid, instance(base, tint, params));
    } else if (e.type == Type::RoastPit) {
        // Below the edge of the pit `at` is its bottom.
        const vec3 rim(at.x, c.ground({at.x + 0.49f, at.z}), at.z);
        const mat4 top = place(rim, 0);
        c.out.add(M::RoastPit, instance(top, tint, params));
        const float clock = static_cast<float>(c.w.dayTick()), since = e.landedAt ? static_cast<float>(c.w.now() - e.landedAt) / kTicksPerSecond : 1e6f;
        const float heat = e.fuel ? glm::clamp((clock - static_cast<float>(sim::kStoke)) / 400.0f, 0.0f, 1.0f) : glm::clamp(1 - since / 45, 0.0f, 1.0f);
        if (!e.amount) c.out.add(M::RoastStones, instance(top, vec4(glm::mix(vec3(0.55f), vec3(1.0f, 0.30f, 0.06f), heat), 1), {0, 0.85f * heat, 1e6f, 1}));
        else c.out.add(M::RoastMound, instance(top, tint, params));
        if (e.amount || since < 25)
            for (int i = static_cast<int>((e.amount ? 2.6f : 6.0f) * c.dt + Effects::random()); i > 0; --i)      // steam
                c.fx.spawn({.look = {rim + vec3(Effects::random(-0.25f, 0.25f), 0.30f, Effects::random(-0.25f, 0.25f)) - Camera::forward() * c.fx.forward, 0.13f, {0.86f, 0.85f, 0.82f, 0.30f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                            .velocity = c.fx.wind * Effects::random(0.5f, 1.0f) + vec3(0, Effects::random(0.4f, 0.7f), 0), .drag = 0.05f, .life = Effects::random(2.5f, 4.5f), .grow = 0.14f});
    } else {
        c.out.add(e.amount ? M::PitBroken : M::PitCover, instance(glm::translate(base, vec3(0, e.amount ? c.ground({at.x + 0.49f, at.z}) - at.y : 0.0f, 0)), tint, params));      // the rim, not the bottom
    }
}

void Earthworks::ghost(Ctx& c, const Ghost& g) {
    const vec4 good(0.86f, 0.76f, 0.58f, 0.55f), bad(0.8f, 0.07f, 0.02f, 0.55f);
    const vec4 params(0, 0, 1e6f, 1.5f);
    for (size_t i = 0; i < g.tiles.size(); ++i) {
        const Tile t = g.tiles[i];
        const bool fine = g.fits[i];
        const vec2 p = middle(t);
        const vec3 at(p.x, c.ground(p), p.y);
        if (isBarrier(g.type) && fine) {
            const Joints j = jointsOf(c.w, t, g.tiles);
            if (g.type == Type::Gate) c.out.add(M::Gate, instance(place(at, gateYaw(j)), good, params));
            else wall(c, g.type, at, j, good, params, 0);
        }
        const vec4 mark = !fine ? vec4(0.8f, 0.1f, 0.04f, 0.6f) : g.type == Type::Ditch ? vec4(0.10f, 0.06f, 0.03f, 0.75f) : vec4(0.95f, 0.86f, 0.64f, 0.40f);
        c.out.decals.push_back({{p.x, std::max(at.y, 0.0f) + 0.06f, p.y}, 0.50f, mark, Puff, 0, 0, 1});
        if (!isBarrier(g.type) || !fine)                                           // chalk, so that it shows in the shade as well
            c.out.decals.push_back({{p.x, std::max(at.y, 0.0f) + 0.07f, p.y}, 0.46f, fine ? vec4(0.96f, 0.92f, 0.82f, 0.9f) : vec4(0.9f, 0.12f, 0.05f, 0.9f), Ring, 0, engine::hash01(static_cast<uint32_t>(t.x * 131 + t.y)), 1});
        if (g.type != Type::Ditch || !fine) continue;
        const vec2 b = p + vec2(g.bank[i].x, g.bank[i].y) * 1.5f;                     // the earth goes there
        c.out.decals.push_back({{b.x, std::max(c.ground(b), 0.0f) + 0.06f, b.y}, 0.55f, {0.93f, 0.80f, 0.52f, 0.38f}, Puff, 0, 0, 1});
    }
    if (g.type != Type::EarthHouse && g.type != Type::StoragePit && g.type != Type::TrapPit && g.type != Type::RoastPit) return;
    const float size = static_cast<float>(def(g.type).footprint);
    const vec2 p(static_cast<float>(g.corner.x) + size / 2, static_cast<float>(g.corner.y) + size / 2);
    c.out.add(g.type == Type::EarthHouse ? M::EarthHouse : g.type == Type::StoragePit ? M::PitLid : g.type == Type::RoastPit ? M::RoastPit : M::PitCover, instance(place({p.x, c.ground(p), p.y}, 0), g.allowed ? good : bad, {0, 0, 1e6f, g.allowed ? 1.5f : 0.6f}));
}

void Earthworks::fall(Ctx& c, Type type, vec3 at, int owner, float since) {
    const float down = std::min(since / 0.9f, 1.0f), k = down * down;
    const vec4 tint(tribeColor(owner), 1 - smooth01((since - 2.5f) / 1.5f)), params(0, 0, 1e6f, 0.8f);
    at.y -= 0.12f * k;
    if (type == Type::Fence || type == Type::Palisade) wall(c, type, at, jointsOf(c.w, {static_cast<int>(at.x), static_cast<int>(at.z)}), tint, params, 1.45f * k);
    else if (type == Type::Gate) c.out.add(M::Gate, instance(glm::rotate(place(at, gateYaw(jointsOf(c.w, {static_cast<int>(at.x), static_cast<int>(at.z)}))), 1.45f * k, vec3(0, 0, 1)), tint, params));
    else if (type == Type::EarthHouse) c.out.add(M::EarthHouse, instance(glm::scale(place(at, 0), vec3(1 + 0.06f * k, 1 - 0.72f * k, 1 + 0.06f * k)), tint, params));
    else if (type == Type::StoragePit) c.out.add(M::PitLid, instance(glm::scale(place(at, 0), vec3(1, 1 - 0.8f * k, 1)), tint, params));
}

}  // namespace game
