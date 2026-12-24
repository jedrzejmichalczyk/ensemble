#include "game/theatre.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <tuple>
#include "game/land.h"
#include "game/parts.h"

namespace game {
using namespace sim;
using engine::hash01;
using glm::mat4, glm::vec2, glm::vec3, glm::vec4;

const char* nameOf(Tableau t) {
    constexpr const char* names[] = {"cave", "morning", "leaving", "winter", "strangers", "hunt", "hands", "goodland", "coldhearth"};
    return names[static_cast<size_t>(t)];
}
const Words& wordsOf(Tableau t) {
    static constexpr Words words[] = {
        {"", "", ""},
        {"The first morning", "", ""},
        {"", "", ""}, {"", "", ""}, {"", "", ""}, {"", "", ""}, {"", "", ""}, {"", "", ""}, {"", "", ""}};
    return words[static_cast<size_t>(t)];
}

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();
float rad(float degrees) { return degrees * kPi / 180; }
vec4 a(vec3 rgb, float w) { return vec4(rgb, w); }

// The eye, the light and the colours of one tableau. Directions are aside / up / ahead of the eye.
struct Set {
    Land land;
    float high = 1.35f, open = 30, tilt = 1.5f, turn = 0;       // of the eye: above the ground, angle of view, degrees up and to the right
    vec2 from{0}, to{0};                                        // it drifts between these two places ...
    float over = 60;                                            // ... in so many seconds, and back
    float near = 0.2f, focus = 12, shadows = 15;
    vec3 light{0, 0.3f, 1};                                     // where it comes from
    vec3 sun{1}, ambient{0.3f};
    float night = 0;
    vec3 air{0.3f}; float haze = 0.0016f, halo = 0.3f, mist = 0.03f, mistAt = 0.5f;    // mist lies on that height
    vec4 low{0.88f, 0.98f, 1.12f, 0.74f}, high_{1.06f, 1.0f, 0.90f, 0.35f};
    vec3 disc{0, 0.1f, 1}; float discWide = 0;                  // of the sun or the moon in the sky, degrees across; 0 for none
    SkyUniforms sky{};
    vec2 wind{0.2f, 0};                                         // aside, ahead
    float flakes = 0, embers = 0, dust = 0, snowOnThings = 0;
};

struct Who {
    uint32_t id;
    bool hunter = false, child = false;
    int tribe = 1;
    bool torch = false;
    uint32_t looks = 0;                 // changes the person, not the part they play
};
}  // namespace

struct Theatre::Impl {
    std::unique_ptr<Part> people, beasts, camp;
    Effects fx;
    World w{7};                         // nothing ever happens in it; the actors only need something to stand in
    Camera cam;
    ViewState view;
    Tableau now = Tableau::Count;
    Set set;
    Stage stage;
    float time = 100, age = 0;

    explicit Impl(const Models& m) : people(makePeople(m)), beasts(makeBeasts()), camp(makeCamp()) {
        view.revealAll = true;
        fx.forward = 0;
    }

    // --- what the director calls out. Places are aside / ahead of the eye.
    Ctx* c = nullptr;

    vec3 at(vec2 p) const { return set.land.place(p); }
    static float yaw(vec2 facing) {
        const vec3 d = Land::aside() * facing.x + Land::ahead() * facing.y;
        return std::atan2(d.x, d.z);
    }
    Entity actor(uint32_t id, Type type, int owner) const {
        Entity e;
        e.id.v = 5000 + id, e.type = type, e.owner = static_cast<uint8_t>(owner), e.seed = id * 7919u + 13, e.hp = def(type).hp;
        return e;
    }
    void person(const Who& who, vec2 p, vec2 facing, Act act, float walked = 0, float lift = 0) {
        Entity e = actor(who.id, who.hunter ? Type::Hunter : Type::Gatherer, who.tribe);
        e.seed += who.looks * 104729u;
        e.name = static_cast<decltype(e.name)>((who.id * 5 + who.looks) % kNameCount);
        if (who.child) e.grownAt = w.now() + 99999;
        e.rushing = who.torch;
        e.workTick = static_cast<int>(time * kTicksPerSecond) % 26;
        people->strike(*c, e, at(p) + vec3(0, lift, 0), yaw(facing), act, walked);
    }
    // Somebody on the way: a step at a time along a line.
    void walker(const Who& who, vec2 from, vec2 way, float speed, Act act = Act::Walk) {
        const float gone = age * speed;
        person(who, from + way * gone, way, act, gone + hash01(who.id) * 2);
    }
    void beast(uint32_t id, Type type, vec2 p, vec2 facing, bool moves, float loom = 1, Task task = Task::Idle, Work work = Work::None, int tick = 0) {
        Entity e = actor(id, type, 0);
        e.task = task, e.work = work, e.workTick = tick;
        if (moves) e.prev = {1_fx, 0_fx};
        c->loom = loom;
        beasts->draw(*c, e, at(p), yaw(facing));
        c->loom = 1;
    }
    void prop(M m, vec2 p, float turn, float size = 1, float bright = 1, vec4 tint = {1, 1, 1, 1}, float sink = 0) {
        c->out.add(m, instance(place(at(p) - vec3(0, sink, 0), turn, size), tint, {hash01(static_cast<uint32_t>(std::abs(p.x * 977 + p.y * 331))) * 6, 0, 1e6f, bright}));
    }
    void pine(vec2 p, float size, uint32_t seed, float bright = 1) {
        const vec3 foot = at(p);
        const float turn = hash01(seed) * kTau, tall = size * (0.85f + 0.5f * hash01(seed + 1));
        c->out.add(M::Stump, instance(place(foot, turn, size), {1, 1, 1, 1}, {0, 0, 1e6f, bright}));
        const mat4 m = glm::scale(place(foot + vec3(0, 0.35f * size, 0), turn), vec3(size, tall, size));
        c->out.add(M::PineTrunk, instance(m, {1, 1, 1, 1}, {hash01(seed + 2) * 6, 0, 1e6f, bright}));
        c->out.add(M::PineCrown, instance(m, {1, 1, 1, 1}, {hash01(seed + 2) * 6, 0, 1e6f, bright * (0.8f + 0.4f * hash01(seed + 3))}));
    }
    void fire(vec2 p, float size = 1) {
        const vec3 heart = at(p);
        c->out.add(M::CampStones, instance(place(heart, 0.3f, size), {1, 1, 1, 1}, {0, 0, 1e6f, 0.8f}));
        c->out.decals.push_back({heart + vec3(0, 0.03f, 0), 0.75f * size, {0.03f, 0.02f, 0.015f, 0.6f}, Shadow, 0, 0, 1});
        const vec3 up(0, 1, 0), side = vec3(c->out.frame.right), near = glm::normalize(glm::cross(side, vec3(c->out.frame.up)));
        constexpr float tongues[][5] = {{-0.10f, -0.08f, 0.50f, 0.80f, 0.13f}, {0.13f, -0.04f, 0.42f, 0.66f, 0.57f}, {0.0f, 0.10f, 0.40f, 0.52f, 0.83f}, {-0.17f, 0.12f, 0.24f, 0.34f, 0.31f}, {0.20f, 0.12f, 0.24f, 0.30f, 0.71f}};
        for (const auto& t : tongues)       // aside, towards the eye, half width, height, seed
            c->out.particles.push_back({heart + (side * t[0] + near * t[1] + up * (0.08f + t[3] * 0.62f)) * size, t[3] * 0.72f * size, {1, 1, 1, 0.95f}, Blaze, 0, t[4], 0});
        if (c->dt <= 0) return;
        for (int n = static_cast<int>(9 * size * c->dt + Effects::random()); n > 0; --n)
            fx.spawn({.look = {heart + vec3(Effects::random(-0.2f, 0.2f), Effects::random(0.3f, 0.8f), Effects::random(-0.2f, 0.2f)) * size, Effects::random(0.007f, 0.016f), {0.95f, Effects::random(0.25f, 0.5f), 0.06f, 1}, Spark, 0, Effects::random(), 0},
                      .velocity = vec3(Effects::random(-0.35f, 0.35f), Effects::random(0.7f, 1.8f), Effects::random(-0.35f, 0.35f)) + fx.wind * 0.6f, .drag = 0.35f, .life = Effects::random(0.9f, 2.6f), .grow = -0.003f});
        for (int n = static_cast<int>(3.2f * size * c->dt + Effects::random()); n > 0; --n)
            fx.spawn({.look = {heart + vec3(Effects::random(-0.1f, 0.1f), 1.0f * size, Effects::random(-0.1f, 0.1f)), 0.16f * size, {0.10f, 0.09f, 0.085f, 0.20f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                      .velocity = fx.wind * Effects::random(0.6f, 1.2f) + vec3(0, 0.62f, 0), .drag = 0.05f, .life = Effects::random(5.0f, 8.0f), .grow = 0.17f, .spin = Effects::random(-0.2f, 0.2f)});
    }
    void glow(vec2 p, float up, float radius, vec3 color, uint32_t seed = 1) {
        const float s = static_cast<float>(seed) * 7.7f;
        const float flick = 1 + 0.10f * std::sin(time * 11 + s) + 0.07f * std::sin(time * 23.7f + s * 2) + 0.05f * std::sin(time * 5.3f + s);
        c->light(at(p) + vec3(0, up, 0), radius * (0.98f + 0.02f * flick), color * flick);
    }
    void herd(uint32_t id, vec2 from, vec2 way, float speed, int n, float gap, float loom = 1) {
        const float gone = age * speed;
        for (int i = 0; i < n; ++i) {
            const uint32_t h = id * 31 + static_cast<uint32_t>(i) * 5;
            const bool calf = i % 4 == 2;
            const vec2 p = from + way * (gone - (static_cast<float>(i) + 0.45f * hash01(h)) * gap) + vec2(way.y, -way.x) * ((hash01(h + 1) - 0.5f) * gap * 0.8f);
            beast(id + static_cast<uint32_t>(i), Type::Mammoth, p, way, true, loom * (calf ? 0.52f : 0.90f + 0.25f * hash01(h + 2)));
        }
    }

    void design(Tableau t);
    void play(Tableau t);
    void weather();
};

// --- the stages ------------------------------------------------------------------------------

void Theatre::Impl::design(Tableau t) {
    set = {};
    Land& l = set.land;
    SkyUniforms& s = set.sky;
    switch (t) {
        case Tableau::Cave:
            // The sun has gone down behind whoever looks: the shadow of the earth climbs up the sky, the last light stands on the ice, and the full moon rises.
            l.seed = 11, l.floor = 3.6f, l.drop = 2.9f, l.dropFrom = 10.5f, l.dropTo = 34;
            l.cave = {-1.45f, 4.3f, 3.9f, 9.0f};
            l.range = 380, l.deep = 420, l.high = 80, l.broad = 260, l.dusk = 22;
            l.horns = {{110, 900, 104, 250}, {-60, 1050, 92, 240}, {360, 980, 100, 260}};
            l.river = 5, l.riverAt = 9, l.riverRun = -0.05f;
            l.trodden = {{{1, 0}, {1, 12}, 9}};
            set.high = 1.45f, set.open = 31, set.tilt = 2.2f, set.turn = 0;
            set.from = {-0.22f, -0.3f}, set.to = {0.30f, 0.35f}, set.over = 46;
            set.light = {-0.55f, 0.17f, -1}, set.sun = vec3(1.9f, 0.78f, 0.52f), set.ambient = {0.155f, 0.215f, 0.345f}, set.night = 0.62f;
            set.air = {0.150f, 0.185f, 0.290f}, set.haze = 0.00085f, set.halo = 0.0f, set.mist = 0.05f, set.mistAt = 1.0f;
            s.zenith = a({0.022f, 0.045f, 0.125f}, 0), s.middle = a({0.235f, 0.165f, 0.265f}, 0), s.horizon = a({0.115f, 0.165f, 0.280f}, 0.17f);
            s.glow = a({0.10f, 0.11f, 0.13f}, 60), s.cloud = a({0.98f, 0.93f, 0.80f}, 0.34f);
            s.night = {0.55f, 0, 0.8f, 0.10f}, s.land = {120, 0.8f, 0.62f, 0.2f}, s.grass = a({0.20f, 0.17f, 0.105f}, 0.2f);
            set.disc = {0.225f, 0.165f, 1}, set.discWide = 2.2f;
            set.wind = {0.10f, 0.5f}, set.embers = 1, set.flakes = 0.12f;
            break;
        default: break;
    }
}

void Theatre::Impl::play(Tableau t) {
    switch (t) {
        case Tableau::Cave: {
            const vec2 hearth(1.15f, 8.1f);
            fire(hearth, 1.05f);
            glow(hearth, 0.75f, 8.0f, {0.42f, 0.205f, 0.075f}, 1);
            glow({-3.6f, 5.4f}, 1.6f, 7.0f, {0.66f, 0.37f, 0.165f}, 2);          // a lamp of stone and fat, for whoever paints
            glow({4.4f, 6.4f}, 1.4f, 5.5f, {0.40f, 0.20f, 0.075f}, 1);
            person({.id = 2, .looks = 3}, hearth + vec2(-1.05f, 0.35f), {1, -0.25f}, Act::Sit);
            person({.id = 3, .looks = 1}, hearth + vec2(-0.62f, 0.95f), {0.6f, -0.8f}, Act::Tell);
            person({.id = 4, .child = true}, hearth + vec2(0.62f, 0.85f), {-0.6f, -0.8f}, Act::Sit);
            person({.id = 5, .looks = 6}, hearth + vec2(1.12f, 0.30f), {-1, -0.2f}, Act::Sit);
            person({.id = 1, .hunter = true}, {3.15f, 10.3f}, {-0.25f, 1}, Act::Gaze);
            person({.id = 6, .looks = 2}, {-1.95f, 8.05f}, {-0.30f, 1}, Act::Paint);
            // what they own
            for (const auto& [m, x, y, turn, size] : {std::tuple{M::Pelts, 0.25f, 9.3f, 0.6f, 1.3f}, {M::Pelts, 2.75f, 8.9f, 2.0f, 1.2f}, {M::Basket, -0.75f, 7.55f, 0.4f, 1.2f}, {M::LogBundle, 2.05f, 6.9f, 1.9f, 1.1f},
                                                     {M::RoundStone, -2.9f, 7.1f, 0.3f, 0.34f}, {M::BoulderA, 4.1f, 9.3f, 2.1f, 0.95f}, {M::BoulderA, -1.05f, 9.9f, 0.7f, 0.55f}, {M::BlockB, 4.75f, 8.2f, 0.4f, 0.9f},
                                                     {M::Ribcage, -0.35f, 6.75f, 1.1f, 0.6f}, {M::FlintB, 2.75f, 7.35f, 2.2f, 0.22f}, {M::FlintC, 2.45f, 7.15f, 1.2f, 0.20f}, {M::RoundStone, -1.3f, 6.9f, 2.0f, 0.16f}})
                prop(m, {x, y}, turn, size, 1, {1, 1, 1, 1}, m == M::Basket ? -0.26f : m == M::Pelts || m == M::LogBundle ? -0.10f : 0.0f);
            for (const auto& [x, lean] : {std::pair{4.02f, 0.10f}, {4.16f, 0.17f}, {4.27f, 0.06f}})       // spears against the rock
                c->out.add(M::Spear, instance(glm::translate(segment(at({x - lean * 2.4f, 8.45f}), at({x, 8.95f}) + vec3(0, 1.02f, 0)), vec3(0, 0.55f, 0)), {1, 1, 1, 1}, {0, 0, 1e6f, 0.9f}));
            {   // a hollowed stone, a wick of moss, the fat of a deer
                const vec2 lamp(-2.75f, 7.55f);
                const vec3 q = at(lamp);
                c->out.add(M::RoundStone, instance(glm::scale(place(q, 0.4f), vec3(0.24f, 0.13f, 0.20f)), {1, 1, 1, 1}, {0, 0, 1e6f, 1.1f}));
                c->out.particles.push_back({q + vec3(0, 0.16f, 0), 0.085f, {1, 1, 1, 0.95f}, Blaze, 0, 0.44f, 0});
            }
            herd(60, {0, 40}, glm::normalize(vec2(1, -0.06f)), 0.50f, 9, 3.7f, 1.30f);
            herd(80, {34, 78}, glm::normalize(vec2(1, 0.10f)), 0.45f, 12, 5.0f, 1.25f);
            break;
        }
        default: break;
    }
}

// Snow and sparks are pure functions of time, like the snowfall of the valley.
void Theatre::Impl::weather() {
    const vec3 eye = vec3(c->out.frame.focus) + glm::cross(vec3(c->out.frame.right), vec3(c->out.frame.up)) * set.focus;
    const int flakes = static_cast<int>(900 * set.flakes);
    for (int i = 0; i < flakes; ++i) {
        const auto h = static_cast<uint32_t>(i) * 2654435761u;
        const float deep = 1.5f + 34 * std::pow(hash01(h), 1.5f), wide = deep * 0.62f + 1.5f, fall = 0.45f + 0.5f * hash01(h + 2);
        if (set.land.cave.top > 0 && deep < set.land.cave.ahead + 1.8f) continue;
        const float x = glm::mod(hash01(h + 1) * wide * 2 + time * (set.wind.x * 1.6f + 0.2f * hash01(h + 5)) + 0.3f * std::sin(time * 0.9f + hash01(h + 4) * 6), wide * 2) - wide;
        const float y = 6.5f - glm::mod(hash01(h + 3) * 9 + time * fall, 9.0f);
        const vec3 p = eye + Land::aside() * x + Land::ahead() * deep + vec3(0, y - 1.2f, 0);
        c->out.particles.push_back({p, 0.012f + 0.016f * hash01(h + 6), {1.0f, 1.03f, 1.1f, 0.75f}, Snow, 0, hash01(h + 7), 0});
    }
}

// --- the house -------------------------------------------------------------------------------

Theatre::Theatre(const Models& m) : impl_(std::make_unique<Impl>(m)) {}
Theatre::~Theatre() = default;
Tableau Theatre::showing() const { return impl_->now; }
float Theatre::age() const { return impl_->age; }

void Theatre::open(Tableau t) {
    Impl& s = *impl_;
    s.now = t, s.age = 0;
    s.design(t);
    const vec3 l = s.set.light;
    s.set.land.build(s.stage, glm::normalize(Land::aside() * l.x + vec3(0, l.y, 0) + Land::ahead() * l.z));
    s.fx = {};
    s.fx.forward = 0;
}

void Theatre::build(vec2 screen, float dt, float alive, float bars, float house, DrawList& out) {
    Impl& s = *impl_;
    const Set& set = s.set;
    s.time += dt, s.age += dt;
    for (auto& m : out.meshes) m.clear();
    out.people.clear();
    out.decals.clear();
    out.particles.clear();
    out.stage = &s.stage;

    // --- the eye
    const float aspect = screen.x / std::max(screen.y, 1.0f), half = std::tan(rad(set.open / 2)) * std::max(1.0f, 1.62f / aspect);        // a narrow window still shows everybody
    const float sway = 0.5f - 0.5f * std::cos(std::min(s.age / set.over, 1e4f) * kPi);
    const vec2 stand = glm::mix(set.from, set.to, sway);
    const vec3 eye = vec3(s.at({0, 0})) + Land::aside() * stand.x + Land::ahead() * stand.y + vec3(0, set.high, 0);
    const float turn = rad(set.turn), tilt = rad(set.tilt);
    const vec3 look = (Land::ahead() * std::cos(turn) + Land::aside() * std::sin(turn)) * std::cos(tilt) + vec3(0, std::sin(tilt), 0);
    const vec3 right = glm::normalize(glm::cross(look, vec3(0, 1, 0))), up = glm::cross(right, look), focus = eye + look * set.focus;

    FrameUniforms& f = out.frame;
    f = {};
    f.viewProj = glm::perspective(2 * std::atan(half), aspect, set.near, 3000.0f) * glm::lookAt(eye, eye + look, vec3(0, 1, 0));
    auto towards = [](vec3 v) { return glm::normalize(Land::aside() * v.x + vec3(0, v.y, 0) + Land::ahead() * v.z); };
    f.sunDir = vec4(towards(set.light), s.time);
    f.sunColor = vec4(set.sun, set.night);
    f.ambient = vec4(set.ambient, set.snowOnThings);
    f.right = vec4(right, screen.y / (2 * half * set.focus));
    f.up = vec4(up, std::floor(s.time * 5));
    f.screen = vec4(screen, Map::N, 0);
    f.focus = vec4(focus, set.mist);
    f.air = vec4(set.air, set.mistAt);
    f.lens = {half, set.focus, set.haze, set.halo};
    f.low = set.low, f.high = set.high_;
    f.reel = {alive, bars, house, set.land.dusk};
    out.sky = set.sky;
    out.sky.sun = vec4(towards(set.disc), set.discWide > 0 ? std::cos(rad(set.discWide / 2)) : 2.0f);

    // --- shadows of whoever stands near
    const mat4 lv = glm::lookAt(vec3(f.sunDir) * 60.0f, vec3(0), vec3(0, 1, 0));
    vec3 mid = vec3(lv * vec4(focus, 1));
    const float r = set.shadows, texel = 2 * r / 2048;
    mid.x = std::floor(mid.x / texel) * texel, mid.y = std::floor(mid.y / texel) * texel;
    f.shadowProj = glm::ortho(mid.x - r, mid.x + r, mid.y - r, mid.y + r, -mid.z - r * 1.6f - 30, -mid.z + r * 1.6f + 30) * lv;

    const vec3 blow = Land::aside() * set.wind.x + Land::ahead() * set.wind.y;
    s.fx.wind = blow;
    s.fx.blown += blow * dt;
    s.cam.target = {focus.x, focus.z};
    s.cam.height = 12, s.cam.screen = screen;
    Ctx ctx{s.w, s.cam, s.view, out, s.fx, 1, dt, s.time, set.night, set.snowOnThings, {}, {}, {}};
    ctx.ground = [&](vec2 p) { return set.land.height(set.land.from(p)); };
    ctx.onScreen = [](vec3, float) { return true; };
    ctx.seen = [](vec2) { return true; };
    s.c = &ctx;
    s.people->begin(ctx);
    s.beasts->begin(ctx);
    s.play(s.now);
    s.weather();
    s.fx.update(dt, ctx.ground);
    s.fx.draw(out.particles);
    s.c = nullptr;
}

}  // namespace game
