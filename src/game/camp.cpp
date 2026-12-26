// The camp: buildings and building sites, the fire that keeps everyone alive, its smoke and light,
// and the weather that falls on all of it. The shapes are made in dwellings.cpp.
#include "game/earthworks.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using engine::hash01;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {

constexpr float kPi = glm::pi<float>();
float jitter(uint32_t n, float by) { return (hash01(n) * 2 - 1) * by; }

// --- the camp at play ------------------------------------------------------------------------

const vec3 kToEye = glm::normalize(vec3(1, 0, 1)), kAcross = glm::normalize(vec3(1, 0, -1));

float height(Type t) {
    switch (t) {
        case Type::Hearth: return 2.9f;
        case Type::Hut: return 2.65f;
        case Type::DryingRack: return 1.85f;
        case Type::Stockpile: return 1.2f;
        case Type::Lodge: return 3.25f;
        case Type::Cave: return 3.3f;
        case Type::HideFrame: return 1.95f;
        case Type::Workshop: return 1.6f;
        case Type::Smokehouse: return 2.9f;
        case Type::BoneHouse: return 2.5f;
        case Type::SpiritPole: return 3.2f;
        default: return 0.6f;
    }
}

struct Stores {
    float food = 0, wood = 0, stone = 0;    // 0..1, how full the camp looks
};
Stores storesOf(const Player& p) {
    return {glm::clamp(static_cast<float>(p.dried + p.raw) / 300, 0.0f, 1.0f), glm::clamp(static_cast<float>(p.wood) / 300, 0.0f, 1.0f),
            glm::clamp(static_cast<float>(p.stone) / 200, 0.0f, 1.0f)};
}

// Everything that stands still on a building's footprint.
float loom(Type t) {
    switch (t) {
        case Type::Hut: case Type::BoneHouse: case Type::Lodge: case Type::Smokehouse: case Type::SpiritPole: return 1.32f;
        case Type::DryingRack: case Type::HideFrame: case Type::Workshop: return 1.15f;
        default: return 1.0f;
    }
}

void shell(DrawList& out, Type t, const mat4& base, vec4 tint, vec4 params, const Stores& s) {
    // Shelters loom over the people who made them.
    const mat4 grand = glm::scale(mat4(1), t == Type::Cave ? vec3(1.14f, 1.42f, 1.14f) : vec3(1.07f, loom(t), 1.07f));
    auto add = [&](M m, const mat4& local) { out.add(m, instance(base * grand * local, tint, params)); };
    const mat4 one(1);
    switch (t) {
        case Type::Hearth:
            add(M::HearthStones, one);
            add(M::HearthTotem, one);
            add(M::HearthTent, one);
            break;
        case Type::Hut: add(M::Hut, one); break;
        case Type::Cave: add(M::Cave, one); break;
        case Type::HideFrame: add(M::HideFrame, one); break;
        case Type::Workshop: add(M::Workshop, one); break;
        case Type::Smokehouse: add(M::Smokehouse, one); break;
        case Type::BoneHouse: add(M::BoneHouse, one); break;
        case Type::SpiritPole: add(M::SpiritPole, one); break;
        case Type::Lodge: add(M::Lodge, one); break;
        case Type::Snare: add(M::SnareFrame, one); break;
        case Type::Campfire: add(M::CampStones, one); break;
        case Type::DryingRack: {
            add(M::Rack, one);
            const int hung = static_cast<int>(std::ceil(s.food * 6));
            constexpr float spot[6][2] = {{-0.4f, 0.42f}, {0.42f, 0.42f}, {-0.42f, 0}, {0.4f, 0}, {0.4f, -0.42f}, {-0.4f, -0.42f}};
            for (int i = 0; i < hung; ++i) add(M::RackFood, place({spot[i][0], 0, spot[i][1]}, i % 2 ? kPi : 0.0f));
            break;
        }
        case Type::Stockpile:
            add(M::Stockpile, one);
            if (s.wood > 0.01f)
                add(M::PileWood, glm::scale(glm::translate(one, vec3(-0.42f, 0.06f, -0.15f)), vec3(1, 0.3f + 0.95f * s.wood, 0.55f + 0.55f * s.wood)));
            if (s.stone > 0.01f) add(M::PileStone, place({0.45f, 0, 0.1f}, 0, 0.5f + 0.75f * std::sqrt(s.stone)));
            break;
        default: break;
    }
}

int burst(float perSecond, float dt) { return static_cast<int>(perSecond * dt + Effects::random()); }

void dust(Effects& fx, vec3 at, float radius, int n, vec3 rgb = {0.55f, 0.45f, 0.33f}) {
    for (int i = 0; i < n; ++i) {
        const float a = Effects::random(0, 2 * kPi), r = radius * Effects::random(0.6f, 1.1f);
        const vec3 d(std::cos(a), 0, std::sin(a));
        fx.spawn({.look = {at + d * r + vec3(0, Effects::random(0.05f, 0.35f), 0), Effects::random(0.14f, 0.3f), vec4(rgb * Effects::random(0.85f, 1.15f), 0.75f), Puff, 0, Effects::random(), 0},
                  .velocity = d * Effects::random(0.3f, 1.1f) + vec3(0, Effects::random(0.1f, 0.6f), 0),
                  .drag = 2.0f, .life = Effects::random(0.6f, 1.3f), .grow = 0.22f});
    }
}

void splinters(Effects& fx, vec3 at, float radius, int n) {
    for (int i = 0; i < n; ++i) {
        const vec3 d(Effects::random(-1, 1), 0, Effects::random(-1, 1));
        const vec3 rgb = i % 3 ? vec3(0.34f, 0.23f, 0.14f) : vec3(0.78f, 0.70f, 0.52f);
        fx.spawn({.look = {at + d * radius + vec3(0, Effects::random(0.2f, 1.0f), 0), Effects::random(0.03f, 0.075f), vec4(rgb, 1), Chip, 0, Effects::random(), 0},
                  .velocity = d * 1.6f + vec3(0, Effects::random(1.0f, 3.2f), 0), .gravity = 7, .life = Effects::random(1.0f, 2.2f),
                  .settle = true});
    }
}

void smoke(Effects& fx, vec3 at, float size, float alpha, float grey, float rise) {
    const float g = grey * Effects::random(0.85f, 1.15f), life = Effects::random(6.5f, 9.5f);
    const vec3 p = at + vec3(Effects::random(-0.08f, 0.08f), 0, Effects::random(-0.08f, 0.08f)) - Camera::forward() * fx.forward;
    const vec3 v = fx.wind * Effects::random(0.6f, 1.3f) + vec3(Effects::random(-0.1f, 0.1f), rise, Effects::random(-0.1f, 0.1f));
    const vec3 rgb = vec3(1.08f, 1.0f, 0.92f) * g;
    fx.spawn({.look = {p, size * 1.5f, vec4(rgb * 0.70f, alpha * 0.60f), Puff, Effects::random(0, 6.28f), Effects::random(), 0},
              .velocity = v, .drag = 0.05f, .life = life, .grow = size * 0.95f, .spin = Effects::random(-0.25f, 0.25f)});
    // and a denser curl at its root
    fx.spawn({.look = {p, size * 0.75f, vec4(rgb * 0.62f, alpha * 0.45f), Puff, 0, Effects::random(), 0}, .velocity = v, .drag = 0.05f, .life = life * 0.4f, .grow = size * 0.6f});
}

class Camp : public Part {
    bool owns(Type t) const override { return isBuilding(t); }

    void onEvent(const World& w, const Event& e) override {
        const bool site = e.kind == Event::Placed || e.kind == Event::Built;
        const bool gone = (e.kind == Event::Death && isBuilding(e.type) && e.type != Type::Cave) || e.kind == Event::Breached || e.kind == Event::Pitfall;
        if (site || gone) pending_.push_back({e, w.now()});
    }

    void begin(Ctx& c) override {
        for (const auto& [e, tick] : pending_)
            if (c.w.now() - tick < kTicksPerSecond) happen(c, e);   // studio runs skip hours; old news is no news
        pending_.clear();
        std::erase_if(builtAt_, [&](const auto& kv) { return c.time - kv.second > 2; });
        works_.begin(c);
        fires(c);
        wildfire(c);
        ruins(c);
        ghost(c);
        snowfall(c);
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float) override {   // buildings always face the eye, not their random heading
        if (Earthworks::owns(e.type)) { works_.draw(c, e, at); return; }
        const Def& d = def(e.type);
        const float size = static_cast<float>(d.footprint), h = height(e.type);
        const vec4 tint(tribeColor(e.owner), 1);
        const Stores stores = storesOf(c.w.player(e.owner));
        vec4 params(static_cast<float>(e.seed % 100) * 0.1f, 0, 1e6f, 1);
        mat4 base = place(at, 0);
        c.out.decals.push_back({at + vec3(0, 0.03f, 0), size * (e.type == Type::Campfire ? 0.6f : 0.72f), {0.07f, 0.045f, 0.03f, 0.5f}, Shadow, 0, 0, 1});

        if (!e.built()) {
            const float done = std::max(static_cast<float>(e.progress) / static_cast<float>(d.makeTicks), 0.0f);    // below 0 while the ground is still being levelled
            // trodden earth, then poles, then the thing itself grows up inside them
            c.out.decals.push_back({at + vec3(0, 0.035f, 0), size * 0.55f, {0.36f, 0.27f, 0.17f, 0.75f}, Shadow, 0, 0, 1});
            if (e.progress < 0) return;
            c.out.add(M::Scaffold, instance(glm::scale(base, vec3(size * 0.94f, std::max(h * 0.85f, 0.5f), size * 0.94f)), tint, params));
            params.z = at.y + 0.08f + h * done;
            shell(c.out, e.type, base, tint, params, {});
            return;
        }

        if (const auto it = builtAt_.find(e.id.v); it != builtAt_.end()) {
            const float t = c.time - it->second, k = std::sin(t * 15) * std::exp(-t * 4.5f) * 0.2f;
            base = glm::scale(base, vec3(1 - k * 0.5f, 1 + k, 1 - k * 0.5f));
        }
        const float health = static_cast<float>(e.hp) / static_cast<float>(d.hp);
        if (health < 0.6f) {
            const float hurt = (0.6f - health) / 0.6f, lean = e.seed & 1 ? 1.0f : -1.0f;
            base = glm::rotate(base, lean * (0.04f + 0.13f * hurt), vec3(0.8f, 0, 0.6f));
            params.w = 1 - 0.35f * hurt;
            for (int i = burst(2 + 5 * hurt, c.dt); i > 0; --i)
                smoke(c.fx, at + vec3(Effects::random(-0.3f, 0.3f) * size, h * 0.55f, Effects::random(-0.3f, 0.3f) * size), 0.2f, 0.65f, 0.17f, 0.75f);
        }
        shell(c.out, e.type, base, tint, params, stores);
        if (e.type == Type::Cave && e.owner) c.out.add(M::CavePaint, instance(base * glm::scale(mat4(1), vec3(1.14f, 1.42f, 1.14f)), tint, params));

        const bool cold = c.w.dark() || c.w.temperature() < 6;
        if (cold && (e.type == Type::Hut || e.type == Type::Lodge)) {
            const vec3 top = at + (e.type == Type::Hut ? vec3(0, 2.05f, 0) : vec3(-0.48f, 2.25f, 0));
            for (int i = burst(2.6f, c.dt); i > 0; --i) smoke(c.fx, top, 0.14f, 0.7f, 0.55f, 0.5f);
        }
        if (c.w.lampLit(e) && c.night > 0.05f) {        // a hollow stone with fat in it: the skins shine from within
            const float flicker = 1 + 0.05f * std::sin(c.time * 7 + params.x) + 0.03f * std::sin(c.time * 17 + params.x * 3);
            c.light(at + vec3(0, 0.6f, 0), 1.5f * size, vec3(1.15f, 0.55f, 0.18f) * (c.night * flicker));
            c.out.decals.push_back({at + kToEye * (size * 0.42f) + vec3(0, 0.06f, 0), size * 0.8f, {0.85f, 0.42f, 0.12f, 0.34f * c.night * flicker}, Shadow, 0, 0, 1});
        }
        if (e.type == Type::Smokehouse && c.w.player(e.owner).raw > 0 && c.w.player(e.owner).wood > 0)
            for (int i = burst(4.0f, c.dt); i > 0; --i) smoke(c.fx, at + vec3(0, 2.6f, 0), 0.17f, 0.7f, 0.5f, 0.55f);
        if (e.type == Type::Snare && e.amount > 0) {
            const float sway = std::sin(c.time * 1.7f + static_cast<float>(e.seed % 7)) * 0.1f;
            c.out.add(M::Hare, instance(glm::rotate(glm::translate(base, vec3(0.2f, 0.42f, 0.2f)), 0.8f + sway * 2, vec3(0, 1, 0))));
        }
        if (e.type == Type::Hearth || e.type == Type::Campfire) fire(c, e, at, base);
    }

private:
    struct News { Event e; uint32_t tick; };
    struct Ruin { Type type; vec3 at; int owner; float since; };
    std::vector<News> pending_;
    std::vector<Ruin> ruins_;
    std::unordered_map<uint32_t, float> builtAt_;
    Earthworks works_;

    void happen(Ctx& c, const Event& e) {
        const vec2 p(e.at.x.toFloat(), e.at.y.toFloat());
        if (!c.seen(p)) return;
        const vec3 at(p.x, c.ground(p), p.y);
        if (e.kind == Event::Pitfall) {
            dust(c.fx, at + vec3(0, 0.2f, 0), 0.5f, 14);
            splinters(c.fx, at, 0.4f, e.value ? 26 : 12);
            return;
        }
        if (e.kind == Event::Breached && std::any_of(ruins_.begin(), ruins_.end(), [&](const Ruin& r) { return c.time - r.since < 0.1f && glm::distance(r.at, at) < 0.5f; })) return;     // seen already
        const float r = static_cast<float>(def(e.type).footprint) * 0.5f;
        if (e.kind == Event::Placed) {
            dust(c.fx, at, r, static_cast<int>(14 * r));
        } else if (e.kind == Event::Built) {
            builtAt_[e.who.v] = c.time;
            dust(c.fx, at, r * 1.1f, static_cast<int>(22 * r));
        } else {
            ruins_.push_back({e.type, at, e.player, c.time});
            dust(c.fx, at, r, static_cast<int>(26 * r), {0.42f, 0.34f, 0.26f});
            splinters(c.fx, at, r * 0.7f, static_cast<int>(30 * r));
        }
    }

    // Down it goes: a shudder, a lean, then into the earth.
    void ruins(Ctx& c) {
        std::erase_if(ruins_, [&](const Ruin& r) { return c.time - r.since > 4; });
        for (const Ruin& r : ruins_) {
            const float t = c.time - r.since, fall = std::min(t / 1.1f, 1.0f), k = fall * fall;
            if (Earthworks::owns(r.type)) { Earthworks::fall(c, r.type, r.at, r.owner, t); continue; }
            mat4 base = place(r.at - vec3(0, k * height(r.type) * 0.55f, 0), 0);
            base = glm::rotate(base, k * 0.5f + (t < 0.3f ? std::sin(t * 60) * 0.03f : 0.0f), vec3(0.6f, 0, -0.8f));
            base = glm::scale(base, vec3(1 + 0.15f * k, 1 - 0.4f * k, 1 + 0.15f * k));
            shell(c.out, r.type, base, {tribeColor(r.owner), 1 - smooth01((t - 2.5f) / 1.5f)}, {0, 0, 1e6f, 0.75f}, {});
            if (t < 2.5f && c.onScreen(r.at, 3))
                for (int i = burst(10 * (1 - t / 2.5f), c.dt); i > 0; --i) smoke(c.fx, r.at + vec3(0, 0.3f, 0), 0.3f, 0.5f, 0.36f, 0.35f);
        }
    }

    void fires(Ctx& c) {
        for (const Entity& e : c.w.entities()) {
            if ((e.type != Type::Hearth && e.type != Type::Campfire && e.type != Type::RoastPit) || !e.lit()) continue;
            const vec2 p(e.pos.x.toFloat(), e.pos.y.toFloat());
            const float radius = e.type == Type::Hearth ? 9.0f : 6.0f;
            const vec3 at(p.x, c.ground(p), p.y);
            if (!c.onScreen(at, radius) || !(c.view.revealAll || c.w.explored(c.view.player, tileOf(e.pos)))) continue;
            const float fuel = static_cast<float>(e.fuel) / static_cast<float>(fuelRoom(e.type)), s = static_cast<float>(e.seed % 64);
            const float flicker = 1 + 0.09f * std::sin(c.time * 11 + s) + 0.06f * std::sin(c.time * 23.7f + s * 2) + 0.04f * std::sin(c.time * 5.3f);
            const float power = (0.3f + 1.7f * c.night) * (0.45f + 0.55f * fuel) * flicker;
            const vec3 color = glm::mix(vec3(0.9f, 0.27f, 0.08f), vec3(1.0f, 0.46f, 0.16f), fuel);
            if (e.type == Type::RoastPit) stoke(c, e, {at.x, c.ground({at.x + 0.49f, at.z}), at.z});
            c.light(at + vec3(0, 1.1f, 0), radius * (0.65f + 0.35f * fuel) * (0.96f + 0.04f * flicker), color * power);
        }
    }

    // Burning grass is a low restless line of tongues; a burning tree is a torch.
    void wildfire(Ctx& c) {
        int lamps = 0;
        for (const uint16_t i : c.w.burning()) {
            const Tile t{i % Map::N, i / Map::N};
            const vec2 mid(static_cast<float>(t.x) + 0.5f, static_cast<float>(t.y) + 0.5f);
            const vec3 at(mid.x, c.ground(mid), mid.y);
            if (!c.onScreen(at, 8) || !(c.view.revealAll || c.w.explored(c.view.player, t))) continue;
            const Entity* tree = c.w.occupantOf(t);
            if (tree && tree->type != Type::Tree) tree = nullptr;
            const float size = tree ? treeSize(tree->seed) : 1.0f, tall = tree && !tree->felled() ? 3.0f * size * treeTall(tree->seed) : 0.0f;
            const float left = std::min(static_cast<float>(c.w.ground().fire[i]) / 2.0f, 1.0f);
            const uint32_t seed = i * 13u;
            const bool seen = c.seen(mid);
            if (seen) {
                for (uint32_t k = 0; k < 4; ++k) {
                    const vec2 p = mid + vec2(hash01(seed + k) - 0.5f, hash01(seed + k + 40) - 0.5f) * 0.95f;
                    tongue(c, {p.x, c.ground(p) - 0.03f, p.y}, 0.62f, (0.42f + 0.5f * hash01(seed + k + 80)) * left, {1.0f, 0.34f + 0.12f * hash01(seed + k + 9), 0.07f}, 0.85f, seed + k);
                }
                tongue(c, at, 0.34f, 0.42f * left, {1.0f, 0.74f, 0.28f}, 1, seed + 7);
                for (uint32_t k = 0; k < 5 && tall > 0; ++k) {
                    const float h = tall * (0.12f + 0.17f * static_cast<float>(k)), wide = (0.55f - 0.08f * static_cast<float>(k)) * size;
                    const vec2 p = mid + vec2(hash01(seed + k + 20) - 0.5f, hash01(seed + k + 60) - 0.5f) * wide;
                    tongue(c, {p.x, at.y + h, p.y}, 1.5f * wide + 0.3f, (0.95f + 0.6f * hash01(seed + k)) * size * left, {1.0f, 0.32f + 0.05f * static_cast<float>(k), 0.06f}, 0.9f, seed + k + 11);
                }
                if (i % 5 == 0 && lamps < 5) {
                    ++lamps;
                    c.light(at + vec3(0, 1 + tall * 0.4f, 0), 6.5f, vec3(1.0f, 0.38f, 0.10f) * ((0.5f + 1.3f * c.night) * (1 + 0.12f * std::sin(c.time * 13 + static_cast<float>(i)))));
                }
            }
            for (int n = burst(tree ? 3.6f : 1.7f, c.dt); n > 0; --n) smoke(c.fx, at + vec3(0, 0.5f + tall * 0.7f, 0), tree ? 0.46f : 0.32f, 0.55f, 0.11f, tree ? 1.3f : 0.95f);
            for (int n = seen ? burst(tree ? 5.0f : 2.0f, c.dt) : 0; n > 0; --n)
                c.fx.spawn({.look = {at + vec3(Effects::random(-0.4f, 0.4f), 0.4f + tall * Effects::random(), Effects::random(-0.4f, 0.4f)), Effects::random(0.012f, 0.028f), {1.0f, 0.6f, 0.2f, 1}, Spark, 0, Effects::random(), 0},
                            .velocity = c.fx.wind * Effects::random(0.8f, 1.8f) + vec3(Effects::random(-0.3f, 0.3f), Effects::random(0.8f, 2.2f), Effects::random(-0.3f, 0.3f)), .gravity = -0.3f, .drag = 0.3f, .life = Effects::random(0.8f, 2.4f)});
        }
    }

    // One licking tongue, redrawn ten times a second the way an animator shoots on twos, with a
    // smooth breath underneath so it never stutters.
    void tongue(Ctx& c, vec3 root, float width, float tall, vec3 rgb, float glow, uint32_t seed) {
        const float beat = c.time * 10 + static_cast<float>(seed % 10) * 0.1f;
        const uint32_t pose = seed * 131 + static_cast<uint32_t>(beat);
        const float breath = std::sin(c.time * 7.3f + static_cast<float>(seed % 17)) * 0.5f + std::sin(c.time * 12.1f + static_cast<float>(seed % 7)) * 0.5f;
        const float h = tall * (1 + jitter(pose, 0.24f) + 0.09f * breath), w = width * (1 + jitter(pose + 1, 0.16f) - 0.05f * breath);
        const vec3 lean = c.fx.wind * 0.35f + vec3(jitter(pose + 2, 0.16f), 0, jitter(pose + 3, 0.16f));
        const float turn = kPi * 0.25f + jitter(pose + 4, 0.5f) + (hash01(pose + 5) > 0.5f ? kPi : 0.0f);
        mat4 m = place(root, turn);
        m[0] *= w;
        m[2] *= w;
        m[1] = vec4(lean * h + vec3(0, h, 0), 0);
        c.out.add(M::Flame, instance(m, vec4(rgb, 1), {0, glow, 1e6f, 1}));
    }

    void stoke(Ctx& c, const Entity& e, vec3 at) {                  // the fire on the stones of a roasting pit
        const uint32_t seed = e.seed | 1;
        const vec3 deep = at - vec3(0, 0.22f, 0);
        tongue(c, deep - kToEye * 0.10f + kAcross * 0.12f, 0.62f, 0.80f, {0.52f, 0.08f, 0.01f}, 0.45f, seed);
        tongue(c, deep - kAcross * 0.16f, 0.52f, 0.62f, {0.78f, 0.27f, 0.02f}, 0.8f, seed + 1);
        tongue(c, deep + kToEye * 0.12f + kAcross * 0.03f, 0.40f, 0.42f, {0.95f, 0.62f, 0.12f}, 1, seed + 2);
        for (int i = burst(2.2f, c.dt); i > 0; --i) smoke(c.fx, at + vec3(0, 0.5f, 0), 0.10f, 0.5f, 0.42f, 0.6f);
    }

    void fire(Ctx& c, const Entity& e, vec3 at, const mat4& base) {
        const bool great = e.type == Type::Hearth;
        const float fuel = static_cast<float>(e.fuel) / static_cast<float>(fuelRoom(e.type)), scale = great ? 1.0f : 0.68f;
        const Player& owner = c.w.player(e.owner);
        const uint32_t seed = e.seed | 1;
        if (great)
            c.out.add(M::HearthLogs, instance(base * glm::scale(mat4(1), vec3(0.75f + 0.25f * fuel)), {1, 1, 1, 1}, {0, 0, 1e6f, e.lit() ? 1.0f : 0.6f}));
        const vec3 heart = at + vec3(0, 0.1f * scale, 0);

        if (!e.lit()) {
            for (int i = burst(3.0f, c.dt); i > 0; --i) smoke(c.fx, heart + vec3(0, 0.2f, 0), 0.085f * scale, 0.65f, 0.55f, 0.4f);
            return;
        }
        // size and colour tell how hungry it is
        const float big = scale * (0.42f + 0.68f * fuel), hot = smooth01(fuel * 2.2f);
        const vec3 red = glm::mix(vec3(0.34f, 0.04f, 0.01f), vec3(0.52f, 0.08f, 0.01f), hot);
        const vec3 orange = glm::mix(vec3(0.55f, 0.11f, 0.01f), vec3(0.78f, 0.27f, 0.02f), hot);
        const vec3 yellow = glm::mix(vec3(0.7f, 0.22f, 0.02f), vec3(0.95f, 0.62f, 0.12f), hot);
        // back to front, so each brighter tongue overlaps the one behind it
        tongue(c, heart - kToEye * 0.14f * big + kAcross * 0.14f * big, 0.95f * big, 1.12f * big, red, 0.45f, seed);
        tongue(c, heart - kToEye * 0.06f * big - kAcross * 0.24f * big, 0.75f * big, 0.82f * big, red, 0.45f, seed + 1);
        tongue(c, heart + kToEye * 0.08f * big + kAcross * 0.08f * big, 0.85f * big, 0.92f * big, orange, 0.8f, seed + 2);
        tongue(c, heart + kToEye * 0.16f * big - kAcross * 0.14f * big, 0.6f * big, 0.66f * big, orange, 0.8f, seed + 3);
        tongue(c, heart + kToEye * 0.3f * big + kAcross * 0.02f * big, 0.52f * big, 0.52f * big, yellow, 1, seed + 4);
        if (fuel > 0.55f) tongue(c, heart + kToEye * 0.2f * big + kAcross * 0.34f * big, 0.34f * big, 0.42f * big, orange, 0.8f, seed + 5);

        for (int i = burst((great ? 7.0f : 3.5f) * (0.35f + fuel), c.dt); i > 0; --i)
            c.fx.spawn({.look = {heart + vec3(Effects::random(-0.25f, 0.25f) * scale, Effects::random(0.3f, 0.9f) * big, Effects::random(-0.25f, 0.25f) * scale),
                                 Effects::random(0.018f, 0.038f), {0.95f, Effects::random(0.25f, 0.6f), 0.06f, 1}, Spark, 0, Effects::random(), 0},
                        .velocity = vec3(Effects::random(-0.4f, 0.4f), Effects::random(0.6f, 1.7f), Effects::random(-0.4f, 0.4f)) + c.fx.wind,
                        .drag = 0.4f, .life = Effects::random(0.8f, 2.0f), .grow = -0.008f});
        const float smoky = 1 - hot;
        for (int i = burst((great ? 3.4f : 4.0f) + 2.0f * smoky, c.dt); i > 0; --i)
            smoke(c.fx, heart + vec3(0, 1.4f * big, 0), 0.22f * scale, (0.42f + 0.35f * smoky) * (e.owner ? 1.0f : 0.3f), 0.42f - 0.2f * smoky, great ? 0.9f : 0.6f);     // everybody brings their driest wood to the meeting
        if (c.night > 0.05f)
            c.out.decals.push_back({at + vec3(0, 0.07f, 0), (great ? 2.6f : 1.6f) * (0.6f + 0.4f * fuel), {0.85f, 0.36f, 0.08f, 0.45f * c.night}, Shadow, 0, 0, 1});

        if (owner.raw > 0) {  // supper
            if (great) {
                const int joints = std::min(1 + owner.raw / 25, 3);
                for (int i = 0; i < joints; ++i) {
                    const vec3 p = at + kAcross * (static_cast<float>(i - joints / 2) * 0.34f + 0.06f) + vec3(0, 1.0f, 0);
                    const mat4 m = glm::rotate(place(p, kPi * 0.25f), kPi + 0.08f * std::sin(c.time * 1.7f + static_cast<float>(i)), vec3(0, 0, 1));
                    c.out.add(M::MeatHaunch, instance(m, {1, 1, 1, 1}, {0, 0, 1e6f, 0.9f}));
                }
            } else {
                c.out.add(M::MeatHaunch, instance(glm::rotate(place(at + vec3(0, 0.55f, 0), kPi * 0.25f), 1.4f, vec3(0, 0, 1)), {1, 1, 1, 1}));
            }
        }
    }

    void ghost(Ctx& c) {
        const Ghost& g = c.view.ghost;
        if (g.type == Type::None) return;
        if (Earthworks::owns(g.type)) Earthworks::ghost(c, g);
        if (!g.tiles.empty()) return;
        const float size = static_cast<float>(def(g.type).footprint);
        const vec2 p(static_cast<float>(g.corner.x) + size / 2, static_cast<float>(g.corner.y) + size / 2);
        const vec3 at(p.x, c.ground(p), p.y);
        const vec4 tint = g.allowed ? vec4(0.86f, 0.76f, 0.58f, 0.55f) : vec4(0.8f, 0.07f, 0.02f, 0.55f);
        shell(c.out, g.type, place(at, 0), tint, {0, 0, 1e6f, g.allowed ? 1.5f : 0.6f}, {0.5f, 0.5f, 0.5f});        // the works in the earth are drawn already
        const vec4 mark = g.allowed ? vec4(0.95f, 0.86f, 0.64f, 0.6f) : vec4(0.8f, 0.1f, 0.04f, 0.75f);
        // one dab of pigment per tile of the footprint, on the terrain as it lies
        for (int y = 0; y < def(g.type).footprint; ++y)
            for (int x = 0; x < def(g.type).footprint; ++x) {
                const vec2 q(static_cast<float>(g.corner.x + x) + 0.5f, static_cast<float>(g.corner.y + y) + 0.5f);
                c.out.decals.push_back({{q.x, std::max(c.ground(q), 0.0f) + 0.06f, q.y}, 0.46f, {mark.r, mark.g, mark.b, mark.a * 0.55f}, Puff, 0, 0, 1});
            }
        c.out.decals.push_back({at + vec3(0, 0.08f, 0), size * 0.75f, mark, Ring, 0, 0.4f, 1});
        if (!g.allowed)     // meshes keep their own colours, so wash the whole shape red
            c.out.particles.push_back({at + vec3(0, height(g.type) * 0.35f, 0), size * 0.75f, {0.85f, 0.06f, 0.02f, 0.55f}, Shadow, 0, 0, 0});
    }

    static sim::Vec2 exactly(glm::vec2 v) { return {sim::Fixed::fromRaw(static_cast<int64_t>(v.x * 65536)), sim::Fixed::fromRaw(static_cast<int64_t>(v.y * 65536))}; }

    // Every flake is a pure function of time, so the fall is steady from the first frame and when paused.
    void snowfall(Ctx& c) {
        const float storm = c.w.storm(exactly(c.cam.target)).toFloat(), snow = std::max(c.snow, storm * 1.1f);
        if (snow <= 0.2f) return;
        const float span = c.cam.height * 2.4f;
        const int flakes = static_cast<int>(420 * smooth01((snow - 0.2f) * 1.6f) * (1 + storm * 5.0f));
        const float gale = c.time * 5.5f * storm;         // up there it comes sideways
        const vec3 way(c.fx.wind.x * 1.6f + 5.5f * storm, -1.0f, c.fx.wind.z * 1.6f);
        const float slant = std::atan2(glm::dot(way, Camera::up()), glm::dot(way, Camera::right())), drawnOut = 8.0f * smooth01((storm - 0.2f) * 1.6f);
        auto wrap = [&](float v, float centre) { return centre - span / 2 + glm::mod(v - centre + span / 2, span); };
        for (int i = 0; i < flakes; ++i) {
            const uint32_t h = static_cast<uint32_t>(i) * 2654435761u;
            const float speed = 0.7f + hash01(h + 2) * 0.7f, sway = std::sin(c.time * 1.3f + hash01(h + 4) * 6.3f) * 0.25f;
            const float y = glm::mod(hash01(h + 3) * 6 - c.time * speed, 6.0f);
            const float x = wrap(hash01(h) * span + c.fx.blown.x * 1.6f + sway + gale, c.cam.target.x);
            const float z = wrap(hash01(h + 1) * span + c.fx.blown.z * 1.6f - sway, c.cam.target.y);
            const vec3 p(x, y + c.cam.lift, z);
            if (!c.onScreen(p, 0.2f)) continue;
            const float a = 0.85f * smooth01(y * 3) * smooth01((6 - y) * 0.8f);
            c.out.particles.push_back({p, (0.02f + hash01(h + 5) * 0.028f) * (1 - storm * 0.40f), {1.25f, 1.3f, 1.4f, a * (1 - storm * 0.2f)}, Snow, storm > 0 ? slant : 0, hash01(h + 6), -drawnOut * (0.6f + 0.8f * hash01(h + 7))});
        }
    }
};
}  // namespace
std::unique_ptr<Part> makeCamp() { return std::make_unique<Camp>(); }
}  // namespace game
