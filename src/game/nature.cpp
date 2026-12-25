// Everything that grows or lies about: trees and how they come down, berries, flint,
// fish under the water and the small cover that keeps the ground from looking bare. Their shapes are made in growth.cpp.
#include "game/parts.h"
#include "game/soil.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

// --- the living scene ------------------------------------------------------------------------

namespace {
constexpr float kTau = glm::two_pi<float>();
constexpr float kFarCrowns = 26;        // from this height of the view single twigs cannot be told apart
constexpr uint32_t kStumpTicks = 240 * kTicksPerSecond;
constexpr uint32_t kStumpFade = 10 * kTicksPerSecond;
constexpr size_t kMaxStumps = 400;
constexpr float kLie = 2.9f;            // from the foot of a fallen trunk to where the tip rests

enum class Species : uint8_t { Pine, Birch, Dead };
struct Look {
    Species species;
    float size, tall, yaw;
    vec2 lean;                          // radians towards sim x,y
};

Look lookOf(const World& w, vec2 pos, uint32_t seed) {
    const Tile t{static_cast<int>(pos.x), static_cast<int>(pos.y)};
    const float forest = Map::inside(t) ? static_cast<float>(w.map().forest[static_cast<size_t>(Map::idx(t))]) / 255 : 0;
    const float birches = forest < 0.3f ? 0.38f : forest < 0.6f ? 0.18f : 0.05f;
    const float pick = hash01(seed);
    const Species s = pick < 0.05f ? Species::Dead : pick < 0.05f + birches ? Species::Birch : Species::Pine;
    return {s, treeSize(seed), treeSize(seed) * treeTall(seed), hash01(seed + 2) * kTau,
            vec2(hash01(seed + 3) - 0.5f, hash01(seed + 4) - 0.5f) * 0.13f};
}

vec3 polar(float angle, float radius, float y) { return {std::cos(angle) * radius, y, std::sin(angle) * radius}; }
vec3 flat3(vec2 v, float y = 0) { return {v.x, y, v.y}; }
vec2 toVec(Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }

// Leans things standing on the Y axis; the length of `tilt` is the angle.
mat4 tipped(vec2 tilt) {
    const float a = glm::length(tilt);
    return a < 1e-5f ? mat4(1) : glm::rotate(mat4(1), a, vec3(tilt.y, 0, -tilt.x) / a);
}
mat4 moved(vec3 p) { return glm::translate(mat4(1), p); }
mat4 turned(float yaw) { return glm::rotate(mat4(1), yaw, vec3(0, 1, 0)); }
mat4 scaled(vec3 s) { return glm::scale(mat4(1), s); }

float noise(vec2 p, uint32_t seed) {
    const vec2 i = glm::floor(p);
    vec2 f = p - i;
    f = f * f * (3.0f - 2.0f * f);
    auto v = [&](int dx, int dy) {
        return hash01(seed + static_cast<uint32_t>(static_cast<int>(i.x) + dx) * 7349u + static_cast<uint32_t>(static_cast<int>(i.y) + dy) * 9151u);
    };
    return glm::mix(glm::mix(v(0, 0), v(1, 0), f.x), glm::mix(v(0, 1), v(1, 1), f.x), f.y);
}

// How much of the ground is under dwarf birch and crowberry here: as in shaders/meadow.glsl, so that the bushes stand in their own colour.
float heathAt(vec2 xz) {
    auto h = [](vec2 p) {
        vec3 q = glm::fract(vec3(p.x, p.y, p.x) * 0.1031f);
        q += glm::dot(q, vec3(q.y, q.z, q.x) + 33.33f);
        return glm::fract((q.x + q.y) * q.z);
    };
    auto value = [&](vec2 p) {
        const vec2 i = glm::floor(p), f = p - i, u = f * f * (3.0f - 2.0f * f);
        return glm::mix(glm::mix(h(i), h(i + vec2(1, 0)), u.x), glm::mix(h(i + vec2(0, 1)), h(i + vec2(1, 1)), u.x), u.y);
    };
    const vec2 warp = vec2(value(xz * 1.3f), value(xz * 1.3f + 5.2f)) - 0.5f;
    const float small = value(xz * 2.1f + warp) * 0.6f + value(xz * 5.3f) * 0.4f;
    float broad = 0, a = 0.5f;
    vec2 p = xz * 0.31f + 57.0f;
    for (int i = 0; i < 4; ++i) broad += a * value(p), p = p * 2.03f + 17.1f, a *= 0.5f;
    return glm::smoothstep(0.565f, 0.630f, broad / 0.9375f * 0.72f + small * 0.28f);
}

class Nature : public Part {
    struct Memory {
        Type type = Type::None;
        vec2 pos{0};
        uint32_t seed = 0;
        float hitAt = -1e6f;            // tick of the last blow
        vec2 from{0.7f, 0.7f};          // towards whoever struck it
        bool fresh = false;             // the blow has not thrown its bits yet
        bool landed = false;
        int leap = -1;                  // shoals: the last jump that splashed, and how far it got
    };
    struct Stump {
        vec2 pos;
        uint32_t seed, at;
    };
    struct Tuft {
        vec3 pos;
        float yaw, size, rank;
        M mesh;
    };

    std::unordered_map<uint32_t, Memory> memory_;
    std::unordered_map<uint32_t, float> sheer_;             // trees that let somebody behind them be seen: how solid they still are
    std::deque<Stump> stumps_;
    std::vector<vec2> mine_;            // everyone and everything worth seeing
    std::vector<Tuft> cover_;           // sorted by tile
    std::vector<uint32_t> first_;       // tile -> first tuft, N*N+1 entries
    std::vector<uint8_t> shore_;

    bool owns(Type t) const override { return t == Type::Tree || t == Type::BerryBush || t == Type::Flint || t == Type::Shoal || t == Type::Reeds || t == Type::Hazel; }

    Memory& remember(const Entity& e) {
        Memory& m = memory_[e.id.v];
        m.type = e.type;
        m.pos = toVec(e.pos);
        m.seed = e.seed;
        return m;
    }

    void onEvent(const World& w, const Event& ev) override {
        if (ev.kind != Event::Strike) return;
        const Entity* e = w.find(ev.target);
        if (!e || !owns(e->type)) return;
        Memory& m = remember(*e);
        m.hitAt = static_cast<float>(w.now());
        m.fresh = true;
        if (const Entity* by = w.find(ev.who)) {
            const vec2 d = toVec(by->pos) - toVec(e->pos);
            if (glm::length(d) > 0.01f) m.from = glm::normalize(d);
        }
    }

    // --- once a frame ----------------------------------------------------------------------------

    void begin(Ctx& c) override {
        if (first_.empty()) scatter(c);
        mine_.clear();
        for (const Entity& e : c.w.entities())
            if ((isMobile(e.type) || e.owner) && c.seen(toVec(e.pos))) mine_.push_back(toVec(e.pos));
        std::erase_if(memory_, [&](const auto& entry) {
            if (c.w.find(Id{entry.first})) return false;
            const Memory& m = entry.second;
            if (m.type == Type::Tree) {
                stumps_.push_back({m.pos, m.seed, c.w.now()});
                if (stumps_.size() > kMaxStumps) stumps_.pop_front();
            }
            return true;
        });
        if (c.snow > 0.4f)                      // where the seals keep the ice open
            for (const Map::Hole& h : c.w.map().holes) {
                const vec2 shore = toVec(h.shore), p = glm::mix(shore, toVec(h.sea), 0.5f) + glm::normalize(toVec(h.sea) - shore) * 1.15f;       // a step from where they lie
                const vec3 at = flat3(p, std::max(c.ground(p), 0.0f) + 0.05f);
                if (!c.onScreen(at, 1) || !(c.view.revealAll || c.w.explored(c.view.player, tileOf(h.shore)))) continue;
                c.out.particles.push_back({at, 0.85f, vec4(vec3(0.62f, 0.72f, 0.84f) * (1 - 0.68f * c.night), 0.55f * c.snow), Shadow, 0, 0, 1});        // over the ice, not under it
                c.out.particles.push_back({at + vec3(0, 0.01f, 0), 0.55f, {0.010f, 0.022f, 0.045f, 0.97f * c.snow}, Shadow, 0, 0, 1});
            }
        while (!stumps_.empty() && c.w.now() > stumps_.front().at + kStumpTicks + kStumpFade) stumps_.pop_front();
        for (const Stump& s : stumps_) drawOldStump(c, s);
        if (!c.view.alone) drawCover(c);
    }

    void drawOldStump(Ctx& c, const Stump& s) {
        const Tile t{static_cast<int>(s.pos.x), static_cast<int>(s.pos.y)};
        const vec3 at = flat3(s.pos, c.ground(s.pos));
        if (!c.onScreen(at, 1) || !(c.view.revealAll || c.w.explored(c.view.player, t)) || c.w.occupantOf(t)) return;
        const Look l = lookOf(c.w, s.pos, s.seed);
        const float age = static_cast<float>(c.w.now() - s.at);
        const float fade = 1 - glm::clamp((age - kStumpTicks) / kStumpFade, 0.0f, 1.0f);
        stump(c, at, l, fade);
    }

    static void stump(Ctx& c, vec3 at, const Look& l, float opacity = 1) {
        const float bright = l.species == Species::Birch ? 1.55f : l.species == Species::Dead ? 1.2f : 1.0f;
        c.out.add(c.cam.height > kFarCrowns ? M::StumpFar : M::Stump, instance(moved(at) * turned(l.yaw) * scaled(vec3(l.size)), {1, 1, 1, opacity}, {0, 0, 1e6f, bright}));
    }

    // --- entities --------------------------------------------------------------------------------

    void draw(Ctx& c, const Entity& e, vec3 at, float) override {
        switch (e.type) {
            case Type::Tree: tree(c, e, at); break;
            case Type::BerryBush: bush(c, e, at); break;
            case Type::Flint: flint(c, e, at); break;
            case Type::Reeds: cattails(c, e, at); break;
            case Type::Hazel: hazel(c, e, at); break;
            default: shoal(c, e, at); break;
        }
    }

    static float now(const Ctx& c) { return static_cast<float>(c.w.now()) + c.alpha; }

    // Damped swing after a blow, in radians away from the striker.
    static float shudder(float ticksSince, float strength) {
        const float t = std::max(ticksSince, 0.0f) / kTicksPerSecond;
        return t > 1.5f ? 0 : strength * std::exp(-3.8f * t) * std::sin(t * 27);
    }

    static void flutter(Ctx& c, vec3 from, float spread, int n, vec4 color, float size) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random() * kTau, r = Effects::random() * spread;
            c.fx.spawn({.look = {from + polar(a, r, Effects::random(-0.3f, 0.3f)), size * Effects::random(0.7f, 1.3f), color, Leaf, a, Effects::random(), 0},
                        .velocity = polar(a, 0.25f, Effects::random(-0.1f, 0.35f)),
                        .gravity = 0.9f, .drag = 1.6f, .life = Effects::random(2.2f, 3.6f), .spin = Effects::random(-4, 4),
                        .settle = true});
        }
    }

    static void chips(Ctx& c, vec3 from, vec2 toward, int n, vec4 color, float size) {
        for (int i = 0; i < n; ++i)
            c.fx.spawn({.look = {from, size * Effects::random(0.6f, 1.3f), color, Chip, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(toward * Effects::random(0.4f, 1.4f), Effects::random(0.6f, 2.0f)) +
                                    vec3(Effects::random(-0.6f, 0.6f), 0, Effects::random(-0.6f, 0.6f)),
                        .gravity = 6, .life = Effects::random(0.8f, 1.6f), .spin = Effects::random(-9, 9), .settle = true});
    }

    static vec4 foliage(Species s) {
        return s == Species::Pine ? vec4(0.045f, 0.075f, 0.050f, 1) : s == Species::Birch ? vec4(0.34f, 0.19f, 0.06f, 1) : vec4(0.13f, 0.10f, 0.07f, 1);
    }

    void tree(Ctx& c, const Entity& e, vec3 at) {
        Look l = lookOf(c.w, toVec(e.pos), e.seed);
        const auto tile = static_cast<size_t>(Map::idx(tileOf(e.pos)));
        const int alight = c.w.ground().fire[tile];
        if (e.burnt || e.drifted() || (alight && alight < 6)) l.species = Species::Dead;     // the needles go first
        const float soot = e.burnt || alight ? 0.30f : e.drifted() ? 1.7f : 1.0f;
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const vec2 from = m ? m->from : vec2(0.707f);
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float s = l.size;
        const vec3 top = at + vec3(0, kStumpTop * s, 0);
        const float wind = hash01(e.seed + 9) * kTau;

        const float weakened = glm::clamp((static_cast<float>(e.fell) - 4) / (kFellStrokes - 5), 0.0f, 1.0f);
        vec2 tilt = l.lean - from * (0.1f * weakened * weakened);
        vec3 pivot = top;
        float length = l.tall, girth = s, crown = s, squash = 0;
        mat4 press(1);
        if (!e.drifted()) stump(c, at, l);

        if (!e.felled()) {
            tilt -= from * shudder(since, 0.085f);
        } else {
            const vec2 dir = toVec(e.fallDir), here = toVec(e.pos);
            const vec2 footAt = here + dir * 0.24f, tipAt = here + dir * (0.24f + kLie * l.tall);
            const vec3 foot = flat3(footAt, std::max(c.ground(footAt), 0.0f) + 0.14f * s);
            const vec3 rest = glm::normalize(flat3(tipAt, std::max(c.ground(tipAt), 0.0f) + 0.2f * s) - foot);
            // The rules swing it down; here it only shivers in its fibres, and rebounds once from the ground.
            const float flat = std::acos(glm::clamp(rest.y, -1.0f, 1.0f));
            const float after = e.landedAt ? (now(c) - static_cast<float>(e.landedAt)) / kTicksPerSecond : -1.0f;
            float angle = flat;
            if (after < 0) angle = std::min(flat, e.hinge.lean.toFloat() - e.hinge.swing.toFloat() * (1 - c.alpha) / kTicksPerSecond);
            else angle -= std::min(0.16f, 0.05f * e.hinge.swing.toFloat()) * std::exp(-5.0f * after) * std::abs(std::sin(after * 11));
            const float t = glm::clamp(angle / flat, 0.0f, 1.0f);
            tilt = glm::mix(tilt, vec2(0), smooth01(t * 6)) + dir * angle + vec2(-dir.y, dir.x) * (0.02f * std::sin(now(c) * 0.9f) * (1 - t));
            pivot = glm::mix(top, foot, smooth01((t - 0.45f) / 0.55f));
            const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Tree).amount, 0.0f, 1.0f);
            length = l.tall * (0.3f + 0.7f * left);
            crown = s * smooth01((left - 0.15f) / 0.75f);
            squash = after < 0 ? smooth01((t - 0.86f) / 0.14f) : 1.0f;
            const vec3 d = flat3(dir);
            press = mat4(glm::mat3(1) - 0.5f * squash * glm::outerProduct(d, d));
            if (Memory& mem = remember(e); after >= 0 && !mem.landed) {
                mem.landed = true;
                if (after < 1) crash(c, l, pivot, rest, dir, length);
            }
            billets(c, e, dir, left, s);
        }

        const mat4 lean = moved(pivot) * tipped(tilt);
        const mat4 trunk = lean * turned(l.yaw) * scaled({girth, length, girth});
        // A tree that hides somebody thins out. The eye looks along (-1,-1).
        const vec2 here = toVec(e.pos);
        const float boughs = (l.species == Species::Pine ? 1.25f : 0.8f) * s, near = l.species == Species::Pine ? -0.7f * s : 0.5f;      // a pine also reaches over who stands beside it
        const bool hides = !e.felled() && std::any_of(mine_.begin(), mine_.end(), [&](vec2 p) {
            const vec2 d = here - p;
            const float ahead = (d.x + d.y) * 0.7071f, aside = std::abs(d.x - d.y) * 0.7071f;
            return aside < boughs && ahead > near && ahead < 6.0f * l.tall;
        });
        // One sample of each pixel's four is left, however many leaves lie over each other: like gauze, without a pattern.
        const auto gauze = sheer_.find(e.id.v);
        float solid = gauze == sheer_.end() ? 1.0f : gauze->second;
        solid = c.dt <= 0 ? (hides ? 0.25f : 1.0f) : std::clamp(solid + (hides ? -2.2f : 1.6f) * c.dt, 0.25f, 1.0f);
        if (solid < 1) sheer_[e.id.v] = solid;
        else if (gauze != sheer_.end()) sheer_.erase(gauze);
        const Instance bole = instance(trunk, {1, 1, 1, solid}, {wind, 0, 1e6f, soot});
        const bool far = c.cam.height > kFarCrowns;
        const M bare = l.species == Species::Pine ? (far ? M::PineTrunkFar : M::PineTrunk) : l.species == Species::Birch ? M::BirchTrunk : M::DeadTrunk;
        c.out.add(bare, bole);
        if (l.species != Species::Dead && crown > 0.08f) {
            // The first blows clear the low boughs of a pine, which also lets the player see the axe bite.
            const float lop = l.species == Species::Pine ? 0.32f * smooth01(static_cast<float>(e.fell) / 4) : 0.0f;
            const mat4 trim = moved({0, kPineTop * lop, 0}) * scaled({1 - lop * 0.6f, 1 - lop, 1 - lop * 0.6f});
            const mat4 leaves = moved(pivot) * tipped(tilt) * press * turned(l.yaw) * scaled({crown, length, crown}) * trim;
            const float tone = 0.98f + 0.42f * hash01(e.seed + 31);     // no two of the same green
            c.out.add(l.species == Species::Pine ? (far ? M::PineFar : M::PineCrown) : far ? M::BirchFar : M::BirchCrown, instance(leaves, {1, 1, 1, solid}, {wind, 0, 1e6f, tone}));
        }

        if (e.fell > 0 && !e.felled()) {
            // A notch behind the trunk would be a secret, so it wraps round to where it can be seen.
            const float toCamera = glm::quarter_pi<float>();
            const float turn = std::remainder(std::atan2(from.x, from.y) - toCamera, kTau);
            const float yaw = toCamera + glm::clamp(turn, -1.2f, 1.2f);
            const float deep = static_cast<float>(e.fell) / (kFellStrokes - 1);
            c.out.add(M::Notch, instance(lean * moved({0, 0.14f * s, 0}) * turned(yaw) * scaled({s * (0.55f + 0.6f * deep), s * (0.4f + 1.1f * deep), s})));
        }

        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) {
                const vec3 bite = top + flat3(from * 0.18f, 0.14f);
                if (e.felled()) {
                    chips(c, flat3(toVec(e.log), c.ground(toVec(e.log)) + 0.3f), from, 4, {0.86f, 0.70f, 0.44f, 1}, 0.045f);
                } else {
                    chips(c, bite, from, 4, {0.90f, 0.75f, 0.48f, 1}, 0.045f);
                    flutter(c, at + vec3(0, 1.9f * l.tall, 0), 0.55f * s, l.species == Species::Dead ? 2 : 3 + e.fell / 3, foliage(l.species), 0.055f);
                }
            }
        }
        if (l.species == Species::Birch && !e.felled() && c.night < 0.5f && c.dt > 0 && Effects::random() < c.dt * 0.12f)
            flutter(c, at + vec3(0, 2.0f * l.tall, 0), 0.5f * s, 1, foliage(l.species), 0.05f);
    }

    static void crash(Ctx& c, const Look& l, vec3 foot, vec3 along, vec2 dir, float s) {
        const vec2 side(-dir.y, dir.x);
        for (int i = 0; i < 14; ++i) {
            const float d = Effects::random(0.3f, 3.0f) * s, q = (i & 1) ? 1.0f : -1.0f;
            vec3 p = foot + along * d + flat3(side * (q * Effects::random(0.1f, 0.55f)));
            p.y = std::max(c.ground({p.x, p.z}), 0.0f) + 0.1f;
            c.fx.spawn({.look = {p, Effects::random(0.07f, 0.16f), {0.68f, 0.57f, 0.40f, 0.42f}, Puff, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(side * (q * Effects::random(0.4f, 1.3f)), Effects::random(0.2f, 0.7f)),
                        .drag = 2.2f, .life = Effects::random(0.6f, 1.2f), .grow = 0.2f});
            flutter(c, p + vec3(0, 0.3f, 0), 0.3f, 1, foliage(l.species), 0.06f);
            if (i % 2 == 0) chips(c, p + vec3(0, 0.2f, 0), side * q, 1, {0.28f, 0.2f, 0.13f, 1}, 0.07f);
        }
    }

    // Lengths already cut off the fallen trunk, waiting to be carried home.
    static void billets(Ctx& c, const Entity& e, vec2 dir, float left, float s) {
        const int n = std::min(4, static_cast<int>((1 - left) * 5.5f));
        const vec2 side(-dir.y, dir.x), here = toVec(e.pos);
        for (int i = 0; i < n; ++i) {
            const auto h = static_cast<uint32_t>(i) * 13u + e.seed;
            const vec2 p = here + dir * (0.55f + 0.34f * static_cast<float>(i)) + side * ((i & 1 ? 0.46f : -0.42f) + 0.1f * hash01(h));
            const float yaw = std::atan2(dir.x, dir.y) + (hash01(h + 1) - 0.5f) * 1.6f;
            c.out.add(M::Log, instance(moved(flat3(p, std::max(c.ground(p), 0.0f) + 0.075f * s)) * turned(yaw) * scaled({0.7f * s, 0.7f * s, 0.34f})));
        }
    }

    void bush(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float size = 0.9f + 0.22f * hash01(e.seed), yaw = hash01(e.seed + 1) * kTau;
        const vec2 tilt = m ? m->from * -shudder(since, 0.16f) : vec2(0);
        const mat4 base = moved(at) * tipped(tilt) * turned(yaw) * scaled(vec3(size));
        const Instance params = instance(base, {1, 1, 1, 1}, {yaw, 0, 1e6f, 1});
        c.out.add(M::BushLeaves, params);
        float crop = !c.w.ripe(e.type) ? 0.0f : 4.0f * static_cast<float>(e.amount) / def(Type::BerryBush).amount;
        for (int i = 0; i < 4 && crop > 0; ++i, crop -= 1) {
            const float ripe = 0.82f + 0.18f * std::min(crop, 1.0f);
            c.out.add(M::BushBerries, instance(base * turned(static_cast<float>(i) * glm::half_pi<float>() + 0.3f * static_cast<float>(i & 1)) * scaled(vec3(ripe)),
                                               {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) flutter(c, at + vec3(0, 0.45f, 0), 0.35f, 3, {0.36f, 0.42f, 0.18f, 1}, 0.045f);
        }
    }

    void cattails(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f, left = static_cast<float>(e.amount) / static_cast<float>(def(e.type).amount);
        const vec3 foot(at.x, c.ground(vec2(at.x, at.z)), at.z);
        const int stands = left > 0.66f ? 3 : left > 0.33f ? 2 : left > 0.03f ? 1 : 0;      // dug up one after the other
        const float dead = c.w.ripe(e.type) ? 1.0f : 1.25f;
        for (int i = 0; i < stands; ++i) {
            const float a = hash01(e.seed + 5) * kTau + static_cast<float>(i) * 2.1f, yaw = hash01(e.seed + static_cast<uint32_t>(i)) * kTau;
            const vec3 p = foot + polar(a, i ? 0.42f : 0.08f, 0);
            const vec2 tilt = m && i == stands - 1 ? m->from * -shudder(since, 0.2f) : vec2(0);
            c.out.add(M::Cattail, instance(moved(p) * tipped(tilt) * turned(yaw) * scaled(vec3(0.85f + 0.3f * hash01(e.seed + 9 + static_cast<uint32_t>(i)))), {1, 1, 1, 1}, {yaw, 0, 1e6f, dead}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) splash(c, vec2(at.x, at.z) + m->from * 0.3f);
        }
    }

    void hazel(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f, size = 0.95f + 0.25f * hash01(e.seed), yaw = hash01(e.seed + 1) * kTau;
        const mat4 base = moved(at) * tipped(m ? m->from * -shudder(since, 0.1f) : vec2(0)) * turned(yaw) * scaled(vec3(size));
        const Season s = c.w.season();
        const vec4 tint = s == Season::Autumn ? vec4(1.35f, 1.0f, 0.6f, 1) : s == Season::Winter ? vec4(0.95f, 0.72f, 0.55f, 1) : vec4(1);
        c.out.add(M::HazelLeaves, instance(base, tint, {yaw, 0, 1e6f, 1}));
        if (e.amount > 0 && c.w.ripe(e.type)) {
            c.out.add(M::HazelNuts, instance(base, {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
            if (e.amount * 2 > def(e.type).amount) c.out.add(M::HazelNuts, instance(base * turned(1.3f), {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) flutter(c, at + vec3(0, 1.0f, 0), 0.4f, 3, {0.55f, 0.46f, 0.18f, 1}, 0.055f);
        }
    }

    static bool quarry(const Ctx& c, vec2 p) {
        for (int y = -4; y <= 4; ++y)
            for (int x = -4; x <= 4; ++x) {
                const Tile t{static_cast<int>(p.x) + x, static_cast<int>(p.y) + y};
                if (Map::inside(t) && !c.w.map().passableGround(t) && c.w.map().height(t) > 2_fx) return true;
            }
        return false;
    }

    void flint(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Flint).amount, 0.0f, 1.0f);
        const float jolt = shudder(since, 0.07f);
        auto shard = [&](int i, vec2 off, float size, float yaw, vec2 tilt) {
            // squared blocks where it fell from a cliff, round field stones on the plain; flint shows in the breaks
            const M mesh = i % 3 == 2 ? M::FlintC : quarry(c, vec2(at.x, at.z)) ? (i % 2 ? M::FlintB : M::BlockB) : M::FlintA;
            const vec2 p = vec2(at.x, at.z) + off;
            c.out.add(mesh, instance(moved(flat3(p, c.ground(p))) * tipped(tilt) * turned(yaw) * scaled(vec3(size))));
        };
        shard(0, {0, 0}, 0.42f + 0.38f * left, hash01(e.seed) * kTau, m ? m->from * -jolt : vec2(0));
        for (int i = 1; i < 6; ++i) {
            const auto h = e.seed + static_cast<uint32_t>(i) * 17u;
            const float a = static_cast<float>(i) * 1.26f + hash01(h) * 0.7f;
            const vec2 out(std::cos(a), std::sin(a));
            // Outer pieces are knocked off one by one and leave rubble behind.
            const float share = glm::clamp(left * 6 - static_cast<float>(5 - i), 0.0f, 1.0f);
            if (share > 0.05f)
                shard(i, out * 0.29f, (0.24f + 0.26f * hash01(h + 1)) * (0.45f + 0.55f * share), a, out * 0.28f);
            else
                shard(i, out * 0.4f, 0.1f, a, out * 0.5f);
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) {
                chips(c, at + flat3(m->from * 0.3f, 0.35f), m->from, 5, {0.62f, 0.63f, 0.62f, 1}, 0.045f);
                c.fx.spawn({.look = {at + flat3(m->from * 0.3f, 0.35f), 0.05f, {1.0f, 0.78f, 0.4f, 1}, Spark, 0, 0.5f, 0}, .life = 0.18f, .grow = 0.2f});
            }
        }
    }

    // --- fish ------------------------------------------------------------------------------------

    static void ripple(Ctx& c, vec2 p, float size, float life, float alpha) {
        c.fx.spawn({.look = {flat3(p, 0.012f), size, {0.50f, 0.58f, 0.60f, alpha * 0.6f}, Ripple, 0, Effects::random(), 1},
                    .life = life, .grow = size * 3.2f / life});
    }

    static void splash(Ctx& c, vec2 p) {
        ripple(c, p, 0.09f, 1.1f, 0.8f);
        ripple(c, p, 0.16f, 1.5f, 0.55f);
        for (int i = 0; i < 9; ++i) {
            const float a = Effects::random() * kTau;
            c.fx.spawn({.look = {flat3(p, 0.03f), Effects::random(0.022f, 0.045f), {0.86f, 0.90f, 0.84f, 0.95f}, Drop, 0, Effects::random(), 0},
                        .velocity = polar(a, Effects::random(0.2f, 0.7f), Effects::random(0.8f, 1.9f)), .gravity = 6, .life = 0.55f});
        }
    }

    void shoal(Ctx& c, const Entity& e, vec3 at) {
        Memory& m = remember(e);
        const vec2 mid(at.x, at.z);
        const float t = now(c) / kTicksPerSecond;
        const float since = (now(c) - m.hitAt) / kTicksPerSecond;
        const float fright = since < 2.0f ? smooth01(since / 0.18f) * (1 - smooth01((since - 0.7f) / 1.3f)) : 0;
        const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Shoal).amount, 0.0f, 1.0f);
        const int count = 5 + static_cast<int>(std::lround(left * 3));
        const float way = (e.seed & 1) ? 1.0f : -1.0f;

        auto fish = [&](vec3 p, float yaw, float pitch, float size) {
            c.out.add(M::Fish, instance(moved(p) * turned(yaw) * glm::rotate(mat4(1), pitch, vec3(1, 0, 0)) * scaled(vec3(size))));
        };
        for (int i = 0; i < count; ++i) {
            const auto h = e.seed + static_cast<uint32_t>(i) * 29u;
            const float pace = way * (0.45f + 0.35f * hash01(h));
            const float a = static_cast<float>(i) * kTau / static_cast<float>(count) + t * pace + 0.5f * std::sin(t * 0.7f + static_cast<float>(i));
            const float r = 0.26f + 0.5f * hash01(h + 1) + 0.06f * std::sin(t * 1.1f + static_cast<float>(i) * 2);
            const vec2 out(std::cos(a), std::sin(a)), swim = vec2(-out.y, out.x) * way;
            vec2 p = mid + out * (r + fright * (0.55f + 0.4f * hash01(h + 2)));
            const vec2 head = glm::normalize(glm::mix(swim, out * (since < 0.8f ? 1.0f : -1.0f) + swim * 0.2f, fright));
            for (int k = 0; k < 4 && c.ground(p) > -0.14f; ++k) p = glm::mix(p, mid, 0.35f);
            const float wiggle = 0.2f * std::sin(t * (7 + fright * 18) + static_cast<float>(i) * 1.7f);
            const float size = 1.25f + 0.45f * hash01(h + 4), yaw = std::atan2(head.x, head.y) + wiggle;
            // The backs all but break the surface; a smudge of shade around each carries the shape to the eye.
            fish(flat3(p, -0.042f - 0.022f * hash01(h + 3)), yaw, 0, size);
            const vec2 nose(std::sin(yaw), std::cos(yaw));
            // nose to tail: offset along the fish, half width, darkness
            for (const vec3 q : {vec3(0.11f, 0.06f, 0.6f), vec3(0.03f, 0.08f, 0.6f), vec3(-0.06f, 0.062f, 0.55f), vec3(-0.13f, 0.038f, 0.6f),
                                 vec3(-0.2f, 0.058f, 0.4f)})
                c.out.particles.push_back({flat3(p + nose * (q.x * size), 0.008f), q.y * size, {0.03f, 0.08f, 0.1f, q.z * 0.75f}, Puff, 0, hash01(h), 1});
        }

        if (c.dt > 0 && Effects::random() < c.dt * 0.35f)
            ripple(c, mid + vec2(Effects::random(-0.45f, 0.45f), Effects::random(-0.45f, 0.45f)), 0.05f, 1.6f, 0.5f);

        // Now and then one of them clears the water.
        const float period = 11 + 9 * hash01(e.seed + 7);
        const float clock = t + hash01(e.seed + 8) * period;
        const int turn = static_cast<int>(clock / period);
        const float u = (clock - static_cast<float>(turn) * period) / 0.85f;
        if (fright > 0 || u > 1.25f) return;
        const float a = hash01(e.seed + static_cast<uint32_t>(turn) * 41u) * kTau;
        const vec2 dir(std::cos(a), std::sin(a)), from = mid - dir * 0.35f, to = mid + dir * 0.35f;
        const int stage = turn * 2 + (u >= 1 ? 1 : 0);
        if (c.dt > 0 && m.leap != stage && (u < 0.25f || u >= 1)) {
            m.leap = stage;
            splash(c, u >= 1 ? to : from);
        }
        if (u < 1)
            fish(flat3(glm::mix(from, to, u), -0.08f + 2.4f * u * (1 - u)), std::atan2(dir.x, dir.y), -std::atan(2.4f * (1 - 2 * u) / 0.7f), 1.25f);
    }

    // --- ground cover ----------------------------------------------------------------------------

    void scatter(const Ctx& c) {
        constexpr int N = Map::N;
        const Map& map = c.w.map();
        const float barren = static_cast<float>(c.w.north()) / kFarthest;
        first_.assign(static_cast<size_t>(N) * N + 1, 0);
        shore_.assign(static_cast<size_t>(N) * N, 0);
        std::vector<std::pair<int, Tuft>> all;
        uint32_t seed = 9001;
        auto r = [&] { return hash01(seed++); };
        auto add = [&](int tile, vec2 p, M mesh, float size) {
            const float yaw = r() * kTau;
            all.push_back({tile, {flat3(p, c.ground(p)), yaw, size, r(), mesh}});
        };
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                const int tile = Map::idx({x, y});
                seed = 9001u + static_cast<uint32_t>(tile) * 61u;
                const vec2 corner(x, y), mid = corner + 0.5f;
                const float h = c.ground(mid);
                const float slope = std::abs(c.ground(mid + vec2(0.5f, 0)) - c.ground(mid - vec2(0.5f, 0))) +
                                    std::abs(c.ground(mid + vec2(0, 0.5f)) - c.ground(mid - vec2(0, 0.5f)));
                auto anywhere = [&] { const float px = r(); return corner + vec2(px, r()); };
                const float forest = static_cast<float>(map.forest[static_cast<size_t>(tile)]) / 255;
                if (h < 0.12f) {
                    if (h > -0.28f) {
                        shore_[static_cast<size_t>(tile)] = 1;
                        if (noise(mid * 0.32f, 3) > 0.52f)
                            for (int i = 0; i < 2; ++i)
                                if (const vec2 p = anywhere(); c.ground(p) > -0.3f) add(tile, p, M::Reeds, 0.8f + 0.5f * r());
                        if (r() < 0.18f) add(tile, anywhere(), M::Pebbles, 0.7f + 0.6f * r());
                    }
                    continue;
                }
                // Broken rock: hardly any on the cliff itself, which has a shape of its own; rubble under it, a lone boulder on the plain.
                const bool crag = !map.passableGround({x, y});
                bool under = false;
                for (int j = -2; j <= 0 && !crag; ++j)
                    for (int i = -2; i <= 0; ++i) under |= Map::inside({x + i, y + j}) && !map.passableGround({x + i, y + j}) && map.height(Tile{x + i, y + j}).toFloat() > h + 0.7f;
                if (crag && r() < (slope > 0.9f ? 0.05f : 0.03f)) {
                    const float size = 0.5f + 0.8f * r();
                    add(tile, anywhere(), M::BoulderA, size);
                    all.back().second.pos.y -= 0.28f * size;
                }
                if (under)
                    for (int i = 0; i < 3; ++i)
                        if (r() < 0.55f) add(tile, anywhere(), r() < 0.25f ? M::BlockA : M::BoulderA, 0.10f + 0.34f * r() * r() * r());
                if (!crag && !under && r() < 0.018f) add(tile, anywhere(), M::BoulderA, 0.14f + 0.22f * r());
                if (slope > 0.45f || h > 3.4f) {
                    if (r() < 0.22f) add(tile, anywhere(), M::Pebbles, 0.9f + 1.1f * r());
                    continue;
                }
                const float meadow = noise(mid * 0.17f, 1) + 0.35f * noise(mid * 0.6f, 2) - 0.17f;
                if (r() < 0.10f * barren) add(tile, anywhere(), M::Pebbles, 0.7f + 0.9f * r());
                const int tufts = static_cast<int>(static_cast<float>(meadow > 0.62f ? 7 : meadow > 0.42f ? 5 : 3) * (1 - 0.6f * barren) + 0.5f);
                const M grass = noise(mid * 0.09f, 4) > 0.50f ? M::GrassB : M::GrassA;
                for (int i = 0; i < tufts; ++i) {
                    const vec2 p = anywhere();
                    if (heathAt(p) > 0.5f) { if (forest < 0.5f || i == 0) add(tile, p, M::Shrublet, 0.75f + 0.6f * r()); }
                    else if (forest < 0.45f || i < 2) add(tile, p, r() < 0.75f ? grass : M::GrassA, (0.70f + 0.55f * r()) * (1 - 0.35f * forest));
                }
                if (forest > 0.25f && r() < forest * 0.6f) add(tile, anywhere(), M::Fern, 0.7f + 0.6f * r());
                if (const float bloom = noise(mid * 0.23f, 5); bloom > 0.74f && forest < 0.4f) {
                    const M flower = noise(mid * 0.07f, 6) > 0.5f ? M::FlowerRed : M::FlowerWhite;
                    for (int i = 0; i < (bloom > 0.82f ? 2 : 1); ++i) add(tile, anywhere(), flower, 0.8f + 0.4f * r());
                }
                if (r() < 0.05f) add(tile, anywhere(), M::Pebbles, 0.6f + 0.6f * r());
                if (r() < 0.003f) add(tile, anywhere(), M::Bones, 0.9f + 0.4f * r());
            }
        for (const Entity& e : c.w.entities()) {
            if (e.type != Type::Tree || hash01(e.seed + 21) > 0.12f) continue;
            const vec2 p = toVec(e.pos) + vec2(0.42f, 0.3f + 0.3f * hash01(e.seed + 22));
            const Tile t{static_cast<int>(p.x), static_cast<int>(p.y)};
            if (!Map::inside(t) || c.ground(p) < 0.12f) continue;
            seed = e.seed;
            add(Map::idx(t), p, M::Mushroom, 0.9f + 0.6f * r());
        }
        std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        cover_.reserve(all.size());
        for (const auto& [tile, tuft] : all) {
            ++first_[static_cast<size_t>(tile) + 1];
            cover_.push_back(tuft);
        }
        for (size_t i = 1; i < first_.size(); ++i) first_[i] += first_[i - 1];
    }

    void drawCover(Ctx& c) {
        vec2 lo(1e9f), hi(-1e9f);
        for (const vec2 px : {vec2(0, 0), vec2(c.cam.screen.x, 0), vec2(0, c.cam.screen.y), c.cam.screen})
            for (const float y : {-0.5f, 11.0f}) {
                const vec3 p = c.cam.atHeight(px, y);
                lo = glm::min(lo, vec2(p.x, p.z));
                hi = glm::max(hi, vec2(p.x, p.z));
            }
        const int x0 = std::max(static_cast<int>(lo.x) - 1, 0), x1 = std::min(static_cast<int>(hi.x) + 1, Map::N - 1);
        const int y0 = std::max(static_cast<int>(lo.y) - 1, 0), y1 = std::min(static_cast<int>(hi.y) + 1, Map::N - 1);
        // Zoomed far out the small things cannot be seen anyway, so most of them are left out.
        const float keep = std::min(1.0f, std::pow(20 / c.cam.height, 2.0f));
        const bool far = c.cam.height > 13;
        const bool winter = c.snow > 0.4f, fireflies = c.night > 0.5f && c.snow < 0.3f;
        const float bright = 1 + 0.35f * c.snow;

        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const Tile t{x, y};
                const auto tile = static_cast<size_t>(Map::idx(t));
                const bool glow = fireflies && shore_[tile] && hash01(static_cast<uint32_t>(tile) * 5u + 1) < 0.12f;
                if (first_[tile] == first_[tile + 1] && !glow) continue;
                const vec2 mid(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                if (!c.onScreen(flat3(mid, c.ground(mid)), 1.6f) || !(c.view.revealAll || c.w.explored(c.view.player, t))) continue;
                if (glow) firefly(c, mid, static_cast<uint32_t>(tile));
                if (c.w.ground().worn[tile] > 40 * 256 || c.w.ground().ash[tile] > kAshes / 3) continue;
                if (const Entity* o = c.w.occupantOf(t); o && (c.view.revealAll || !c.w.secret(*o, c.view.player))) continue;
                const bool dug = game::turned(c.w, t) > 0;
                for (uint32_t i = first_[tile]; i < first_[tile + 1]; ++i) {
                    const Tuft& f = cover_[i];
                    if (f.rank > keep) continue;
                    float size = f.size;
                    if (winter) {
                        if (f.mesh == M::FlowerWhite || f.mesh == M::FlowerRed || f.mesh == M::Mushroom) continue;
                        if (f.mesh == M::GrassA || f.mesh == M::GrassB || f.mesh == M::Fern || f.mesh == M::Shrublet) {
                            if (f.rank < 0.6f * keep) continue;
                            size *= 0.75f;
                        }
                    }
                    const M mesh = far && (f.mesh == M::GrassA || f.mesh == M::GrassB) ? M::GrassFar : f.mesh;
                    c.out.add(mesh, instance(place(dug ? flat3({f.pos.x, f.pos.z}, c.ground({f.pos.x, f.pos.z}) - 0.01f) : f.pos, f.yaw, size), {1, 1, 1, 1}, {f.rank * kTau, 0, 1e6f, bright}));
                }
            }
    }

    static void firefly(Ctx& c, vec2 mid, uint32_t seed) {
        const float a = hash01(seed) * kTau, t = c.time;
        const vec2 p = mid + vec2(std::sin(t * 0.43f + a) + 0.4f * std::sin(t * 1.3f + a * 3), std::cos(t * 0.37f + a * 2)) * 0.45f;
        const float blink = smooth01(std::sin(t * 1.7f + a * 5) * 2);
        if (blink <= 0) return;
        const vec3 at = flat3(p, std::max(c.ground(p), 0.0f) + 0.45f + 0.2f * std::sin(t * 0.9f + a));
        c.out.particles.push_back({at, 0.028f, {0.75f, 0.85f, 0.3f, blink}, Spark, 0, hash01(seed + 2), 0});
    }
};
}  // namespace
std::unique_ptr<Part> makeNature() { return std::make_unique<Nature>(); }
}  // namespace game
