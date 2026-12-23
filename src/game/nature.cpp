// Everything that grows or lies about: trees and how they come down, berries, flint,
// fish under the water and the small cover that keeps the ground from looking bare.
#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

// --- sculpting -------------------------------------------------------------------------------

namespace {
constexpr float kStumpTop = 0.35f;
constexpr float kTau = glm::two_pi<float>();

vec3 polar(float angle, float radius, float y) { return {std::cos(angle) * radius, y, std::sin(angle) * radius}; }

void pine(engine::MeshBuilder& b) {
    struct Tier { float y, top, r, x, z; uint32_t color; };
    const Tier tiers[] = {{0.42f, 0.98f, 0.70f, 0.03f, 0.00f, 0x202b23}, {0.72f, 1.27f, 0.62f, -0.04f, 0.03f, 0x2c3827},
                          {1.02f, 1.54f, 0.52f, 0.00f, -0.04f, 0x222e26}, {1.30f, 1.80f, 0.43f, 0.07f, 0.01f, 0x313d29},
                          {1.57f, 2.04f, 0.33f, 0.02f, 0.02f, 0x263229}, {1.82f, 2.36f, 0.22f, 0.08f, -0.02f, 0x36412b}};
    uint32_t seed = 11;
    for (const Tier& t : tiers) {
        const mat4 tilt = glm::rotate(glm::translate(mat4(1), vec3(t.x, t.y, t.z)), t.x * 1.6f, vec3(0.3f, 0, 1));
        b.transform(tilt).color(t.color).wind(0.05f, t.y * 0.45f);
        const float h = t.top - t.y;
        b.lathe({{0.0f, h}, {t.r * 0.42f, h * 0.42f}, {t.r, -0.06f}}, 13, 0.17f, seed += 7);
    }
    b.transform(mat4(1)).wind(0, 0);
}

void birchCrown(engine::MeshBuilder& b) {
    struct Clump { vec3 at; float r; uint32_t color; };
    const Clump clumps[] = {{{0.02f, 1.62f, 0.00f}, 0.34f, 0xb98a32}, {{-0.34f, 1.24f, 0.10f}, 0.28f, 0x9c6e2a},
                            {{0.33f, 1.34f, -0.08f}, 0.27f, 0xc79b3e}, {{-0.10f, 1.44f, -0.26f}, 0.25f, 0xa97c2c}, {{0.20f, 1.86f, 0.10f}, 0.20f, 0xd0a646}};
    uint32_t seed = 31;
    for (const Clump& c : clumps) {
        b.color(c.color).wind(0.25f, 0.8f).blob(c.at, {c.r * 0.93f, c.r * 0.7f, c.r * 0.93f}, 0.46f, 4, 6, seed += 5);
        const float a = hash01(seed) * kTau;
        b.leaf(c.at + polar(a, c.r * 0.6f, 0), c.at + polar(a, c.r * 1.5f, -0.09f), 0.085f);
    }
    b.wind(0, 0);
}

void sculptTrees(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };

    b.color(0x4a3526).tube({{0, -0.12f, 0}, {0, 0.07f, 0}, {0, kStumpTop, 0}}, {0.21f, 0.165f, 0.148f}, 6);
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * 2.2f + 0.4f;
        b.tube({polar(a, 0.1f, 0.13f), polar(a + 0.15f, 0.25f, 0.02f), polar(a, 0.36f, -0.06f)}, {0.075f, 0.045f, 0.0f}, 3);
    }
    b.color(0xc9a46c).lathe({{0.0f, 0.375f}, {0.135f, 0.353f}}, 7);
    b.color(0x8a6840).lathe({{0.0f, 0.385f}, {0.055f, 0.368f}}, 5);
    done(M::Stump);

    b.color(0x46322a).tube({{0, 0, 0}, {0.05f, 0.45f, 0.01f}, {-0.03f, 0.95f, -0.02f}, {0.06f, 1.55f, 0}, {0.08f, 2.05f, 0}},
                           {0.150f, 0.115f, 0.090f, 0.055f, 0.012f}, 6);
    b.color(0x5a4232).tube({{0.02f, 0.3f, 0}, {0.2f, 0.34f, 0.08f}, {0.25f, 0.45f, 0.1f}}, {0.035f, 0.02f, 0.0f}, 3);
    done(M::PineTrunk);
    pine(b);
    done(M::PineCrown);

    const std::vector<vec3> birch{{0, 0, 0}, {0.06f, 0.45f, 0.02f}, {-0.04f, 0.95f, 0}, {0.03f, 1.5f, 0}};
    b.color(0xd6ccb2).tube(birch, {0.148f, 0.105f, 0.08f, 0.03f}, 5);
    b.color(0x2e2824).ink(0.3f);  // bark scars
    b.tube({{0.018f, 0.13f, 0.006f}, {0.024f, 0.175f, 0.008f}}, {0.141f, 0.138f}, 5);
    b.tube({{0.052f, 0.51f, 0.018f}, {0.047f, 0.54f, 0.017f}}, {0.108f, 0.107f}, 5);
    b.tube({{-0.02f, 0.82f, 0.005f}, {-0.028f, 0.88f, 0.004f}}, {0.092f, 0.089f}, 5);
    b.ink(1).color(0x8f8674);
    b.tube({{0.03f, 0.75f, 0.01f}, {-0.2f, 1.05f, 0.08f}, {-0.33f, 1.22f, 0.1f}}, {0.045f, 0.028f, 0.008f}, 3);
    b.tube({{-0.03f, 0.98f, 0}, {0.18f, 1.18f, -0.05f}, {0.32f, 1.32f, -0.08f}}, {0.04f, 0.025f, 0.008f}, 3);
    done(M::BirchTrunk);
    birchCrown(b);
    done(M::BirchCrown);

    b.color(0x6c5c4e).tube({{0, 0, 0}, {0.09f, 0.42f, 0.02f}, {-0.07f, 0.85f, -0.03f}, {0.06f, 1.3f, 0.02f}, {-0.02f, 1.75f, 0}},
                           {0.150f, 0.108f, 0.082f, 0.052f, 0.0f}, 6);
    b.color(0x5c4e43);
    b.tube({{0.06f, 0.55f, 0}, {0.38f, 0.82f, 0.05f}, {0.45f, 1.18f, 0.02f}}, {0.055f, 0.033f, 0.0f}, 4);
    b.tube({{0.34f, 0.8f, 0.04f}, {0.62f, 0.86f, 0.1f}}, {0.026f, 0.0f}, 3);
    b.tube({{-0.06f, 0.9f, -0.02f}, {-0.34f, 1.08f, 0.14f}, {-0.6f, 1.05f, 0.2f}}, {0.048f, 0.026f, 0.0f}, 4);
    b.tube({{-0.3f, 1.06f, 0.12f}, {-0.36f, 1.45f, 0.12f}}, {0.024f, 0.0f}, 3);
    b.tube({{0.04f, 1.2f, 0.01f}, {0.2f, 1.45f, -0.2f}, {0.16f, 1.72f, -0.28f}}, {0.033f, 0.018f, 0.0f}, 3);
    done(M::DeadTrunk);

    // The cut faces +Z: a shadowed upper face and a bright lower one, proud of the bark.
    b.flat(true).ink(0.45f);
    b.color(0xa87c48).tri({-0.12f, 0, 0.155f}, {0.12f, 0, 0.155f}, {0.015f, 0.105f, 0.168f});
    b.color(0xf0d49a).tri({-0.12f, 0, 0.155f}, {-0.01f, -0.075f, 0.172f}, {0.12f, 0, 0.155f});
    done(M::Notch);

    b.color(0x503a2a).tube({{0, 0, 0}, {0.012f, 0.008f, 0.5f}, {0, 0, 1}}, {0.13f, 0.125f, 0.118f}, 7);
    b.color(0xc9a46c).flat(true).ink(0);
    for (int i = 0; i < 7; ++i) {
        const float a = static_cast<float>(i) / 7 * kTau, c = static_cast<float>(i + 1) / 7 * kTau;
        const vec3 p{std::cos(a) * 0.1f, std::sin(a) * 0.1f, 0}, q{std::cos(c) * 0.1f, std::sin(c) * 0.1f, 0};
        b.tri({0, 0, 1.004f}, p + vec3(0, 0, 1.004f), q + vec3(0, 0, 1.004f));
        b.tri({0, 0, -0.004f}, q - vec3(0, 0, 0.004f), p - vec3(0, 0, 0.004f));
    }
    done(M::Log);
}

void sculptResources(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };

    struct Lump { vec3 at, r; uint32_t color; };
    const Lump lumps[] = {{{0.00f, 0.25f, 0.00f}, {0.31f, 0.29f, 0.31f}, 0x4b5729}, {{0.23f, 0.17f, 0.10f}, {0.22f, 0.19f, 0.21f}, 0x3b4724},
                          {{-0.21f, 0.19f, 0.13f}, {0.23f, 0.21f, 0.22f}, 0x647034}, {{-0.08f, 0.16f, -0.23f}, {0.24f, 0.19f, 0.22f}, 0x56602c},
                          {{0.14f, 0.34f, -0.12f}, {0.19f, 0.18f, 0.19f}, 0x6a7236}};
    uint32_t seed = 51;
    for (const Lump& l : lumps) b.color(l.color).wind(0, 0.3f).blob(l.at, l.r, 0.28f, 4, 7, seed += 3);
    b.color(0x6f7a3a);
    for (int i = 0; i < 9; ++i) {
        const float a = static_cast<float>(i) * 2.4f, y = 0.12f + hash01(static_cast<uint32_t>(i) + 70) * 0.3f;
        b.leaf(polar(a, 0.28f, y), polar(a + 0.2f, 0.53f, y + 0.06f), 0.06f);
    }
    done(M::BushLeaves);

    // One third of a full crop; turned copies make up the rest.
    b.color(0xa3301f).wind(0.25f, 0.25f).ink(0.55f);
    const vec3 berries[] = {{0.36f, 0.33f, 0.14f}, {0.14f, 0.53f, 0.14f}, {0.42f, 0.2f, -0.12f}, {0.02f, 0.39f, 0.34f},
                            {0.3f, 0.43f, -0.17f}, {0.22f, 0.16f, 0.38f}};
    for (const vec3 p : berries) b.blob(p, vec3(0.048f), 0.1f, 3, 5, seed += 3);
    done(M::BushBerries);

    auto shard = [&](vec3 base, vec3 tip, float r, uint32_t color) {
        const vec3 mid = glm::mix(base, tip, 0.55f);
        b.color(color).flat(true).tube({base - vec3(0, 0.06f, 0), mid, tip}, {r, r * 0.78f, 0.0f}, 5);
    };
    shard({0, 0, 0}, {0.07f, 0.62f, -0.02f}, 0.17f, 0x59616a);
    shard({0.15f, 0, 0.08f}, {0.29f, 0.3f, 0.14f}, 0.10f, 0x8b8a84);
    shard({-0.13f, 0, 0.1f}, {-0.2f, 0.21f, 0.19f}, 0.085f, 0xc2b497);
    done(M::FlintA);
    shard({0, 0, 0}, {-0.14f, 0.4f, 0.03f}, 0.22f, 0x747a7e);
    shard({0.13f, 0, -0.08f}, {0.22f, 0.45f, -0.18f}, 0.12f, 0x474e58);
    shard({0.05f, 0, 0.18f}, {0.12f, 0.16f, 0.29f}, 0.09f, 0x9a968c);
    done(M::FlintB);
    shard({-0.07f, 0, 0}, {0.17f, 0.27f, 0.06f}, 0.21f, 0x9b948a);
    shard({0.1f, 0, -0.06f}, {-0.06f, 0.36f, -0.14f}, 0.13f, 0x656c73);
    done(M::FlintC);

    b.color(0x0d1418).ink(0.45f);
    b.tube({{0, 0, -0.13f}, {0, 0, -0.04f}, {0, 0, 0.09f}, {0, 0, 0.2f}}, {0.012f, 0.05f, 0.062f, 0.0f}, 6);
    b.leaf({0, 0.004f, -0.11f}, {0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0, 0.004f, -0.11f}, {-0.085f, 0.004f, -0.22f}, 0.028f);
    b.leaf({0.04f, 0, 0.05f}, {0.12f, -0.01f, -0.01f}, 0.02f);
    b.leaf({-0.04f, 0, 0.05f}, {-0.12f, -0.01f, -0.01f}, 0.02f);
    done(M::Fish);
}

void sculptCover(Models& m) {
    auto& b = m.builder;
    auto done = [&](M id) { m.range[static_cast<size_t>(id)] = b.finish(); };
    auto blades = [&](int n, float height, float spread, float width, uint32_t dark, uint32_t light, uint32_t seed) {
        for (int i = 0; i < n; ++i) {
            const float a = static_cast<float>(i) * 2.4f + hash01(seed + static_cast<uint32_t>(i));
            const float h = height * (0.6f + 0.6f * hash01(seed + 20u + static_cast<uint32_t>(i)));
            b.color(i & 1 ? light : dark).wind(0, 0.45f).leaf(polar(a, 0.025f, -0.01f), polar(a, spread, h), width);
        }
    };
    b.ink(0).flat(true);
    blades(6, 0.20f, 0.11f, 0.022f, 0x625f27, 0x8f8237, 1);
    done(M::GrassA);
    b.ink(0).flat(true);
    blades(6, 0.30f, 0.14f, 0.018f, 0x8a6f30, 0xc0a453, 40);
    done(M::GrassB);

    b.ink(0.25f).flat(true).wind(0, 0.25f);
    for (int i = 0; i < 6; ++i) {
        const float a = static_cast<float>(i) * 1.1f + 0.3f * hash01(static_cast<uint32_t>(i) + 3);
        b.color(i & 1 ? 0x5f6c2e : 0x3f4c22).leaf(polar(a, 0.02f, 0.02f), polar(a, 0.33f, 0.13f + 0.08f * static_cast<float>(i % 3)), 0.075f);
    }
    done(M::Fern);

    for (const auto& [id, petal] : {std::pair{M::FlowerWhite, 0xe4dcc0u}, std::pair{M::FlowerRed, 0xa84030u}}) {
        b.ink(0.2f).flat(true);
        const vec3 heads[] = {{0.07f, 0.17f, 0.02f}, {-0.08f, 0.13f, 0.06f}, {0.0f, 0.2f, -0.07f}};
        for (const vec3 h : heads) {
            b.color(0x55602a).wind(0, 0.3f).leaf({h.x * 0.3f, 0, h.z * 0.3f}, h, 0.016f);
            b.color(petal).wind(0.3f, 0.3f).quad(h + vec3(-0.042f, 0, 0), h + vec3(0, 0.012f, 0.042f), h + vec3(0.042f, 0, 0), h + vec3(0, 0.012f, -0.042f));
        }
        done(id);
    }

    b.ink(0).flat(true);
    blades(5, 0.55f, 0.13f, 0.022f, 0x6e6a30, 0xa08f48, 80);
    b.color(0x50321f).wind(0.3f, 0.45f).leaf({0.02f, 0.4f, 0.01f}, {0.035f, 0.57f, 0.02f}, 0.035f);
    done(M::Reeds);

    b.ink(0.35f);
    b.color(0x857a68).blob({0.02f, 0.01f, 0}, {0.075f, 0.045f, 0.062f}, 0.15f, 2, 6, 5);
    b.color(0x6b6256).blob({-0.1f, 0.0f, 0.08f}, {0.046f, 0.03f, 0.042f}, 0.15f, 2, 6, 9);
    done(M::Pebbles);

    b.ink(0.35f);
    for (const vec3 p : {vec3(0, 0.11f, 0), vec3(0.1f, 0.075f, 0.05f)}) {
        b.color(0xd9ccaa).leaf({p.x, 0, p.z}, p, 0.022f);
        b.color(0x9a4a2c).lathe({{0.0f, p.y + 0.05f}, {p.y * 0.7f, p.y - 0.005f}}, 5);
    }
    done(M::Mushroom);

    b.ink(0.4f).flat(true);
    b.color(0xd8cdb0).blob({0, 0.05f, 0}, {0.085f, 0.065f, 0.11f}, 0.15f, 3, 4, 21);
    b.leaf({-0.05f, 0.04f, 0.04f}, {-0.2f, 0.13f, -0.02f}, 0.022f);
    b.leaf({0.05f, 0.04f, 0.04f}, {0.22f, 0.1f, -0.04f}, 0.022f);
    done(M::Bones);
}
}  // namespace

void sculptNature(Models& m) {
    sculptTrees(m);
    sculptResources(m);
    sculptCover(m);
}

// --- the living scene ------------------------------------------------------------------------

namespace {
constexpr uint32_t kStumpTicks = 240 * kTicksPerSecond;
constexpr uint32_t kStumpFade = 10 * kTicksPerSecond;
constexpr size_t kMaxStumps = 400;
constexpr float kLie = 2.1f;            // from the foot of a fallen trunk to where the tip rests

enum class Species : uint8_t { Pine, Birch, Dead };
struct Look {
    Species species;
    float size, yaw;
    vec2 lean;                          // radians towards sim x,y
};

Look lookOf(const World& w, vec2 pos, uint32_t seed) {
    const Tile t{static_cast<int>(pos.x), static_cast<int>(pos.y)};
    const float forest = Map::inside(t) ? static_cast<float>(w.map().forest[static_cast<size_t>(Map::idx(t))]) / 255 : 0;
    const float birches = forest < 0.3f ? 0.38f : forest < 0.6f ? 0.18f : 0.05f;
    const float pick = hash01(seed);
    const Species s = pick < 0.05f ? Species::Dead : pick < 0.05f + birches ? Species::Birch : Species::Pine;
    return {s, 0.82f + 0.36f * hash01(seed + 1), hash01(seed + 2) * kTau,
            vec2(hash01(seed + 3) - 0.5f, hash01(seed + 4) - 0.5f) * 0.13f};
}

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
    std::deque<Stump> stumps_;
    std::vector<Tuft> cover_;           // sorted by tile
    std::vector<uint32_t> first_;       // tile -> first tuft, N*N+1 entries
    std::vector<uint8_t> shore_, trodden_;
    uint32_t tick_ = 0;

    bool owns(Type t) const override { return t == Type::Tree || t == Type::BerryBush || t == Type::Flint || t == Type::Shoal; }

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
        if (c.w.now() != tick_) {
            // Grass comes back a few minutes after people stop walking over it.
            if (c.w.now() / 200 != tick_ / 200)
                for (uint8_t& v : trodden_) v = static_cast<uint8_t>(v ? v - 1 : 0);
            tick_ = c.w.now();
            for (const Entity& e : c.w.entities())
                if (isHuman(e.type) && !(e.pos == e.prev)) {
                    uint8_t& v = trodden_[static_cast<size_t>(Map::idx(tileOf(e.pos)))];
                    v = static_cast<uint8_t>(std::min(v + 1, 48));
                }
        }
        std::erase_if(memory_, [&](const auto& entry) {
            if (c.w.find(Id{entry.first})) return false;
            const Memory& m = entry.second;
            if (m.type == Type::Tree) {
                stumps_.push_back({m.pos, m.seed, c.w.now()});
                if (stumps_.size() > kMaxStumps) stumps_.pop_front();
            }
            return true;
        });
        while (!stumps_.empty() && c.w.now() > stumps_.front().at + kStumpTicks + kStumpFade) stumps_.pop_front();
        for (const Stump& s : stumps_) drawOldStump(c, s);
        drawCover(c);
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
        c.out.add(M::Stump, instance(moved(at) * turned(l.yaw) * scaled(vec3(l.size)), {1, 1, 1, opacity}, {0, 0, 1e6f, bright}));
    }

    // --- entities --------------------------------------------------------------------------------

    void draw(Ctx& c, const Entity& e, vec3 at, float) override {
        switch (e.type) {
            case Type::Tree: tree(c, e, at); break;
            case Type::BerryBush: bush(c, e, at); break;
            case Type::Flint: flint(c, e, at); break;
            default: shoal(c, e, at); break;
        }
    }

    static float now(const Ctx& c) { return static_cast<float>(c.w.now()) + c.alpha; }

    // Damped swing after a blow, in radians away from the striker.
    static float shudder(float ticksSince, float strength) {
        const float t = std::max(ticksSince, 0.0f) / kTicksPerSecond;
        return t > 1.5f ? 0 : strength * std::exp(-3.8f * t) * std::sin(t * 27);
    }

    static void flutter(Ctx& c, vec3 from, float spread, int n, vec4 color, float size, float floorY) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random() * kTau, r = Effects::random() * spread;
            c.fx.spawn({.look = {from + polar(a, r, Effects::random(-0.3f, 0.3f)), size * Effects::random(0.7f, 1.3f), color, Leaf, a, Effects::random(), 0},
                        .velocity = polar(a, 0.25f, Effects::random(-0.1f, 0.35f)),
                        .gravity = 0.9f, .drag = 1.6f, .life = Effects::random(2.2f, 3.6f), .spin = Effects::random(-4, 4),
                        .settle = true, .floorY = floorY});
        }
    }

    static void chips(Ctx& c, vec3 from, vec2 toward, int n, vec4 color, float size, float floorY) {
        for (int i = 0; i < n; ++i)
            c.fx.spawn({.look = {from, size * Effects::random(0.6f, 1.3f), color, Chip, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(toward * Effects::random(0.4f, 1.4f), Effects::random(0.6f, 2.0f)) +
                                    vec3(Effects::random(-0.6f, 0.6f), 0, Effects::random(-0.6f, 0.6f)),
                        .gravity = 6, .life = Effects::random(0.8f, 1.6f), .spin = Effects::random(-9, 9), .settle = true, .floorY = floorY});
    }

    static vec4 foliage(Species s) {
        return s == Species::Pine ? vec4(0.13f, 0.20f, 0.12f, 1) : s == Species::Birch ? vec4(0.76f, 0.55f, 0.17f, 1) : vec4(0.36f, 0.28f, 0.2f, 1);
    }

    void tree(Ctx& c, const Entity& e, vec3 at) {
        const Look l = lookOf(c.w, toVec(e.pos), e.seed);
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
        float length = s, girth = s, crown = s, squash = 0;
        mat4 press(1);
        stump(c, at, l);

        if (!e.felled()) {
            tilt -= from * shudder(since, 0.085f);
        } else {
            const vec2 dir = toVec(e.fallDir), here = toVec(e.pos);
            const float t = glm::clamp((now(c) - static_cast<float>(e.fellAt)) / kFallTicks, 0.0f, 1.0f);
            const vec2 footAt = here + dir * 0.24f, tipAt = here + dir * (0.24f + kLie * s);
            const vec3 foot = flat3(footAt, std::max(c.ground(footAt), 0.0f) + 0.14f * s);
            const vec3 rest = glm::normalize(flat3(tipAt, std::max(c.ground(tipAt), 0.0f) + 0.2f * s) - foot);
            float angle = std::acos(glm::clamp(rest.y, -1.0f, 1.0f));
            const float after = (now(c) - static_cast<float>(e.fellAt + kFallTicks)) / kTicksPerSecond;
            if (after > 0) angle -= 0.13f * std::exp(-5.0f * after) * std::abs(std::sin(after * 11));
            // A long creak, then gravity wins.
            const float drop = 0.09f * t + 0.91f * t * t * t * t;
            tilt = glm::mix(tilt, dir * angle, drop) + vec2(-dir.y, dir.x) * (0.025f * std::sin(t * 31) * (1 - t));
            pivot = glm::mix(top, foot, smooth01((t - 0.45f) / 0.55f));
            const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Tree).amount, 0.0f, 1.0f);
            length = s * (0.3f + 0.7f * left);
            crown = s * smooth01((left - 0.15f) / 0.75f);
            squash = smooth01((t - 0.86f) / 0.14f);
            const vec3 d = flat3(dir);
            press = mat4(glm::mat3(1) - 0.5f * squash * glm::outerProduct(d, d));
            if (m && t >= 1 && !m->landed) {
                m->landed = true;
                if (after < 1) crash(c, l, pivot, rest, dir, length);
            }
            billets(c, e, dir, left, s);
        }

        const mat4 lean = moved(pivot) * tipped(tilt);
        const mat4 trunk = lean * turned(l.yaw) * scaled({girth, length, girth});
        const Instance bole = instance(trunk, {1, 1, 1, 1}, {wind, 0, 1e6f, 1});
        const M bare = l.species == Species::Pine ? M::PineTrunk : l.species == Species::Birch ? M::BirchTrunk : M::DeadTrunk;
        c.out.add(bare, bole);
        if (l.species != Species::Dead && crown > 0.08f) {
            const mat4 leaves = moved(pivot) * tipped(tilt) * press * turned(l.yaw) * scaled({crown, length, crown});
            c.out.add(l.species == Species::Pine ? M::PineCrown : M::BirchCrown, instance(leaves, {1, 1, 1, 1}, {wind, 0, 1e6f, 1}));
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
                    chips(c, flat3(toVec(e.log), c.ground(toVec(e.log)) + 0.3f), from, 4, {0.86f, 0.70f, 0.44f, 1}, 0.045f, c.ground(toVec(e.log)) + 0.03f);
                } else {
                    chips(c, bite, from, 4, {0.90f, 0.75f, 0.48f, 1}, 0.045f, at.y + 0.03f);
                    flutter(c, at + vec3(0, 1.6f * s, 0), 0.55f * s, l.species == Species::Dead ? 2 : 3 + e.fell / 3, foliage(l.species), 0.055f, at.y + 0.04f);
                }
            }
        }
        if (l.species == Species::Birch && !e.felled() && c.night < 0.5f && c.dt > 0 && Effects::random() < c.dt * 0.12f)
            flutter(c, at + vec3(0, 1.4f * s, 0), 0.5f * s, 1, foliage(l.species), 0.05f, at.y + 0.04f);
    }

    static void crash(Ctx& c, const Look& l, vec3 foot, vec3 along, vec2 dir, float s) {
        const vec2 side(-dir.y, dir.x);
        for (int i = 0; i < 14; ++i) {
            const float d = Effects::random(0.3f, 2.2f) * s, q = (i & 1) ? 1.0f : -1.0f;
            vec3 p = foot + along * d + flat3(side * (q * Effects::random(0.1f, 0.55f)));
            p.y = std::max(c.ground({p.x, p.z}), 0.0f) + 0.1f;
            c.fx.spawn({.look = {p, Effects::random(0.07f, 0.16f), {0.68f, 0.57f, 0.40f, 0.42f}, Puff, Effects::random() * kTau, Effects::random(), 0},
                        .velocity = flat3(side * (q * Effects::random(0.4f, 1.3f)), Effects::random(0.2f, 0.7f)),
                        .drag = 2.2f, .life = Effects::random(0.6f, 1.2f), .grow = 0.2f});
            flutter(c, p + vec3(0, 0.3f, 0), 0.3f, 1, foliage(l.species), 0.06f, p.y - 0.06f);
            if (i % 2 == 0) chips(c, p + vec3(0, 0.2f, 0), side * q, 1, {0.28f, 0.2f, 0.13f, 1}, 0.07f, p.y - 0.06f);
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
        float crop = 4.0f * static_cast<float>(e.amount) / def(Type::BerryBush).amount;
        for (int i = 0; i < 4 && crop > 0; ++i, crop -= 1) {
            const float ripe = 0.82f + 0.18f * std::min(crop, 1.0f);
            c.out.add(M::BushBerries, instance(base * turned(static_cast<float>(i) * glm::half_pi<float>() + 0.3f * static_cast<float>(i & 1)) * scaled(vec3(ripe)),
                                               {1, 1, 1, 1}, {yaw, 0, 1e6f, 1}));
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) flutter(c, at + vec3(0, 0.45f, 0), 0.35f, 3, {0.36f, 0.42f, 0.18f, 1}, 0.045f, at.y + 0.03f);
        }
    }

    void flint(Ctx& c, const Entity& e, vec3 at) {
        const auto found = memory_.find(e.id.v);
        Memory* m = found == memory_.end() ? nullptr : &found->second;
        const float since = m ? now(c) - m->hitAt : 1e6f;
        const float left = glm::clamp(static_cast<float>(e.amount) / def(Type::Flint).amount, 0.0f, 1.0f);
        const float jolt = shudder(since, 0.07f);
        auto shard = [&](int i, vec2 off, float size, float yaw, vec2 tilt) {
            const M mesh = static_cast<M>(static_cast<int>(M::FlintA) + static_cast<int>((e.seed + static_cast<uint32_t>(i)) % 3));
            const vec2 p = vec2(at.x, at.z) + off;
            c.out.add(mesh, instance(moved(flat3(p, c.ground(p))) * tipped(tilt) * turned(yaw) * scaled(vec3(size))));
        };
        shard(0, {0, 0}, 0.5f + 0.6f * left, hash01(e.seed) * kTau, m ? m->from * -jolt : vec2(0));
        for (int i = 1; i < 6; ++i) {
            const auto h = e.seed + static_cast<uint32_t>(i) * 17u;
            const float a = static_cast<float>(i) * 1.26f + hash01(h) * 0.7f;
            const vec2 out(std::cos(a), std::sin(a));
            // Outer pieces are knocked off one by one and leave rubble behind.
            const float share = glm::clamp(left * 6 - static_cast<float>(5 - i), 0.0f, 1.0f);
            if (share > 0.05f)
                shard(i, out * 0.29f, (0.4f + 0.35f * hash01(h + 1)) * (0.45f + 0.55f * share), a, out * 0.28f);
            else
                shard(i, out * 0.4f, 0.2f, a, out * 1.35f);
        }
        if (m && m->fresh) {
            m->fresh = false;
            if (since < 8) {
                chips(c, at + flat3(m->from * 0.3f, 0.35f), m->from, 5, {0.62f, 0.63f, 0.62f, 1}, 0.045f, at.y + 0.02f);
                c.fx.spawn({.look = {at + flat3(m->from * 0.3f, 0.35f), 0.05f, {1.0f, 0.78f, 0.4f, 1}, Spark, 0, 0.5f, 0}, .life = 0.18f, .grow = 0.2f});
            }
        }
    }

    // --- fish ------------------------------------------------------------------------------------

    static void ripple(Ctx& c, vec2 p, float size, float life, float alpha) {
        c.fx.spawn({.look = {flat3(p, 0.012f), size, {0.82f, 0.86f, 0.78f, alpha}, Ripple, 0, Effects::random(), 1},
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
        first_.assign(static_cast<size_t>(N) * N + 1, 0);
        shore_.assign(static_cast<size_t>(N) * N, 0);
        trodden_.assign(shore_.size(), 0);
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
                auto near = [&](vec2 p, float d) { const float dx = r() - 0.5f; return p + vec2(dx, r() - 0.5f) * d; };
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
                if (slope > 0.45f || h > 3.0f) {
                    if (r() < 0.22f) add(tile, anywhere(), M::Pebbles, 0.9f + 1.1f * r());
                    continue;
                }
                const float meadow = noise(mid * 0.17f, 1) + 0.35f * noise(mid * 0.6f, 2) - 0.17f;
                const int tufts = meadow > 0.62f ? 3 : meadow > 0.42f ? 2 : r() < 0.45f ? 1 : 0;
                const vec2 clump = anywhere();
                const M grass = noise(mid * 0.09f, 4) > 0.55f ? M::GrassB : M::GrassA;
                for (int i = 0; i < tufts; ++i)
                    add(tile, i == 0 ? clump : near(clump, 0.7f), r() < 0.8f ? grass : M::GrassA, (0.75f + 0.55f * r()) * (1 - 0.35f * forest));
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
            for (const float y : {-0.5f, 4.0f}) {
                const vec3 p = c.cam.atHeight(px, y);
                lo = glm::min(lo, vec2(p.x, p.z));
                hi = glm::max(hi, vec2(p.x, p.z));
            }
        const int x0 = std::max(static_cast<int>(lo.x) - 1, 0), x1 = std::min(static_cast<int>(hi.x) + 1, Map::N - 1);
        const int y0 = std::max(static_cast<int>(lo.y) - 1, 0), y1 = std::min(static_cast<int>(hi.y) + 1, Map::N - 1);
        // Zoomed far out the small things cannot be seen anyway, so most of them are left out.
        const float keep = std::min(1.0f, std::pow(19 / c.cam.height, 2.0f));
        const bool winter = c.snow > 0.4f, fireflies = c.night > 0.5f && c.snow < 0.3f;
        const float bright = 1 + 0.35f * c.snow;

        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const Tile t{x, y};
                const auto tile = static_cast<size_t>(Map::idx(t));
                const bool glow = fireflies && shore_[tile] && hash01(static_cast<uint32_t>(tile) * 5u + 1) < 0.12f;
                if (first_[tile] == first_[tile + 1] && !glow) continue;
                const vec2 mid(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                if (!c.onScreen(flat3(mid, c.ground(mid)), 1.0f) || !(c.view.revealAll || c.w.explored(c.view.player, t))) continue;
                if (glow) firefly(c, mid, static_cast<uint32_t>(tile));
                if (trodden_[tile] > 24 || c.w.occupantOf(t)) continue;
                for (uint32_t i = first_[tile]; i < first_[tile + 1]; ++i) {
                    const Tuft& f = cover_[i];
                    if (f.rank > keep) continue;
                    float size = f.size;
                    if (winter) {
                        if (f.mesh == M::FlowerWhite || f.mesh == M::FlowerRed || f.mesh == M::Mushroom) continue;
                        if (f.mesh == M::GrassA || f.mesh == M::GrassB || f.mesh == M::Fern) {
                            if (f.rank < 0.6f * keep) continue;
                            size *= 0.75f;
                        }
                    }
                    c.out.add(f.mesh, instance(place(f.pos, f.yaw, size), {1, 1, 1, 1}, {f.rank * kTau, 0, 1e6f, bright}));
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
