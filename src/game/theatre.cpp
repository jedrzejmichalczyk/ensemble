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
    constexpr const char* names[] = {"cave", "morning", "leaving", "winter", "strangers", "hunt", "hands", "goodland", "coldhearth", "north", "dark", "sun"};
    return names[static_cast<size_t>(t)];
}
const Words& wordsOf(Tableau t, int north) {
    static constexpr Words words[] = {
        {"", "", ""},
        {"A land without a name", "Six people come over the last hill, and nobody has ever lit a fire here.", "Europe, some 45,000 years ago. The first of us to reach the north were perhaps a few hundred, all told."},
        {"They leave", "What can be carried, they carry. What cannot be carried stays, and so do the graves.", "People walked into the north, died out there, and others walked in after them."},
        {"The long night", "Now it is only the fire, and whoever keeps it.", "At Ranis in Germany our kind camped in a cold like that of Siberia today."},
        {"Strangers", "They stand on the ridge and do not come closer. They have seen our smoke.", "In so wide and empty a land people hardly ever met somebody they did not know."},
        {"The hill has fallen", "It took all of us. This winter nobody will be hungry.", "Near Krak\u00f3w the tip of a spear broke off in a mammoth's rib 25,000 years ago. It is still there."},
        {"We were here", "What your people know will outlive them.", "The oldest hand on a wall that we know of, on an island of Indonesia, is at least 67,800 years old."},
        {"The good land", "Grass to the edge of the sky. Somebody laughs, and then all of them do.", "Every one of us descends from people who went on walking."},
        {"The fire has gone cold", "Nobody is left to say who they were.", "The people of Ranis have no descendants today. We know them from splinters of bone in a cave."},
        {"", "", ""},
        {"A day without a sun", "It gets a little less dark in the south. Then that goes too.", "On the river Yana, at 71 degrees north, people lived through winters like this one 32,000 years ago."},
        {"The sun is back", "Everybody has come out. Nobody says anything until it is all the way up.", "In Igloolik they still put out the lamps on the day it returns, and light them again from one flame."}};
    static constexpr Words lands[] = {      // on the way to each of them
        {"", "", ""},
        {"The thin woods", "Half of the trees are behind us. The other half stand far apart.", "At Sungir, near Vladimir, people were buried in clothes sewn with thousands of ivory beads 34,000 years ago."},
        {"The last trees", "The children count them. By the evening they have stopped.", "By the river Usa, on the Arctic Circle, somebody cut a mammoth's tusk with a stone nearly 40,000 years ago."},
        {"The bare land", "Nothing stands here that is higher than we are, except what we came to hunt.", "They kept their fires with bones where there was no wood."},
        {"The end of the land", "The herds stop here, and so do we. Beyond it is only water, and it tastes of tears.", "On Zhokhov, today an island at 76 degrees, people lived some 9,000 years ago. They had sledge dogs."}};
    return t == Tableau::North ? lands[std::clamp(north, 1, 4)] : words[static_cast<size_t>(t)];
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
    uint32_t looks = 0;                 // changes the person, not the part they play: man or woman, young or old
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
    int north = 1;
    vec3 rock{0, 0, 1};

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
    void walker(const Who& who, vec2 from, vec2 way, float speed, Act act) {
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
    // Grass as far as single blades can be told apart, in the colour the land has there.
    void sward(float from, float to, float wide, float thick, float size = 1, float dry = 0.25f) {
        const vec3 own = glm::pow(vec3(set.sky.grass), vec3(1 / 1.55f));
        uint32_t h = 9000;
        for (float y = from; y < to; y += 0.30f * std::max(y / 7, 0.8f) / thick) {
            const float half = wide * (0.35f + 0.65f * y / to), step = 0.30f * std::max(y / 7, 0.8f) / thick;
            for (float x = -half; x < half; x += step, h += 7) {
                const vec2 p(x + (hash01(h) - 0.5f) * step * 1.7f, y + (hash01(h + 1) - 0.5f) * step * 1.7f);
                const float patch = 0.5f + 0.25f * std::sin(p.x * 0.9f + p.y * 0.55f) + 0.25f * std::sin(p.x * 0.37f - p.y * 1.15f + 2);
                const bool straw = hash01(h + 2) < dry * (0.4f + 1.2f * patch);
                prop(y > 8.5f ? M::GrassFar : straw ? M::GrassB : M::GrassA, p, hash01(h + 3) * kTau, size * (0.75f + 0.7f * hash01(h + 4)) * (0.8f + 0.5f * patch), 1,
                     vec4(own * (0.78f + 0.42f * patch) * (straw ? vec3(1.22f, 1.06f, 0.80f) : vec3(1)), 1));
            }
        }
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
    // what they have on: hides before anybody could sew, then whatever the weather asks for
    constexpr int worn[] = {1, 1, 3, 3, 1, 1, 1, 0, 3, 3, 3, 3};
    static_assert(std::size(worn) == static_cast<size_t>(Tableau::Count));
    view.wardrobe = worn[static_cast<size_t>(t)];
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
            set.from = {-0.20f, -0.22f}, set.to = {0.26f, 0.22f}, set.over = 46;
            set.light = {-0.55f, 0.17f, -1}, set.sun = vec3(1.9f, 0.78f, 0.52f), set.ambient = {0.155f, 0.215f, 0.345f}, set.night = 0.62f;
            set.air = {0.150f, 0.185f, 0.290f}, set.haze = 0.00085f, set.halo = 0.0f, set.mist = 0.05f, set.mistAt = 1.0f;
            s.zenith = a({0.022f, 0.045f, 0.125f}, 0), s.middle = a({0.235f, 0.165f, 0.265f}, 0), s.horizon = a({0.115f, 0.165f, 0.280f}, 0.17f);
            s.glow = a({0.10f, 0.11f, 0.13f}, 60), s.cloud = a({0.98f, 0.93f, 0.80f}, 0.34f);
            s.night = {0.55f, 0, 0.8f, 0.10f}, s.land = {120, 0.8f, 0.62f, 0.2f}, s.grass = a({0.20f, 0.17f, 0.105f}, 0.2f);
            set.disc = {0.225f, 0.165f, 1}, set.discWide = 2.2f;
            set.wind = {0.10f, 0.5f}, set.embers = 1, set.flakes = 0.12f;
            break;
        case Tableau::Morning:
            // From the last hill into a valley nobody has walked in: rose above, gold ahead, blue still lying in the hollows.
            l.seed = 23, l.floor = 9.0f, l.drop = 8.2f, l.dropFrom = 9.5f, l.dropTo = 52, l.roll = 0.7f;
            l.range = 330, l.deep = 460, l.high = 150, l.broad = 300, l.pass = 0.20f, l.passWide = 0.20f, l.passLow = 0.75f;
            l.horns = {{-250, 900, 210, 300}, {-60, 1150, 160, 260}};
            l.river = 11, l.riverAt = 6, l.riverRun = 0.16f;
            set.high = 2.35f, set.open = 35, set.tilt = -2.2f;
            set.from = {-0.5f, -0.6f}, set.to = {0.5f, 0.5f}, set.over = 16;
            set.light = {0.21f, 0.115f, 1}, set.sun = vec3(1.75f, 0.92f, 0.44f), set.ambient = {0.120f, 0.125f, 0.205f}, set.night = 0;
            set.air = {0.225f, 0.155f, 0.165f}, set.haze = 0.0019f, set.halo = 0.42f, set.mist = 0.10f, set.mistAt = 1.5f;
            s.zenith = a({0.055f, 0.090f, 0.200f}, 0), s.middle = a({0.300f, 0.185f, 0.225f}, 0), s.horizon = a({0.560f, 0.310f, 0.180f}, 0.16f);
            s.glow = a({0.50f, 0.27f, 0.11f}, 26), s.cloud = a({0.78f, 0.38f, 0.27f}, 0.62f);
            s.night = {0, 0, 0.9f, 0.10f}, s.land = {84, 0.9f, 0.05f, 0.25f}, s.grass = a({0.20f, 0.185f, 0.085f}, 0.3f);
            set.disc = {0.21f, 0.105f, 1}, set.discWide = 2.1f;
            set.wind = {0.5f, 0.1f};
            break;
        case Tableau::Leaving:
            // Steel and white. All the colour there is, they wear.
            l.seed = 31, l.floor = 1.4f, l.roll = 1.3f;
            l.range = 210, l.deep = 330, l.high = 175, l.broad = 230, l.pass = 0.22f, l.passWide = 0.10f, l.passLow = 0.80f;
            l.horns = {{-190, 640, 190, 230}, {420, 760, 210, 260}};
            l.trodden = {{{-14, 9.0f}, {16, 10.5f}, 1.6f}};
            set.high = 1.30f, set.open = 33, set.tilt = 0.8f;
            set.from = {-1.1f, 0}, set.to = {1.1f, 0.3f}, set.over = 18;
            set.light = {0.32f, 0.26f, 1}, set.sun = vec3(0.85f, 0.82f, 0.76f), set.ambient = {0.200f, 0.245f, 0.325f};
            set.air = {0.255f, 0.305f, 0.370f}, set.haze = 0.0032f, set.halo = 0.35f, set.mist = 0.030f, set.mistAt = 1.6f;
            set.low = {0.86f, 0.98f, 1.12f, 0.55f}, set.high_ = {1.0f, 1.0f, 1.0f, 0.2f};
            s.zenith = a({0.110f, 0.150f, 0.215f}, 0), s.middle = a({0.215f, 0.265f, 0.335f}, 0), s.horizon = a({0.345f, 0.390f, 0.440f}, 0.20f);
            s.glow = a({0.24f, 0.24f, 0.21f}, 18), s.cloud = a({0.50f, 0.52f, 0.55f}, 0.85f);
            s.night = {0, 0, 0.7f, 0.85f}, s.land = {20, 0.55f, 0.92f, 0}, s.grass = a({0.17f, 0.15f, 0.10f}, 0);
            set.disc = {0.32f, 0.26f, 1}, set.discWide = 1.6f;
            set.wind = {-1.6f, -0.1f}, set.flakes = 1.6f, set.snowOnThings = 0.55f;
            break;
        case Tableau::Winter:
            // Black, green, and three small doors of light.
            l.seed = 47, l.floor = 1.6f, l.roll = 0.8f;
            l.range = 260, l.deep = 380, l.high = 62, l.broad = 230;
            l.horns = {{260, 860, 128, 260}, {-330, 900, 100, 260}};
            l.trodden = {{{-1.6f, 10}, {2.4f, 10.5f}, 2.2f}, {{0.3f, 3}, {0.4f, 10}, 0.9f}};
            set.high = 1.35f, set.open = 37, set.tilt = 5.6f;
            set.from = {0.5f, -0.7f}, set.to = {-0.4f, 0.4f}, set.over = 17;
            set.light = {-0.8f, 0.55f, -0.35f}, set.sun = vec3(0.20f, 0.27f, 0.40f), set.ambient = {0.050f, 0.095f, 0.125f}, set.night = 1;
            set.air = {0.030f, 0.065f, 0.085f}, set.haze = 0.0014f, set.halo = 0, set.mist = 0.02f, set.mistAt = 0.5f;
            s.zenith = a({0.006f, 0.014f, 0.040f}, 0), s.middle = a({0.012f, 0.036f, 0.062f}, 0), s.horizon = a({0.030f, 0.085f, 0.095f}, 0.22f);
            s.glow = a({0, 0, 0}, 50), s.cloud = a({0, 0, 0}, 0);
            s.night = {1.0f, 0.95f, 0, 0.18f}, s.land = {-20, 0.8f, 0.97f, 0}, s.grass = a({0.12f, 0.11f, 0.08f}, 0);
            set.wind = {0.25f, 0}, set.flakes = 0.25f, set.snowOnThings = 1;
            break;
        case Tableau::Strangers:
            // Red and black, and nothing between.
            l.seed = 5, l.floor = 1.2f, l.drop = -3.0f, l.dropFrom = 11, l.dropTo = 20, l.roll = 0.25f;
            l.range = 2000, l.deep = 200, l.high = 0;
            set.high = 1.15f, set.open = 30, set.tilt = 4.6f;
            set.from = {-0.6f, -0.3f}, set.to = {0.5f, 0.3f}, set.over = 16;
            set.light = {0.10f, 0.20f, 1}, set.sun = vec3(0.95f, 0.20f, 0.05f), set.ambient = {0.050f, 0.018f, 0.024f}, set.night = 0.35f;
            set.air = {0.130f, 0.018f, 0.010f}, set.haze = 0.0030f, set.halo = 0.22f, set.mist = 0.03f, set.mistAt = 1.2f;
            set.low = {1.10f, 0.92f, 0.96f, 0.5f}, set.high_ = {1.08f, 0.98f, 0.88f, 0.4f};
            s.zenith = a({0.026f, 0.005f, 0.012f}, 0), s.middle = a({0.235f, 0.020f, 0.012f}, 0), s.horizon = a({0.640f, 0.110f, 0.022f}, 0.30f);
            s.glow = a({0.40f, 0.090f, 0.014f}, 14), s.cloud = a({0.44f, 0.060f, 0.022f}, 0.72f);
            s.night = {0, 0, 1.0f, 0.22f}, s.land = {500, 0, 0, 0.5f}, s.grass = a({0.085f, 0.050f, 0.030f}, 0);
            set.disc = {0.10f, 0.170f, 1}, set.discWide = 6.4f;
            set.wind = {0.9f, 0}, set.dust = 0.6f;
            break;
        case Tableau::Hunt:
            // Gold dust, everything against the light.
            l.seed = 61, l.floor = 1.0f, l.roll = 0.5f;
            l.range = 420, l.deep = 420, l.high = 120, l.broad = 300;
            l.trodden = {{{-5, 11}, {6, 12}, 7}};
            set.high = 1.1f, set.open = 31, set.tilt = 3.6f;
            set.from = {-0.9f, -0.3f}, set.to = {0.8f, 0.5f}, set.over = 14;
            set.light = {-0.080f, 0.225f, 1}, set.sun = vec3(1.75f, 0.92f, 0.34f), set.ambient = {0.080f, 0.052f, 0.040f};
            set.air = {0.330f, 0.170f, 0.062f}, set.haze = 0.0052f, set.halo = 0.42f, set.mist = 0.075f, set.mistAt = 1.6f;
            set.low = {1.06f, 0.96f, 0.90f, 0.5f}, set.high_ = {1.08f, 1.0f, 0.86f, 0.5f};
            s.zenith = a({0.150f, 0.088f, 0.050f}, 0), s.middle = a({0.360f, 0.190f, 0.075f}, 0), s.horizon = a({0.620f, 0.350f, 0.135f}, 0.30f);
            s.glow = a({0.50f, 0.27f, 0.09f}, 12), s.cloud = a({0.66f, 0.38f, 0.17f}, 0.40f);
            s.night = {0, 0, 0.8f, 0.55f}, s.land = {200, 0.2f, 0, 0.3f}, s.grass = a({0.23f, 0.165f, 0.070f}, 0);
            set.disc = {-0.080f, 0.225f, 1}, set.discWide = 5.4f;
            set.wind = {0.7f, 0}, set.dust = 1;
            break;
        case Tableau::Hands:
            // Deep in the rock, by one torch. Outside it is only night.
            l.seed = 11, l.floor = 3.6f, l.drop = 2.9f, l.dropFrom = 10.5f, l.dropTo = 34;
            l.cave = {-1.45f, 4.3f, 3.9f, 9.0f};
            l.range = 380, l.deep = 420, l.high = 80, l.broad = 260, l.dusk = 900;
            set.high = 1.20f, set.open = 34, set.tilt = 3.4f, set.turn = -19;
            set.from = {-0.75f, 0.2f}, set.to = {-1.15f, 0.9f}, set.over = 15;
            set.light = {-0.55f, 0.5f, -1}, set.sun = vec3(0.10f, 0.13f, 0.20f), set.ambient = {0.028f, 0.040f, 0.070f}, set.night = 1;
            set.air = {0.02f, 0.03f, 0.05f}, set.haze = 0.0008f, set.halo = 0, set.mist = 0;
            set.low = {1.02f, 0.97f, 0.98f, 0.5f}, set.high_ = {1.06f, 1.0f, 0.88f, 0.4f};
            s.zenith = a({0.008f, 0.014f, 0.035f}, 0), s.middle = a({0.012f, 0.022f, 0.048f}, 0), s.horizon = a({0.02f, 0.035f, 0.065f}, 0.2f);
            s.glow = a({0, 0, 0}, 50), s.cloud = a({0, 0, 0}, 0);
            s.night = {1, 0, 0, 0}, s.land = {100, 0.5f, 0, 1.0f}, s.grass = a({0.1f, 0.09f, 0.06f}, 0);       // autumn stands for the many hands, see stage.frag
            set.embers = 1;
            break;
        case Tableau::GoodLand:
            // What they had almost stopped believing in: green.
            l.seed = 77, l.floor = 6.5f, l.drop = 5.6f, l.dropFrom = 11, l.dropTo = 60, l.roll = 0.9f;
            l.range = 360, l.deep = 480, l.high = 120, l.broad = 330, l.pass = -0.02f, l.passWide = 0.16f, l.passLow = 0.7f;
            l.horns = {{330, 980, 235, 330}, {-420, 900, 190, 290}};
            l.lake = {16, 130, 58, 44}, l.river = 6, l.riverAt = 6, l.riverRun = 0.05f;
            set.high = 1.55f, set.open = 36, set.tilt = 0.6f;
            set.from = {0.6f, -0.7f}, set.to = {-0.5f, 0.5f}, set.over = 18;
            set.light = {-0.62f, 0.52f, 0.50f}, set.sun = vec3(1.75f, 1.38f, 0.86f), set.ambient = {0.185f, 0.255f, 0.365f};
            set.air = {0.230f, 0.335f, 0.460f}, set.haze = 0.00085f, set.halo = 0.35f, set.mist = 0.035f, set.mistAt = 0.8f;
            set.low = {0.94f, 1.0f, 1.05f, 0.5f}, set.high_ = {1.05f, 1.01f, 0.92f, 0.4f};
            s.zenith = a({0.040f, 0.120f, 0.330f}, 0), s.middle = a({0.140f, 0.285f, 0.480f}, 0), s.horizon = a({0.470f, 0.530f, 0.500f}, 0.24f);
            s.glow = a({0.40f, 0.33f, 0.19f}, 20), s.cloud = a({0.95f, 0.88f, 0.76f}, 0.58f);
            s.night = {0, 0, 0.1f, 0.06f}, s.land = {112, 1.0f, 0, 0}, s.grass = a({0.200f, 0.215f, 0.072f}, 0.35f);
            set.disc = {-0.62f, 0.62f, 0.5f}, set.discWide = 0;
            set.wind = {0.6f, 0};
            break;
        case Tableau::ColdHearth:
            // Blue ash. The snow comes in where the hides were.
            l.seed = 83, l.floor = 1.3f, l.roll = 0.7f;
            l.range = 300, l.deep = 380, l.high = 110, l.broad = 270;
            l.trodden = {{{-0.5f, 7}, {0.8f, 9}, 1.3f}};
            set.high = 1.05f, set.open = 31, set.tilt = 1.6f;
            set.from = {-0.3f, 0.6f}, set.to = {0.3f, -0.8f}, set.over = 20;     // it draws back
            set.light = {-0.5f, 0.45f, 0.8f}, set.sun = vec3(0.42f, 0.50f, 0.64f), set.ambient = {0.155f, 0.200f, 0.285f}, set.night = 0.35f;
            set.air = {0.205f, 0.255f, 0.345f}, set.haze = 0.0060f, set.halo = 0.1f, set.mist = 0.11f, set.mistAt = 2.0f;
            set.low = {0.86f, 0.96f, 1.14f, 0.35f}, set.high_ = {0.96f, 1.0f, 1.04f, 0.1f};
            s.zenith = a({0.080f, 0.110f, 0.170f}, 0), s.middle = a({0.150f, 0.195f, 0.275f}, 0), s.horizon = a({0.250f, 0.305f, 0.395f}, 0.25f);
            s.glow = a({0.03f, 0.035f, 0.04f}, 10), s.cloud = a({0.30f, 0.35f, 0.44f}, 0.85f);
            s.night = {0, 0, 0.8f, 0.95f}, s.land = {10, 0.5f, 0.95f, 0}, s.grass = a({0.12f, 0.11f, 0.09f}, 0);
            set.wind = {-1.2f, -0.15f}, set.flakes = 1.5f, set.snowOnThings = 1;
            break;
        case Tableau::North: {
            // Away from whoever looks, into a land that has less in it every time.
            const auto k = static_cast<float>(std::clamp(north, 1, 4) - 1) / 3;
            const bool sea = north >= 4;
            l.seed = 90 + static_cast<uint32_t>(north) * 7, l.floor = sea ? 4.2f : 2.6f, l.roll = 1.25f - 0.75f * k;
            l.drop = sea ? 4.6f : 1.9f, l.dropFrom = sea ? 21.0f : 15.0f, l.dropTo = sea ? 66.0f : 48.0f;
            l.range = 330 + 260 * k, l.deep = 420, l.high = 150 - 125 * k, l.broad = 290;
            if (north == 1) l.horns = {{-260, 860, 150, 260}, {330, 980, 170, 300}}, l.river = 5, l.riverAt = 7, l.riverRun = 0.10f;
            if (north == 2) l.horns = {{300, 900, 105, 280}}, l.river = 9, l.riverAt = -8, l.riverRun = -0.05f;
            if (north == 3) l.lake = {-34, 150, 44, 26};
            if (sea) l.high = 0, l.roll = 0.10f, l.lake = {0, 230, 4000, 160};
            l.trodden = {{{0.6f, 4}, {-0.5f, 18}, 1.1f}, {{-0.5f, 18}, {0.8f, 40}, 1.4f}};
            set.high = 1.75f, set.open = 36, set.tilt = sea ? -0.6f : 0.4f;
            set.from = {-0.8f, -0.5f}, set.to = {0.7f, 0.5f}, set.over = 18;
            set.light = {0.42f - 0.62f * k, 0.30f - 0.19f * k, 1}, set.sun = glm::mix(vec3(1.35f, 1.06f, 0.72f), vec3(1.65f, 0.80f, 0.36f), k), set.ambient = glm::mix(vec3(0.175f, 0.215f, 0.275f), vec3(0.150f, 0.150f, 0.235f), k);
            set.air = glm::mix(vec3(0.270f, 0.315f, 0.350f), vec3(0.290f, 0.215f, 0.235f), k), set.haze = 0.0024f - 0.0011f * k, set.halo = 0.35f, set.mist = 0.05f, set.mistAt = 1.4f;
            s.zenith = glm::mix(a({0.060f, 0.120f, 0.235f}, 0), a({0.070f, 0.090f, 0.205f}, 0), k), s.middle = glm::mix(a({0.180f, 0.265f, 0.370f}, 0), a({0.330f, 0.225f, 0.265f}, 0), k);
            s.horizon = glm::mix(a({0.450f, 0.465f, 0.430f}, 0.20f), a({0.660f, 0.365f, 0.195f}, 0.18f), k), s.glow = a(glm::mix(vec3(0.34f, 0.29f, 0.19f), vec3(0.52f, 0.28f, 0.11f), k), 22);
            s.cloud = a(glm::mix(vec3(0.76f, 0.74f, 0.70f), vec3(0.80f, 0.42f, 0.30f), k), 0.72f - 0.28f * k);
            s.night = {0, 0, 0.8f, 0.30f}, s.land = {60 - 45 * k, 0.75f * (1 - k), sea ? 0.30f : 0.16f + 0.26f * k, 0.35f}, s.grass = a(glm::mix(vec3(0.185f, 0.175f, 0.085f), vec3(0.190f, 0.150f, 0.090f), k), 0.35f);
            set.disc = set.light, set.discWide = north >= 3 ? 2.4f : 0;       // it goes round lower and lower, and in the end it does not set
            set.wind = {0.8f, 0.3f}, set.snowOnThings = 0.15f * k;
            break;
        }
        case Tableau::Dark:
            // Noon. A line of rose where the sun ought to be, and the lamps.
            l.seed = 131, l.floor = 1.1f, l.roll = 0.35f;
            l.range = 520, l.deep = 420, l.high = 34, l.broad = 260;
            l.trodden = {{{-3.2f, 9.5f}, {2.6f, 9.0f}, 1.1f}, {{0.2f, 3}, {-0.4f, 9}, 0.8f}};
            set.high = 1.30f, set.open = 36, set.tilt = 4.4f;
            set.from = {0.5f, -0.6f}, set.to = {-0.4f, 0.4f}, set.over = 17;
            set.light = {-0.55f, 0.30f, 1}, set.sun = vec3(0.24f, 0.24f, 0.36f), set.ambient = {0.070f, 0.090f, 0.155f}, set.night = 1;
            set.air = {0.085f, 0.080f, 0.135f}, set.haze = 0.0016f, set.halo = 0.10f, set.mist = 0.03f, set.mistAt = 0.6f;
            s.zenith = a({0.007f, 0.014f, 0.046f}, 0), s.middle = a({0.045f, 0.050f, 0.125f}, 0), s.horizon = a({0.290f, 0.125f, 0.150f}, 0.13f);
            s.glow = a({0.36f, 0.13f, 0.09f}, 9), s.cloud = a({0.20f, 0.09f, 0.13f}, 0.30f);
            s.night = {0.75f, 0.30f, 0.9f, 0.35f}, s.land = {-20, 0, 0.99f, 0}, s.grass = a({0.12f, 0.11f, 0.08f}, 0);
            set.disc = {-0.35f, -0.06f, 1}, set.discWide = 0;
            set.wind = {0.7f, 0.1f}, set.flakes = 0.35f, set.snowOnThings = 1;
            break;
        case Tableau::Sun:
            // The first gold in half a year, on ice, on fur, on faces.
            l.seed = 151, l.floor = 2.1f, l.roll = 0.45f, l.drop = 1.7f, l.dropFrom = 11, l.dropTo = 30;
            l.range = 2000, l.deep = 200, l.high = 0;
            l.horns = {{-420, 1500, 60, 240}, {520, 1700, 74, 300}};
            l.trodden = {{{-3.5f, 8.5f}, {3.6f, 9.0f}, 1.6f}, {{0.2f, 2}, {0.2f, 8}, 1.0f}};
            set.high = 1.40f, set.open = 34, set.tilt = 2.6f;
            set.from = {-0.6f, -0.7f}, set.to = {0.5f, 0.4f}, set.over = 20;
            set.light = {0.03f, 0.065f, 1}, set.sun = vec3(2.10f, 1.02f, 0.42f), set.ambient = {0.175f, 0.170f, 0.290f}, set.night = 0;
            set.air = {0.360f, 0.225f, 0.235f}, set.haze = 0.0015f, set.halo = 0.55f, set.mist = 0.07f, set.mistAt = 0.9f;
            set.low = {0.94f, 0.97f, 1.10f, 0.5f}, set.high_ = {1.08f, 1.0f, 0.88f, 0.45f};
            s.zenith = a({0.060f, 0.095f, 0.235f}, 0), s.middle = a({0.350f, 0.215f, 0.290f}, 0), s.horizon = a({0.820f, 0.430f, 0.200f}, 0.17f);
            s.glow = a({0.62f, 0.33f, 0.12f}, 20), s.cloud = a({0.92f, 0.44f, 0.30f}, 0.46f);
            s.night = {0, 0, 1.0f, 0.55f}, s.land = {-20, 0, 0.99f, 0}, s.grass = a({0.14f, 0.12f, 0.09f}, 0);
            set.disc = {0.03f, 0.050f, 1}, set.discWide = 3.2f;
            set.wind = {0.6f, 0}, set.flakes = 0.15f, set.snowOnThings = 0.8f;
            break;
        case Tableau::Count: break;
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
            person({.id = 3, .looks = 9}, hearth + vec2(-0.62f, 0.95f), {0.6f, -0.8f}, Act::Tell);
            person({.id = 4, .child = true}, hearth + vec2(0.62f, 0.85f), {-0.6f, -0.8f}, Act::Sit);
            person({.id = 5, .looks = 6}, hearth + vec2(1.12f, 0.30f), {-1, -0.2f}, Act::Sit);
            person({.id = 1, .hunter = true}, {3.15f, 10.3f}, {-0.25f, 1}, Act::Gaze);
            person({.id = 6, .looks = 2}, {-1.52f, 8.15f}, {-0.36f, 1}, Act::Paint);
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
        case Tableau::Morning: {
            person({.id = 11, .hunter = true}, {-1.55f, 7.6f}, {0.15f, 1}, Act::Gaze);
            person({.id = 12, .looks = 2}, {-0.55f, 8.2f}, {0.25f, 1}, Act::Stand);
            person({.id = 13, .child = true}, {-0.20f, 7.7f}, {0.35f, 1}, Act::Stand);
            person({.id = 14, .looks = 4}, {0.75f, 8.0f}, {0.3f, 1}, Act::Point);
            person({.id = 15, .looks = 9}, {1.75f, 8.4f}, {-0.05f, 1}, Act::Stand);
            person({.id = 16, .hunter = true, .looks = 5}, {-3.1f, 8.6f}, {0.35f, 1}, Act::Gaze);
            prop(M::BoulderA, {-3.9f, 8.0f}, 0.5f, 1.2f), prop(M::BlockA, {3.6f, 7.4f}, 1.8f, 0.8f), prop(M::Pelts, {1.2f, 7.4f}, 0.8f, 1.2f, 1, {1, 1, 1, 1}, -0.10f);
            sward(2.8f, 13, 10, 1.0f, 1.1f, 0.5f);
            for (int i = 0; i < 26; ++i) {
                const auto h = static_cast<uint32_t>(i) * 71 + 5;
                const vec2 p((hash01(h) - 0.5f) * 10, 3.2f + 5.5f * hash01(h + 1));
                prop(i % 3 ? M::Tussock : M::Heath, p, hash01(h + 2) * kTau, 0.7f + 0.6f * hash01(h + 3), 1, {0.75f, 0.42f, 0.24f, 1});
            }
            for (int i = 0; i < 46; ++i) {
                const auto h = static_cast<uint32_t>(i) * 31 + 900;
                const float far = 26 + 70 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.3f;
                if (std::abs(x - 12 - far * 0.1f) > 9 && (far > 44 || std::abs(x) > far * 0.22f)) pine({x, far}, 1.0f + 0.7f * hash01(h + 2), h);
            }
            herd(100, {8, 62}, glm::normalize(vec2(-1, 0.10f)), 0.40f, 11, 5.0f, 1.4f);
            for (int i = 0; i < 9; ++i) beast(140 + static_cast<uint32_t>(i), Type::Deer, vec2(-9 + static_cast<float>(i) * 1.3f + age * 0.5f, 37 + 3 * hash01(static_cast<uint32_t>(i) + 70)), {1, 0.1f}, true, 1.5f);
            break;
        }
        case Tableau::Leaving: {
            const vec2 way = glm::normalize(vec2(1, 0.055f));
            const vec2 first(3.4f, 9.3f);
            struct Goer { float behind, off; Who who; };
            const Goer goers[] = {{0, 0, {.id = 21, .hunter = true}}, {1.55f, 0.15f, {.id = 22, .torch = true, .looks = 2}}, {2.35f, -0.35f, {.id = 23, .child = true}}, {3.3f, 0.1f, {.id = 24, .looks = 4}},
                                  {4.7f, -0.1f, {.id = 25, .hunter = true, .looks = 3}}, {6.0f, 0.2f, {.id = 26, .torch = true, .looks = 6}}, {6.9f, -0.3f, {.id = 27, .looks = 1}}, {8.6f, 0.1f, {.id = 28, .hunter = true, .looks = 7}}};
            for (const Goer& g : goers) walker(g.who, first - way * g.behind + vec2(0, g.off), way, 0.34f, Act::March);
            for (const float behind : {1.55f, 6.0f}) glow(first + way * (age * 0.34f - behind) + vec2(0.3f, -0.55f), 1.0f, 4.2f, {0.55f, 0.24f, 0.075f}, static_cast<uint32_t>(behind));     // the fire goes with them
            // the graves stay
            prop(M::Cairn, {-2.55f, 6.3f}, rad(-135 + 160), 1.25f), prop(M::Mound, {-1.9f, 7.0f}, 0.6f, 1.1f);
            prop(M::Cairn, {-3.6f, 7.4f}, rad(-135 + 200), 1.0f);
            c->out.add(M::BareTreeA, instance(place(at({4.6f, 13.5f}), 0.7f, 1.0f), {1, 1, 1, 1}, {1, 0, 1e6f, 1}));
            for (int i = 0; i < 34; ++i) {
                const auto h = static_cast<uint32_t>(i) * 31 + 300;
                const float far = 24 + 60 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.4f;
                pine({x, far}, 1.0f + 0.7f * hash01(h + 2), h);
            }
            break;
        }
        case Tableau::Winter: {
            const std::tuple<vec2, float, float> homes[] = {{{-3.3f, 11.2f}, 1.15f, 0.50f}, {{0.7f, 14.6f}, 1.10f, -0.05f}, {{4.3f, 12.0f}, 1.10f, -0.55f}};
            uint32_t n = 1;
            for (const auto& [p, size, turn] : homes) {
                prop(n == 2 ? M::BoneHouse : M::Hut, p, yaw({turn, -1}) - kPi / 4, size);
                const vec2 door = p + glm::normalize(vec2(turn, -1)) * (n == 2 ? 1.75f : 1.25f) * size;
                glow(p, 0.6f, 2.6f * size, {1.8f, 0.72f, 0.18f}, n);              // it shines on the skins from within ...
                glow(door, 0.35f, 2.6f, {0.42f, 0.17f, 0.045f}, n++);             // ... and a little falls out on the snow
            }
            const vec2 hearth(0.35f, 9.3f);
            fire(hearth, 0.7f);
            glow(hearth, 0.7f, 6.0f, {0.50f, 0.21f, 0.065f}, 7);
            person({.id = 31, .looks = 4}, hearth + vec2(-0.95f, 0.20f), {1, -0.1f}, Act::Sit);
            person({.id = 32, .hunter = true}, {1.75f, 9.0f}, {0.8f, 0.6f}, Act::Gaze);
            prop(M::LogBundle, hearth + vec2(0.9f, 0.7f), 0.6f, 1.0f, 1, {1, 1, 1, 1}, -0.08f);
            for (int i = 0; i < 5; ++i) beast(150 + static_cast<uint32_t>(i), Type::Wolf, {8.5f + 1.5f * static_cast<float>(i), 21 + 2.5f * hash01(static_cast<uint32_t>(i) + 3)}, {-1, -0.4f}, false, 1.5f);
            for (int i = 0; i < 40; ++i) {
                const auto h = static_cast<uint32_t>(i) * 37 + 500;
                const float far = 19 + 50 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.5f;
                if (std::abs(x) > 5 || far > 34) pine({x, far}, 1.2f + 0.8f * hash01(h + 2), h);
            }
            pine({-6.3f, 13.5f}, 1.9f, 77), pine({-7.6f, 15}, 2.2f, 78), pine({7.8f, 14.0f}, 2.0f, 79);
            break;
        }
        case Tableau::Strangers: {
            // They come up over the ridge one by one while one looks.
            for (int i = 0; i < 17; ++i) {
                const auto h = static_cast<uint32_t>(i) * 13 + 3;
                const float x = (static_cast<float>(i) - 8) * 0.80f + (hash01(h) - 0.5f) * 0.45f, late = 0.6f + std::abs(static_cast<float>(i) - 8) * 0.42f + hash01(h + 1) * 0.8f;
                const float come = std::clamp((age - late) / 2.6f, 0.0f, 1.0f);
                const vec2 p(x, 20.6f + hash01(h + 2) * 0.6f + (1 - come) * 4.5f);
                person({.id = 200 + static_cast<uint32_t>(i), .hunter = i % 5 != 3, .tribe = 2, .torch = i % 5 == 3, .looks = static_cast<uint32_t>(i)}, p, {0, -1}, come < 1 ? Act::Walk : age > 9.0f + hash01(h + 3) ? Act::Raise : Act::Gaze, come * 4.5f, -(1 - come) * 2.6f);
            }
            // ... and the few who stand below
            person({.id = 41, .hunter = true}, {-1.85f, 6.6f}, {0.2f, 1}, Act::Gaze);
            person({.id = 42, .looks = 2}, {2.05f, 7.2f}, {-0.15f, 1}, Act::Stand);
            person({.id = 43, .child = true}, {2.55f, 6.9f}, {-0.2f, 1}, Act::Stand);
            glow({0.2f, 5.2f}, 0.5f, 5.5f, {0.95f, 0.34f, 0.08f}, 4);         // our own fire, just out of the picture, and the smoke that they have seen
            if (c->dt > 0)
                for (int n = static_cast<int>(11 * c->dt + Effects::random()); n > 0; --n)
                    fx.spawn({.look = {at({0.05f, 7.4f}) + vec3(Effects::random(-0.05f, 0.05f), -0.35f, 0), 0.07f, {0.050f, 0.014f, 0.012f, 0.30f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                              .velocity = vec3(Effects::random(-0.04f, 0.04f) - 0.10f, Effects::random(0.52f, 0.62f), 0), .drag = 0.02f, .life = Effects::random(6.0f, 9.0f), .grow = 0.055f, .spin = Effects::random(-0.3f, 0.3f)});
            c->out.add(M::BareTreeB, instance(place(at({-5.4f, 13}), 2.2f, 0.95f), {1, 1, 1, 1}, {1, 0, 1e6f, 1}));
            for (int i = 0; i < 30; ++i) {
                const auto h = static_cast<uint32_t>(i) * 71 + 45;
                prop(M::Tussock, {(hash01(h) - 0.5f) * 12, 4 + 9 * hash01(h + 1)}, hash01(h + 2) * kTau, 0.8f + 0.7f * hash01(h + 3), 1, {0.6f, 0.4f, 0.3f, 1});
            }
            break;
        }
        case Tableau::Hunt: {
            const vec2 at_(0.35f, 13.2f);
            beast(300, Type::Mammoth, at_, {-0.90f, -0.45f}, false, 1.75f, Task::Menace);
            struct Spear_ { vec2 p; vec2 face; Act act; uint32_t looks; };
            const Spear_ band[] = {{{-3.0f, 11.0f}, {0.9f, 0.6f}, Act::Brace, 0}, {{-2.0f, 9.0f}, {0.5f, 0.9f}, Act::Throw, 2}, {{1.15f, 8.4f}, {-0.2f, 1}, Act::Throw, 5}, {{3.5f, 11.4f}, {-0.9f, 0.4f}, Act::Brace, 4},
                                   {{-4.4f, 13.6f}, {1, 0.0f}, Act::Raise, 6}, {{4.9f, 13.4f}, {-1, 0.05f}, Act::Throw, 7}};
            uint32_t id = 51;
            for (const Spear_& b : band) person({.id = id++, .hunter = true, .looks = b.looks}, b.p, b.face, b.act);
            person({.id = 58, .looks = 3}, {-1.2f, 11.6f}, {-0.3f, -1}, Act::Down);
            herd(310, {20, 58}, glm::normalize(vec2(1, 0.15f)), 1.5f, 7, 5.0f, 1.3f);       // the others run
            if (c->dt > 0)          // dust from under its feet
                for (int n = static_cast<int>(26 * c->dt + Effects::random()); n > 0; --n)
                    fx.spawn({.look = {at(at_ + vec2(Effects::random(-3.6f, 3.6f), Effects::random(-1.5f, 2.6f))) + vec3(0, Effects::random(0.05f, 0.4f), 0), Effects::random(0.3f, 0.7f), {0.95f, 0.60f, 0.28f, 0.20f}, Puff, Effects::random(0, 6.28f), Effects::random(), 0},
                              .velocity = fx.wind * Effects::random(0.2f, 0.9f) + vec3(0, Effects::random(0.1f, 0.4f), 0), .drag = 0.4f, .life = Effects::random(2.5f, 5.0f), .grow = 0.30f, .spin = Effects::random(-0.3f, 0.3f)});
            for (int i = 0; i < 26; ++i) {
                const auto h = static_cast<uint32_t>(i) * 71 + 845;
                prop(M::Tussock, {(hash01(h) - 0.5f) * 11, 3.6f + 5 * hash01(h + 1)}, hash01(h + 2) * kTau, 0.8f + 0.7f * hash01(h + 3), 1, {0.9f, 0.62f, 0.32f, 1});
            }
            break;
        }
        case Tableau::Hands: {
            glow({-2.6f, 5.2f}, 1.75f, 6.2f, {1.05f, 0.56f, 0.22f}, 3);
            glow({-3.6f, 6.6f}, 0.5f, 3.4f, {0.55f, 0.27f, 0.10f}, 5);
            person({.id = 61, .looks = 2}, {-2.95f, 7.10f}, {-0.45f, 1}, Act::Paint);
            person({.id = 62, .looks = 15}, {-1.70f, 7.0f}, {-0.75f, 1}, Act::Gaze);
            person({.id = 63, .child = true}, {-2.30f, 6.9f}, {-0.45f, 1}, Act::Stand);
            break;
        }
        case Tableau::GoodLand: {
            person({.id = 71, .hunter = true}, {-1.5f, 7.6f}, {0.2f, 1}, Act::Raise);
            person({.id = 72, .looks = 1}, {-0.35f, 8.3f}, {0.8f, 0.5f}, Act::Dance);
            person({.id = 73, .child = true}, {0.55f, 8.9f}, {0.4f, 1}, Act::Dance);
            person({.id = 74, .looks = 4}, {1.55f, 8.0f}, {-0.1f, 1}, Act::Stand);
            person({.id = 75, .hunter = true, .looks = 3}, {2.75f, 8.7f}, {-0.2f, 1}, Act::Raise);
            person({.id = 76, .looks = 6}, {-2.75f, 8.8f}, {0.4f, 1}, Act::Bow);
            sward(2.6f, 17, 13, 1.25f, 1.05f, 0.16f);
            for (int i = 0; i < 90; ++i) {
                const auto h = static_cast<uint32_t>(i) * 71 + 45;
                const vec2 p((hash01(h) - 0.5f) * 10, 3.0f + 7 * hash01(h + 1));
                prop(i % 8 == 3 ? M::Tussock : i % 4 == 0 ? M::FlowerWhite : i % 4 == 1 ? M::FlowerRed : M::Shrublet, p, hash01(h + 2) * kTau, (i % 2 ? 1.0f : 1.5f) * (0.9f + 0.6f * hash01(h + 3)), 1, {0.72f, 0.95f, 0.45f, 1});
            }
            for (int i = 0; i < 40; ++i) {
                const auto h = static_cast<uint32_t>(i) * 31 + 900;
                const float far = 24 + 60 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.5f;
                if (std::abs(x - 6) < 8) continue;
                pine({x, far}, 1.0f + 0.7f * hash01(h + 2), h);
            }
            herd(400, {6, 56}, glm::normalize(vec2(-1, 0.05f)), 0.35f, 8, 5.0f, 1.35f);
            for (int i = 0; i < 12; ++i) beast(420 + static_cast<uint32_t>(i), Type::Deer, vec2(4 + static_cast<float>(i) * 1.5f, 34 + 6 * hash01(static_cast<uint32_t>(i) + 170)), {-1, 0.1f}, false, 1.4f, Task::Idle, Work::Eat);
            break;
        }
        case Tableau::ColdHearth: {
            prop(M::CampStones, {0.15f, 7.8f}, 0.3f, 1.3f);
            c->out.decals.push_back({at({0.15f, 7.8f}) + vec3(0, 0.03f, 0), 0.8f, {0.02f, 0.02f, 0.02f, 0.7f}, Shadow, 0, 0, 1});
            prop(M::DomeFrame, {-3.0f, 10.8f}, yaw({0.5f, -1}), 1.2f);
            prop(M::Hut, {4.3f, 13.2f}, yaw({-0.5f, -1}) - kPi / 4, 1.15f, 0.7f);
            prop(M::Ribcage, {1.6f, 7.2f}, 1.2f, 0.9f), prop(M::Basket, {-1.1f, 7.2f}, 0.7f, 1.3f, 0.8f, {1, 1, 1, 1}, -0.05f);
            c->out.add(M::Spear, instance(glm::translate(segment(at({-0.75f, 8.5f}) - vec3(0, 0.15f, 0), at({-0.60f, 8.5f}) + vec3(0, 1.0f, 0)), vec3(0, 0.55f, 0)), {1, 1, 1, 1}, {0, 0, 1e6f, 0.9f}));
            beast(500, Type::Wolf, {1.9f, 10.6f}, {-0.85f, -0.5f}, false, 1.35f);
            beast(501, Type::Wolf, {4.4f, 16.5f}, {-1, -0.2f}, false, 1.35f), beast(502, Type::Wolf, {-0.6f, 18}, {-1, -0.4f}, false, 1.35f);
            c->out.add(M::BareTreeA, instance(place(at({-7.2f, 15.5f}), 1.7f, 1.1f), {1, 1, 1, 1}, {1, 0, 1e6f, 1}));
            for (int i = 0; i < 26; ++i) {
                const auto h = static_cast<uint32_t>(i) * 31 + 1300;
                const float far = 24 + 40 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.5f;
                pine({x, far}, 1.1f + 0.8f * hash01(h + 2), h);
            }
            break;
        }
        case Tableau::North: {
            const vec2 way = glm::normalize(vec2(-0.10f, 1));
            struct Goer { float behind, off; Who who; };
            const Goer goers[] = {{0, 0.1f, {.id = 81, .hunter = true}}, {1.5f, -0.75f, {.id = 82, .hunter = true, .looks = 3}}, {2.5f, 0.65f, {.id = 83, .torch = true, .looks = 2}}, {3.3f, -0.25f, {.id = 84, .looks = 4}},
                                  {3.9f, 0.45f, {.id = 85, .child = true}}, {5.0f, -0.9f, {.id = 86, .looks = 1}}, {5.7f, 0.9f, {.id = 87, .hunter = true, .looks = 6}}};
            const vec2 first(0.55f, 12.2f);
            for (const Goer& g : goers) walker(g.who, first - way * g.behind + vec2(g.off, 0), way, 0.34f, Act::March);
            glow(first + way * (age * 0.34f - 2.5f) + vec2(0.65f, 0), 1.0f, 3.6f, {0.42f, 0.19f, 0.06f}, 4);
            const int trees = north == 1 ? 46 : north == 2 ? 9 : 0;
            for (int i = 0; i < trees; ++i) {
                const auto h = static_cast<uint32_t>(i) * 31 + 1700 + static_cast<uint32_t>(north);
                const float far = 17 + 62 * hash01(h), x = (hash01(h + 1) - 0.5f) * far * 1.6f;
                if (std::abs(x) > 3.2f) pine({x, far}, (north == 1 ? 1.0f : 0.72f) * (1.0f + 0.7f * hash01(h + 2)), h);
            }
            if (north == 1) c->out.add(M::BareTreeA, instance(place(at({-5.2f, 12.5f}), 0.7f, 1.05f), {1, 1, 1, 1}, {1, 0, 1e6f, 1}));
            if (north == 2) c->out.add(M::BareTreeB, instance(place(at({4.9f, 13.5f}), 2.0f, 0.80f), {1, 1, 1, 1}, {1, 0, 1e6f, 1}));
            for (int i = 0; i < 36; ++i) {
                const auto h = static_cast<uint32_t>(i) * 71 + 2045;
                const vec2 p((hash01(h) - 0.5f) * 11, 3.4f + 8 * hash01(h + 1));
                if (std::abs(p.x) > 1.2f) prop(i % 3 ? M::Tussock : M::Shrublet, p, hash01(h + 2) * kTau, 0.7f + 0.6f * hash01(h + 3), 1, {0.95f, 0.80f, 0.50f, 1});
            }
            if (north == 2 || north == 3) for (int i = 0; i < 26; ++i) beast(600 + static_cast<uint32_t>(i), Type::Deer, vec2(-20 + static_cast<float>(i) * 1.55f + age * 0.45f, 36 + 9 * hash01(static_cast<uint32_t>(i) + 270)), {1, 0.05f}, true, 1.4f);
            if (north == 3) herd(640, {15, 62}, glm::normalize(vec2(-1, 0.04f)), 0.35f, 9, 5.0f, 1.45f);
            if (north == 4) {
                for (int i = 0; i < 5; ++i) beast(660 + static_cast<uint32_t>(i), Type::Seal, {7.0f + 2.1f * static_cast<float>(i) + hash01(static_cast<uint32_t>(i)), 33 + 3 * hash01(static_cast<uint32_t>(i) + 5)}, {hash01(static_cast<uint32_t>(i) + 9) - 0.5f, -1}, false, 1.6f);
                prop(M::Ribcage, {-3.4f, 9.6f}, 0.9f, 1.5f);                // a whale has lain here longer than anybody can say
            }
            break;
        }
        case Tableau::Dark: {
            const std::tuple<vec2, float, float> homes[] = {{{-3.5f, 11.0f}, 1.15f, 0.50f}, {{-0.4f, 15.0f}, 1.0f, 0.15f}};
            uint32_t n = 1;
            for (const auto& [p, size, turn] : homes) {
                prop(M::BoneHouse, p, yaw({turn, -1}) - kPi / 4, size);
                glow(p, 0.6f, 2.5f * size, {1.3f, 0.62f, 0.20f}, n), glow(p + glm::normalize(vec2(turn, -1)) * 1.75f * size, 0.35f, 2.8f, {0.40f, 0.18f, 0.055f}, n + 4);
                ++n;
            }
            person({.id = 91, .looks = 4}, {-2.35f, 8.5f}, {0.5f, 0.8f}, Act::Gaze);
            person({.id = 92, .child = true}, {-1.75f, 8.7f}, {0.35f, 1}, Act::Stand);
            glow({-2.2f, 7.7f}, 0.35f, 3.4f, {0.42f, 0.19f, 0.06f}, 8);         // the lamp they have set down in the snow
            // out on the ice, where something breathes
            const vec2 hole(3.3f, 10.4f);
            c->out.decals.push_back({at(hole) + vec3(0, 0.04f, 0), 0.62f, {0.86f, 0.92f, 1.0f, 0.55f}, Shadow, 0, 0, 1});
            c->out.decals.push_back({at(hole) + vec3(0, 0.05f, 0), 0.40f, {0.006f, 0.012f, 0.030f, 0.98f}, Shadow, 0, 0, 1});
            person({.id = 93, .hunter = true}, hole + vec2(-1.15f, -0.35f), {1, 0.3f}, Act::Brace);
            for (int i = 0; i < 9; ++i) {        // blocks the ice has pushed up
                const auto h = static_cast<uint32_t>(i) * 53 + 77;
                prop(i % 2 ? M::BlockA : M::BlockB, {4.6f + 9 * hash01(h), 14 + 12 * hash01(h + 1)}, hash01(h + 2) * kTau, 0.5f + 0.7f * hash01(h + 3), 1.6f, {1.1f, 1.25f, 1.5f, 1}, -0.1f);
            }
            for (int i = 0; i < 7; ++i) beast(680 + static_cast<uint32_t>(i), Type::Deer, vec2(4 + static_cast<float>(i) * 1.7f, 40 + 5 * hash01(static_cast<uint32_t>(i) + 370)), {-1, 0.1f}, false, 1.5f, Task::Idle, Work::Eat);
            break;
        }
        case Tableau::Sun: {
            struct One { vec2 p; Act act; Who who; };
            const One all[] = {{{-3.1f, 8.6f}, Act::Gaze, {.id = 101, .looks = 4}}, {{-2.2f, 9.2f}, Act::Raise, {.id = 102, .hunter = true}}, {{-1.35f, 8.5f}, Act::Stand, {.id = 103, .child = true}}, {{-0.75f, 8.8f}, Act::Gaze, {.id = 104, .looks = 1}},
                               {{0.95f, 9.4f}, Act::Raise, {.id = 105, .hunter = true, .looks = 3}}, {{1.75f, 8.7f}, Act::Stand, {.id = 106, .looks = 6}}, {{2.35f, 8.9f}, Act::Dance, {.id = 107, .child = true, .looks = 2}}, {{3.3f, 9.3f}, Act::Gaze, {.id = 108, .hunter = true, .looks = 6}}};
            for (const One& o : all) person(o.who, o.p, {0.05f - o.p.x * 0.02f, 1}, o.act);
            prop(M::BoneHouse, {-6.4f, 12.0f}, yaw({0.7f, -1}) - kPi / 4, 1.1f);
            for (int i = 0; i < 4; ++i) beast(700 + static_cast<uint32_t>(i), Type::Seal, {4.5f + 2.4f * static_cast<float>(i), 26 + 4 * hash01(static_cast<uint32_t>(i) + 15)}, {-0.6f, -1}, false, 1.5f);
            break;
        }
        case Tableau::Count: break;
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
glm::vec3 Theatre::onRock() const { return impl_->rock; }

void Theatre::open(Tableau t) {
    Impl& s = *impl_;
    s.now = t, s.age = 0, s.north = north;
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

    constexpr float kWall = 7.0f;       // the painted part stands that far from where the eye is at rest
    s.rock = {-stand.x / (kWall - stand.y) / half * screen.y / 2, 0, kWall / (kWall - stand.y)};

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
