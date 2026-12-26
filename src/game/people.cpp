// The people of the tribe: their sculpture, every way they move, and the things they hold.
#include <algorithm>
#include <bit>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string_view>
#include <unordered_map>
#include "game/parts.h"
#include "game/poses.h"

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kPi = glm::pi<float>(), kTau = glm::two_pi<float>();

constexpr uint32_t kHideDark = 0x6e4a30, kFur = 0x60442f, kBone = 0xe6dabb, kWood = 0x85603a, kStone = 0x8a8378,
                   kStoneDark = 0x655f58, kFlint = 0x55545c, kInk = 0x1c120d, kEye = 0xf2e9cf, kOchre = 0xa84222;

// Parts painted pure "dye" take the instance's colour: each person's own skin, hide, hair or tribe pigment.
constexpr uint32_t kDye = 0xffffff;
// Dark skin, dark hair and brown eyes: so the oldest genomes of our kind in Europe have it, see docs/HISTORY.md. What is red in the hair is ochre.
constexpr uint32_t kSkinTones[] = {0x7c4c31, 0x6b4029, 0x845437, 0x59351f, 0x744730, 0x633b27};
constexpr uint32_t kHideTones[] = {0x8f7350, 0xa3906c, 0x7c5238, 0x86694a};
constexpr uint32_t kPeltTones[] = {0x5b4634, 0x463a31, 0x6d5338, 0x3b322d, 0x77644e};
constexpr uint32_t kHairTones[] = {0x33241b, 0x2a1d17, 0x3d2a1e, 0x241b18, 0x50281a, 0x30221b};
constexpr uint32_t kGreyTones[] = {0x625e58, 0x736f68, 0x4c4844};
constexpr uint32_t kEyeTones[] = {0x4a2a14, 0x3a200e, 0x5c3a1a, 0x2f1c10};
vec4 dye(uint32_t rgb) { return {static_cast<float>(rgb >> 16 & 255) / 255, static_cast<float>(rgb >> 8 & 255) / 255, static_cast<float>(rgb & 255) / 255, 1}; }
template <size_t N> vec4 pick(const uint32_t (&tones)[N], uint32_t seed) { return dye(tones[static_cast<size_t>(engine::hash01(seed) * N)]); }

// --- the specialist --------------------------------------------------------------------------

enum class Held : uint8_t { None, Axe, Pick, Stick, Spear, Hammerstone, Basket, Staff };

bool digs(const Entity& b) { return isBuilding(b.type) && !b.built() && (isDug(b.type) || b.progress < 0); }     // a building site where the earth is moved

struct Footing {                // where a foot really is, in the world: once down it stays until it is lifted
    vec2 at{0}, off{0}, from{0};
    float yaw = 0, offYaw = 0, fromYaw = 0;
    float step = -1, takes = 0.2f, high = 0;        // on its way to another place: how far, 0..1, how long that takes and how high it goes
    bool down = false;
};

struct Memory {
    using Channels = std::array<float, kChannels>;
    Pose shown;
    Channels over{}, slide{}, speed{};              // what is left of the posture before this one, how fast that dies away, and how fast the body was moving
    uint32_t doing = 0;
    float lie = 0, run = 0;                         // 0 upright .. 1 on the ground; 0 walking .. 1 running
    float phase = 0, yaw = 0, turning = 0, stroke = 0, breath = 0, seenAt = 0;
    float hitAt = -9, fell = -9;                    // when they were last struck, and when they last fell to the ground
    vec2 hitFrom{0};                                // ... and from where
    float pickedAt = -9, look = 0, nod = 0;         // when the player chose them; where the head is on its way to
    Footing foot[2];
    float still = 9;                                // seconds since they last walked
    float has = 0;                                  // a load: 0 on the ground .. 1 on the shoulder
    M load{};                                       // ... and what it is, for the moment it takes to put it down
    bool lit = false;                               // a torch stands in the ground beside them
    vec2 litAt{};
    bool planted = false;                           // and the staff of an elder
    vec2 plantedAt{};
    vec2 cape[3]{};                                 // each a spring: where it is and how fast it moves
    vec2 last{0};
    vec2 way{0, 1};                                 // where they are going, seen from the body: x to the left, y ahead
    bool back = false;                              // ... and that is backwards
    float pushed = 0;                               // how far they have been moved without going anywhere themselves
    float pace = 0;                                 // how fast they have been lately: whoever leans against somebody in the way does not walk
    bool fresh = true, picked = false;
};

vec2 flat2(Vec2 v) { return {v.x.toFloat(), v.y.toFloat()}; }

mat4 frameAt(vec3 origin, vec3 y, vec3 zHint) {
    y = glm::normalize(y);
    vec3 z = zHint - y * glm::dot(zHint, y);
    if (glm::length(z) < 1e-3f) z = vec3(1, 0, 0) - y * y.x;
    z = glm::normalize(z);
    return mat4(vec4(glm::cross(y, z), 0), vec4(y, 0), vec4(z, 0), vec4(origin, 1));
}

float noise1(float t, uint32_t seed) {  // smooth wandering in -1..1
    const float i = std::floor(t), f = t - i;
    const auto at = [&](float k) { return engine::hash01(seed * 31u + static_cast<uint32_t>(static_cast<int>(k))) * 2 - 1; };
    return glm::mix(at(i), at(i + 1), smooth01(f * 2.5f - 0.75f));
}

class People : public Part {
    std::unordered_map<uint32_t, Memory> mem_;
    std::vector<Event> pending_;
    std::vector<Vec2> fires_;
    int torchLights_[2] = {};               // of the player, and of others
    float swept_ = 0;
    static inline bool dead_ = false;                     // drawing one of the dead
    int posing_ = -1;                       // studio and tableaux: the act to strike, whatever the world says
    float walked_ = 0;                      // ... and how far they have come
    bool running_ = false;
    Stroke stripCycle_{};                   // studio: how long the stroke takes
    static inline const Figures* figures_ = nullptr;

public:
    explicit People(const Figures& f) { figures_ = &f; }

private:

    bool owns(Type t) const override { return isHuman(t) || t == Type::Grave; }

    void onEvent(const World&, const Event& e) override {
        if (e.kind == Event::Strike || e.kind == Event::FishCaught || e.kind == Event::FishMissed || e.kind == Event::Hit) pending_.push_back(e);
    }

    void begin(Ctx& c) override {
        if (c.view.lineUp) lineUp(c);
        torchLights_[0] = torchLights_[1] = 0;
        for (const Event& e : pending_) {
            if (e.kind != Event::Hit) { effects(c, e); continue; }
            const Entity *whom = c.w.find(e.target), *by = c.w.find(e.who);
            const auto known = mem_.find(e.target.v);
            if (!whom || !isHuman(whom->type) || known == mem_.end()) continue;
            const vec2 at = flat2(whom->pos), from = by ? flat2(by->pos) - at : vec2(0);
            known->second.hitAt = c.time, known->second.hitFrom = glm::length(from) > 0.01f ? glm::normalize(from) : vec2(0);
            const vec3 wound(at.x + known->second.hitFrom.x * 0.22f, c.ground(at) + 0.85f, at.y + known->second.hitFrom.y * 0.22f);
            burst(c, wound, 7, Drop, {0.46f, 0.06f, 0.03f, 0.9f}, 0.030f, 0.9f, 1.1f, 0.5f, 6, true);
        }
        pending_.clear();
        fires_.clear();
        for (const Entity& b : c.w.entities())
            if ((b.type == Type::Hearth || b.type == Type::Campfire) && b.lit()) fires_.push_back(b.pos);
        if (c.time - swept_ > 2) {
            std::erase_if(mem_, [&](const auto& m) { return c.time - m.second.seenAt > 2; });
            swept_ = c.time;
        }
    }



    static void burst(Ctx& c, vec3 at, int n, Shape shape, vec4 color, float size, float speed, float up, float life, float gravity,
                      bool settle) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random() * kTau, v = speed * Effects::random(0.4f, 1.0f);
            Effects::Spec s;
            s.look = {at, size * Effects::random(0.6f, 1.3f), color, static_cast<float>(shape), a, Effects::random(), 0};
            s.velocity = {std::cos(a) * v, up * Effects::random(0.5f, 1.2f), std::sin(a) * v};
            s.gravity = gravity, s.drag = 1.2f, s.life = life * Effects::random(0.7f, 1.3f);
            s.spin = Effects::random(-9, 9), s.settle = settle;
            c.fx.spawn(s);
        }
    }

    static void ripple(Ctx& c, vec3 at, float size, float grow, float life) {
        Effects::Spec s;
        s.look = {{at.x, 0.03f, at.z}, size, {0.86f, 0.9f, 0.84f, 0.85f}, Ripple, 0, Effects::random(), 1};
        s.grow = grow, s.life = life;
        c.fx.spawn(s);
    }

    void effects(Ctx& c, const Event& e) {
        const Entity* who = c.w.find(e.who);
        if (!who || !isHuman(who->type)) return;
        const vec2 from = flat2(who->pos), to = flat2(e.at);
        if (!c.seen(from)) return;
        const vec2 dir = glm::length(to - from) > 0.05f ? glm::normalize(to - from) : glm::normalize(flat2(who->facing));
        auto spot = [&](float dist, float h) {
            const vec2 p = from + dir * dist;
            return vec3(p.x, std::max(c.ground(p), 0.0f) + h, p.y);
        };
        const float reach = glm::distance(from, to);
        if (e.kind == Event::FishCaught || e.kind == Event::FishMissed) {
            vec3 at = spot(std::min(reach, 1.0f), 0);
            at.y = 0.05f;
            burst(c, at, e.kind == Event::FishCaught ? 18 : 10, Drop, {0.82f, 0.9f, 0.9f, 0.95f}, 0.035f, 0.9f, 1.8f, 0.55f, 6, false);
            ripple(c, at, 0.08f, 0.75f, 0.9f);
            ripple(c, at, 0.03f, 0.45f, 1.3f);
        } else if (e.type == Type::Tree) {
            const Entity* t = c.w.find(e.target);
            const bool down = t && t->felled();
            burst(c, spot(std::max(reach - 0.13f, 0.3f), down ? 0.22f : 0.36f), 8, Chip, {0.86f, 0.68f, 0.42f, 1}, 0.035f, 1.3f, 1.6f, 0.9f, 7, true);
        } else if (e.type == Type::Flint) {
            burst(c, spot(0.32f, 0.24f), 7, Spark, {1.0f, 0.72f, 0.25f, 1}, 0.018f, 1.4f, 1.2f, 0.3f, 5, false);
            burst(c, spot(0.32f, 0.2f), 3, Chip, {0.42f, 0.41f, 0.43f, 1}, 0.025f, 0.6f, 1.0f, 0.6f, 7, true);
        } else if (e.type == Type::BerryBush || e.type == Type::Hazel) {
            burst(c, spot(0.45f, 0.5f), 3, Leaf, {0.32f, 0.38f, 0.18f, 0.95f}, 0.03f, 0.5f, 0.5f, 0.8f, 2, true);
        } else if (e.type == Type::Carcass) {
            burst(c, spot(0.34f, 0.17f), 2, Drop, {0.42f, 0.08f, 0.05f, 0.85f}, 0.022f, 0.35f, 0.6f, 0.4f, 5, true);
        } else if (const Entity* t = c.w.find(e.target); t && digs(*t)) {      // clods, and a little dust when it is dry
            const bool hard = c.w.frozen(tileOf(t->pos));
            burst(c, spot(0.60f, 0.05f), hard ? 4 : 8, Chip, hard ? vec4(0.40f, 0.36f, 0.33f, 1) : vec4(0.27f, 0.19f, 0.12f, 1), hard ? 0.022f : 0.036f, 0.9f, 1.5f, 0.8f, 7, true);
            if (!hard) burst(c, spot(0.60f, 0.04f), 1, Puff, {0.42f, 0.33f, 0.23f, 0.35f}, 0.09f, 0.3f, 0.3f, 0.7f, 0, false);
        } else {
            burst(c, spot(0.42f, 0.42f), 4, Chip, {0.62f, 0.52f, 0.36f, 1}, 0.025f, 0.8f, 1.0f, 0.6f, 7, true);
        }
    }

    // The offset between what is shown and what is asked for dies away like a weight on a spring that just does not swing. Whatever begins, begins on
    // time: the axe still lands on its tick, while the body is finding its way there from wherever it was.
    // Feet do not slide. One that is down stays where it is in the world, whatever the posture and the body above it are up to, until the
    // posture lifts it or it has been left too far behind: then it takes a step, and the other waits its turn.
    static void stand(Memory& m, Pose& q, vec2 here, float scale, bool walks, bool changed, bool loose, float dt) {
        const float sn = std::sin(m.yaw), cs = std::cos(m.yaw);
        const vec2 root(q.root.x, q.root.z);
        const auto out = [&](vec2 f) { f = (f + root) * scale; return here + vec2(f.x * cs + f.y * sn, f.y * cs - f.x * sn); };
        const auto in = [&](vec2 w) { w = (w - here) / scale; return vec2(w.x * cs - w.y * sn, w.x * sn + w.y * cs) - root; };
        vec2 want[2];
        float face[2], lost[2];
        for (int h = 0; h < 2; ++h) {
            Footing& f = m.foot[h];
            want[h] = out({q.foot[h].x, q.foot[h].z}), face[h] = m.yaw + (h == R ? -1.0f : 1.0f) * q.toe[h];
            if (glm::distance(f.at, want[h]) > 1.1f * scale) f = {.at = want[h], .yaw = face[h]};              // new here, or carried off
            lost[h] = std::max(glm::distance(f.at, want[h]) / scale / (walks ? 0.25f : 0.050f), std::abs(std::remainder(face[h] - f.yaw, kTau)) / (walks ? 1.1f : 0.42f));
        }
        for (int h = 0; h < 2; ++h) {
            Footing& f = m.foot[h];
            const Footing& other = m.foot[1 - h];
            const bool lifted = q.foot[h].y > 0.057f;
            if (loose || (lifted && f.step < 0)) {              // free: whatever it was off by is forgotten on the way
                if (f.down || changed) f.off = f.at - want[h], f.offYaw = std::remainder(f.yaw - face[h], kTau), f.down = false;
                const float k = std::exp(-dt * (loose ? 12.0f : 9.0f));
                f.off *= k, f.offYaw *= k, f.step = -1;
                f.at = want[h] + f.off, f.yaw = face[h] + f.offYaw;
            } else if (f.step < 0) {
                f.down = true;
                const bool turnedFar = std::abs(std::remainder(face[h] - f.yaw, kTau)) > 1.05f;
                if (dt > 0 && lost[h] > 1 && (turnedFar || (other.step < 0 && other.down && lost[h] >= lost[1 - h] * 0.98f))) {
                    const float far = glm::distance(f.at, want[h]) / scale;
                    f.step = 0, f.from = f.at, f.fromYaw = f.yaw, f.takes = std::clamp(0.17f + 0.55f * far, 0.17f, 0.30f), f.high = std::clamp(0.022f + 0.16f * far, 0.022f, 0.070f);
                }
            }
            if (f.step >= 0) {
                f.step += dt / f.takes;
                const float t = std::min(f.step, 1.0f), k = smooth01(t);
                f.at = glm::mix(f.from, want[h], k), f.yaw = f.fromYaw + std::remainder(face[h] - f.fromYaw, kTau) * k;
                q.foot[h].y += f.high * std::sin(t * kPi), q.heel[h] += 0.55f * std::sin(std::sqrt(t) * kPi) * (1 - t);
                if (f.step >= 1) f.step = -1, f.down = true;
            }
            const vec2 now = in(f.at);
            q.foot[h].x = now.x, q.foot[h].z = now.y;
            q.toe[h] = (h == R ? -1.0f : 1.0f) * std::clamp(std::remainder(f.yaw - m.yaw, kTau), -1.3f, 1.3f);
        }
    }

    static void settle(Memory& m, const Pose& p, uint32_t doing, float dt) {
        using Channels = Memory::Channels;
        static const Channels haste = [] {          // how quickly each part gets over what it was doing
            Pose w;
            std::array<float, kChannels> all;
            all.fill(13);
            w = std::bit_cast<Pose>(all);
            w.hips = vec3(10), w.lean = w.twist = w.roll = 9, w.tuck = w.turn = w.list = 10;
            w.nod = w.look = w.tilt = 7.5f;
            for (int h = 0; h < 2; ++h) w.foot[h] = vec3(h == R ? 15.0f : 10.0f), w.heel[h] = w.toe[h] = w.knee[h] = h == R ? 15.0f : 10.0f, w.shut[h] = 25, w.gaze[h] = 30;     // one foot after the other
            w.breath = 5, w.effort = 8, w.jaw = 16, w.smile = w.frown = w.wonder = 9;
            return std::bit_cast<Channels>(w);
        }();
        const Channels want = std::bit_cast<Channels>(p), was = std::bit_cast<Channels>(m.shown);
        if (m.fresh) m.over = {}, m.slide = {}, m.speed = {};
        else if (m.doing != doing)
            for (size_t i = 0; i < kChannels; ++i) m.over[i] = was[i] - want[i], m.slide[i] = std::clamp(m.speed[i], -2.5f, 2.5f);
        m.doing = doing;
        Channels now = want;
        for (size_t i = 0; i < kChannels; ++i) {
            if (dt > 0) {
                const float k = std::exp(-haste[i] * dt), pull = (m.slide[i] + haste[i] * m.over[i]) * dt;
                m.over[i] = (m.over[i] + pull) * k, m.slide[i] = (m.slide[i] - haste[i] * pull) * k;
            }
            now[i] += m.over[i];
            if (dt > 0) m.speed[i] = m.fresh ? 0 : (now[i] - was[i]) / dt;
        }
        m.shown = std::bit_cast<Pose>(now);
        for (int h = 0; h < 2; ++h) m.shown.foot[h].x = p.foot[h].x, m.shown.foot[h].z = p.foot[h].z, m.shown.toe[h] = p.toe[h];        // where feet go is settled by stand()
        m.fresh = false;
    }

    static float spring(vec2& s, float want, float stiff, float drag, float dt) {
        for (float left = std::min(dt, 0.1f); left > 0; left -= 0.012f) {
            const float t = std::min(left, 0.012f);
            s.y += ((want - s.x) * stiff - s.y * drag) * t, s.x += s.y * t;
        }
        return s.x;
    }

    // Eyes close now and then, in some people twice in a row.
    static float blink(float t, uint32_t seed) {
        const float beat = t / (2.6f + 1.8f * engine::hash01(seed + 90)) + engine::hash01(seed + 91) * 9, k = std::floor(beat), since = (beat - k) * 3.2f, at_ = 0.4f + 1.6f * engine::hash01(seed + static_cast<uint32_t>(static_cast<int>(k)) * 13u);
        const auto lid = [](float s) { return std::exp(-s * s * 260); };
        return std::max(lid(since - at_), engine::hash01(seed + static_cast<uint32_t>(static_cast<int>(k)) * 17u) < 0.25f ? lid(since - at_ - 0.32f) : 0.0f);
    }

    // Whoever stands about looks at what goes on: beasts first, then those who pass.
    static const Entity* interesting(const World& w, const Entity& e) {
        const Entity* best = nullptr;
        float most = 0;
        for (const Entity& o : w.entities()) {
            if (o.id == e.id || o.within || (!isAnimal(o.type) && !isHuman(o.type))) continue;
            const float d = glm::distance(flat2(o.pos), flat2(e.pos));
            if (d > 7 || d < 0.3f) continue;
            const float k = (isAnimal(o.type) ? 3.0f : o.pos.x == o.prev.x && o.pos.y == o.prev.y ? 0.5f : 1.0f) / (1.0f + d);
            if (k > most) most = k, best = &o;
        }
        return best;
    }

    // One of the dead, on the ground or in somebody's arms.
    void body(Ctx& c, const Entity& grave, vec3 at, float yaw) {
        Entity e = grave;
        e.type = grave.was == Type::Hunter ? Type::Hunter : Type::Gatherer;
        e.task = Task::Down, e.work = Work::None, e.target = {}, e.prev = e.pos, e.hp = def(e.type).hp, e.warmth = kWarm;
        dead_ = true;
        draw(c, e, at, yaw);
        dead_ = false;
        mem_[e.id.v].yaw = yaw;
    }

    void tomb(Ctx& c, const Entity& e, vec3 at, float yaw) {
        const vec4 pigment(tribeColor(e.owner), 1), plain(1);
        const float seed = engine::hash01(e.seed);
        switch (e.rite) {
            case Rite::Cairn: c.out.add(M::Cairn, instance(place(at, 0), pigment)); return;
            case Rite::Lying: body(c, e, at, yaw); return;
            case Rite::Carried: return;                      // whoever carries them draws them
            case Rite::Left: c.out.add(M::Ribcage, instance(place(at, yaw, 0.62f), {1, 1, 1, 1})); return;
            case Rite::Buried:
                c.out.add(M::Mound, instance(place(at, 0), pigment));
                if (e.goods & kWithSpear) c.out.add(M::Spear, instance(frameAt(at + vec3(-0.86f, 0.62f, -0.1f), {-0.1f, 1, 0.04f}, {0, 0, 1}), plain));
                if (e.goods & kWithBeads) c.out.add(M::Strand, instance(place(at + vec3(-0.62f, 0.5f, 0.17f), kPi / 4, 1.15f), plain));
                return;
            case Rite::Open: break;
        }
        const float dug = glm::clamp(static_cast<float>(e.progress) / kGraveDug, 0.0f, 1.0f);
        const float closing = glm::clamp(static_cast<float>(e.progress - kGraveDug) / static_cast<float>(kGraveClosed - kGraveDug), 0.0f, 1.0f);
        for (int i = -2; i <= 2; ++i)                        // the pit
            c.out.decals.push_back({at + vec3(static_cast<float>(i) * 0.24f, 0.03f + 0.001f * static_cast<float>(i), 0), 0.42f * std::sqrt(dug), {0.07f, 0.045f, 0.03f, 0.85f}, Puff, static_cast<float>(i), seed, 1});
        c.out.add(M::Earth, instance(glm::scale(place(at + vec3(1.0f, 0, -0.62f), 0), vec3(0.4f + 0.6f * dug) * (1 - 0.8f * std::max(0.0f, closing * 2 - 1))), plain));
        if (closing <= 0) { body(c, e, at + vec3(0.25f, 0, 0.95f), 0); return; }
        const float ochre = glm::clamp(closing * 3, 0.0f, 1.0f), cover = glm::clamp(closing * 2 - 1, 0.0f, 1.0f);
        if (cover < 0.8f) body(c, e, at - vec3(0, 0.06f, 0), 0);
        for (int i = -2; i <= 2; ++i)
            c.out.decals.push_back({at + vec3(static_cast<float>(i) * 0.24f, 0.05f, 0.0f), 0.36f * ochre, {0.55f, 0.13f, 0.06f, 0.75f * ochre}, Puff, static_cast<float>(i) * 1.7f, seed, 1});
        if (e.goods & kWithBeads) c.out.add(M::Strand, instance(place(at + vec3(-0.3f, 0.46f, 0.2f), 0.3f), plain));
        if (e.goods & kWithSpear) c.out.add(M::Spear, instance(frameAt(at + vec3(0, 0.16f, 0.42f), {1, 0.03f, 0}, {0, 0, 1}), plain));
        if (cover > 0) c.out.add(M::Mound, instance(glm::scale(place(at - vec3(0, 0.3f * (1 - cover), 0), 0), vec3(1)), pigment));
    }

    void strike(Ctx& c, const Entity& e, vec3 at, float yaw, Act act, float walked) override {
        posing_ = static_cast<int>(act), walked_ = walked;
        draw(c, e, at, yaw);
        posing_ = -1;
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        const vec4 pigment(tribeColor(e.owner), 1);
        if (e.type == Type::Grave) {
            tomb(c, e, at, yaw);
            return;
        }
        Memory& m = mem_[e.id.v];
        const vec2 here(at.x, at.z);
        if (m.fresh || c.time - m.seenAt > 0.5f) {
            m = {};
            m.yaw = yaw, m.last = here, m.phase = engine::hash01(e.seed);
        }
        const vec2 went = here - m.last;
        const float moved = std::min(glm::length(went), 1.0f);
        m.last = here;
        m.seenAt = c.time;

        const bool child = c.w.child(e), hunter = e.type == Type::Hunter, she = woman(e), old = elder(e, child);
        const Def& d = def(e.type);
        const float scale = kBigness * (child ? 0.66f : (she ? 0.965f : 1.0f) * (old ? 0.955f : 1.0f) + 0.07f * (engine::hash01(e.seed + 3) - 0.5f));
        const float speed = glm::distance(flat2(e.pos), flat2(e.prev)) * kTicksPerSecond;
        // Whoever is only jostled does not walk: the feet follow with a step or two, see stand(). Whoever gives ground does, though nobody sent them.
        const bool goes = e.step < e.path.size();
        m.pushed = goes ? 0.0f : speed > 0.1f ? m.pushed + moved : std::max(0.0f, m.pushed - 1.5f * c.dt);
        m.pace = m.fresh ? speed : m.pace + (speed - m.pace) * std::min(1.0f, c.dt * 12);
        const bool moving = speed > 0.1f && (goes ? m.pace > 0.30f : m.pushed > 0.32f * scale), wading = at.y < -0.06f;
        const float hurt = e.task == Task::Down ? 0.0f : std::clamp(1.25f - 2.5f * static_cast<float>(e.hp) / static_cast<float>(d.hp), 0.0f, 1.0f);       // from half their strength down
        const bool cold = e.warmth < 300, sick = e.sick > 0;
        const bool grieving = c.w.player(e.owner).grief > 0;
        const float breathe = dead_ ? 0.0f : std::sin(c.time * (cold ? 3.4f : 1.9f) + static_cast<float>(e.seed % 100));
        const Build build = child ? Build::Child : she ? Build::Woman : Build::Man;
        Stature who{build, child ? 1.08f : kTall, false};
        const bool picked = posing_ < 0 && std::find(c.view.selected.begin(), c.view.selected.end(), e.id) != c.view.selected.end();
        if (picked && !m.picked) m.pickedAt = c.time;
        m.picked = picked;

        const Entity* target = e.target ? c.w.find(e.target) : nullptr;
        const bool working = e.work == Work::Swing && !moving;

        // --- choose the action and strike its pose
        Act act = moving ? (wading ? Act::Wade : Act::Walk) : Act::Stand;
        if (e.task == Task::Down || e.airborne) act = Act::Down;
        else if (!moving && e.task == Task::Rest) act = Act::Rest;
        else if (!moving && e.task == Task::Supper && c.w.player(e.owner).tale >= 0) act = evening(c.w, e);
        else if (working && e.task == Task::Paint) act = Act::Paint;
        else if (working && e.task == Task::Visit) act = Act::Offer;
        else if (working && e.task == Task::Beads) act = Act::Thread;
        else if (working && e.task == Task::Bury && target) act = target->rite == Rite::Open && target->progress < kGraveDug ? Act::Butcher : Act::Tend;
        else if (!moving && (e.task == Task::Warm || e.task == Task::Supper)) act = Act::Warm;
        else if (!moving && e.task == Task::Gather && e.lastWork == Type::Snare && e.spell > c.w.now()) act = Act::Sit;     // between two rounds
        else if (e.work == Work::Throw) act = Act::Throw;
        else if (!moving && !child && e.work == Work::Brace) act = Act::Brace;
        else if (target && !moving && target->type == Type::Tree && target->falling()) act = Act::Watch;
        else if (working && e.task == Task::Build) act = !target || !digs(*target) ? Act::Build : child || !c.w.player(e.owner).has(Tech::BonePicks) ? Act::Delve : Act::Hack;
        else if (working && e.task == Task::Tend) act = Act::Tend;
        else if (working && e.task == Task::Learn) act = Act::Practise;
        else if (working && e.task == Task::Push) act = Act::Heave;
        else if (working && target && isHuman(target->type)) act = Act::Practise;     // the drill, in earnest
        else if (working && target) {
            switch (target->type) {
                case Type::Tree: act = target->felled() ? Act::Split : Act::Chop; break;
                case Type::BerryBush: case Type::Hazel: act = Act::Pick; break;
                case Type::Reeds: act = Act::Butcher; break;     // on their knees in the mud
                case Type::Snare: act = target->built() ? Act::Butcher : Act::Tend; break;
                case Type::Flint: act = Act::Knap; break;
                case Type::Shoal: act = Act::Fish; break;
                case Type::Carcass: act = Act::Butcher; break;
                default: if (isBuilding(target->type)) act = Act::Tend; break;  // rummaging through somebody else's stores
            }
        }

        if (posing_ >= 0) act = static_cast<Act>(posing_), target = &e;

        // Face the work squarely, turning quickly rather than jumping.
        const bool facesTarget = posing_ < 0 && target && ((act >= Act::Throw && act <= Act::Watch) || act == Act::Heave) && (act != Act::Practise || isHuman(target->type));
        float want = yaw, reach = 0.8f;
        if (facesTarget) {
            vec2 aim = flat2(target->workPos());
            if (isBuilding(target->type)) {  // work at at the nearest side, not the far-off middle
                const float half = static_cast<float>(def(target->type).footprint) * 0.47f;
                aim = glm::clamp(here, aim - half, aim + half);
            }
            const vec2 to = aim - here;
            reach = glm::length(to) / scale;
            if (reach > 0.05f) want = std::atan2(to.x, to.y);
        }
        const float turn = std::remainder(want - m.yaw, kTau) * (1 - std::exp(-c.dt * (moving ? 11.0f : 7.5f)));
        m.yaw += turn;
        if (c.dt > 0) m.turning += (std::clamp(turn / c.dt, -5.0f, 5.0f) - m.turning) * std::min(1.0f, c.dt * 8);
        if (moving && moved > 1e-5f && c.dt > 0) {       // ahead, aside or backwards
            const vec2 ahead(std::sin(m.yaw), std::cos(m.yaw)), now = vec2(went.x * ahead.y - went.y * ahead.x, glm::dot(went, ahead)) / glm::length(went);
            const vec2 mean = m.still > 0.2f ? now : glm::mix(m.way, now, 1 - std::exp(-c.dt * 12));
            if (glm::length(mean) > 0.05f) m.way = glm::normalize(mean);
            m.back = m.way.y < (m.back ? 0.05f : -0.30f);
        } else if (posing_ >= 0) m.way = {0, 1}, m.back = false;
        const float aside = std::abs(m.way.x);
        const Heading steps{m.back ? -m.way : m.way, m.back ? glm::mix(0.62f, 0.50f, aside) : glm::mix(1.0f, 0.52f, aside * aside), m.back};
        const bool runs = m.way.y > 0.6f && ((moving && speed / scale > 1.45f && hurt < 0.3f && !sick) || (e.task == Task::Flee && moving));
        m.run = m.fresh ? (runs ? 1.0f : 0.0f) : m.run + ((runs ? 1.0f : 0.0f) - m.run) * std::min(1.0f, c.dt * 6);
        if (posing_ < 0 && moving && m.still > 0.2f) m.phase = m.foot[L].down && glm::dot(m.foot[L].at - m.foot[R].at, went) < 0 ? 0.20f : 0.70f;     // whichever foot is behind goes first
        m.still = moving ? 0.0f : m.still + c.dt;
        if (posing_ < 0) m.phase = glm::fract(m.phase + (moving ? moved : 0.0f) / scale / glm::mix(kStride, kLope, m.run) / steps.part * (m.back ? -1.0f : 1.0f));
        else m.run = running_ ? 1.0f : 0.0f, m.phase = glm::fract(walked_ / scale / glm::mix(kStride, kLope, m.run));
        const bool sage = old && !hunter && posing_ < 0;         // goes with a staff
        const Manner manner = mannerOf(e.seed, build, old, hunter);

        // Position within the stroke; never step backwards when the sim slows a tired arm.
        float u = static_cast<float>(e.workTick) + c.alpha;
        if (u < m.stroke && m.stroke - u < 1.5f && static_cast<uint32_t>(act) == (m.doing & 255)) u = m.stroke;
        m.stroke = u;

        Pose p;
        Held held = Held::None;
        float step = 0;  // how far the body closes in on its work
        const Stroke stroke = stripCycle_.cycle ? stripCycle_ : target ? strokeFor(target->type) : Stroke{20, 10, 0};
        const float s = static_cast<float>(stroke.strike), cyc = static_cast<float>(stroke.cycle);
        u = act == Act::Practise ? std::fmod(u, 30.0f) : u;
        switch (act) {
            case Act::Chop: {
                step = glm::clamp(reach - 0.78f, -0.15f, 0.45f);
                const float tree = treeSize(target->seed) / scale;  // the notch: 0.49 up, 0.15 out from the axis
                const float ground = (c.ground(flat2(target->pos)) - at.y) / scale;
                p = chopTree(std::min(u, cyc), s, cyc, {0, (ground + 0.49f * tree) / kTall, reach - step - 0.15f * tree});
                held = Held::Axe;
                break;
            }
            case Act::Split:
                step = glm::clamp(reach - 0.66f, -0.15f, 0.5f);
                {  // the trunk may lie above or below the woodcutter's feet
                    const float lie = glm::clamp((c.ground(flat2(target->workPos())) - at.y) / scale, -0.4f, 0.4f);
                    p = chopLog(std::min(u, cyc), s, cyc, {0, (lie + 0.14f) / kTall, reach - step - 0.04f});
                }
                held = Held::Axe;
                break;
            case Act::Pick:
                step = glm::clamp(reach - 0.74f, -0.1f, 0.35f);
                p = pickBerries(u, s, cyc, glm::clamp(reach - step - 0.34f / scale, 0.34f, 0.5f));
                held = Held::Basket;
                break;
            case Act::Knap:
                step = glm::clamp(reach - 0.7f, -0.1f, 0.35f);
                p = knap(u, s, cyc);
                break;
            case Act::Butcher:
                step = glm::clamp(reach - 0.52f, -0.1f, 0.3f);
                p = butcher(u, s, cyc);
                break;
            case Act::Fish: {
                const vec3 water(0, (0.02f - at.y) / scale / kTall, glm::clamp(reach, 0.75f, 1.05f));
                p = fish(std::min(u, cyc), s, cyc, water, e.lastStrikeHit, c.time);
                held = Held::Spear;
                break;
            }
            case Act::Build:
                step = glm::clamp(reach - 0.42f, -0.2f, 0.3f);
                p = hammer(std::min(u, 24.0f), 13, 24);
                held = Held::Hammerstone;
                break;
            case Act::Hack: case Act::Delve: {
                step = glm::clamp(reach - 0.62f, -0.2f, 0.4f);
                const vec2 way(std::sin(m.yaw), std::cos(m.yaw));
                const float lie = glm::clamp((c.ground(here + way * (reach - step) * scale) - at.y) / scale, -0.30f, 0.35f) / kTall;
                const vec3 hit(0, lie, glm::max(reach - step, 0.45f));
                p = act == Act::Hack ? chopLog(std::min(u, 24.0f), 13, 24, hit + vec3(0, 0.05f, 0)) : delve(std::min(u, 24.0f), 13, 24, hit);
                held = act == Act::Hack ? Held::Pick : Held::Stick;
                break;
            }
            case Act::Heave:
                step = glm::clamp(reach - boulderRadius(target->seed).toFloat() / scale - 0.30f, -0.3f, 0.4f);
                p = heave(static_cast<float>(e.workTick) + c.alpha, boulderRadius(target->seed).toFloat() / scale);
                break;
            case Act::Practise: p = practise(u); held = Held::Spear; break;
            case Act::Tell: p = tell(c.time); break;
            case Act::Dance: p = dance(c.time, static_cast<float>(e.seed % 2) * kPi); break;
            case Act::Play: p = play(c.time); break;
            case Act::Paint: p = dab(c.time); break;
            case Act::Offer: p = offer(static_cast<float>(e.workTick) / kTicksPerSecond); break;
            case Act::Thread: p = thread(c.time + static_cast<float>(e.seed % 7)); break;
            case Act::Brace: p = plant(breathe); held = Held::Spear; break;
            case Act::Sit: p = sit(c.time, engine::hash01(e.seed + 5)); break;
            case Act::Gaze: p = gaze(c.time, engine::hash01(e.seed + 5)); held = hunter ? Held::Spear : Held::None; break;
            case Act::Raise: p = raise(c.time, engine::hash01(e.seed + 5)); held = Held::Spear; break;
            case Act::Bow: p = bow(c.time, engine::hash01(e.seed + 5)); break;
            case Act::Portray: {
                const Mien mien{e.seed, hunter, child, old, build == Build::Man, c.view.sat, c.view.orderAge, hurt, c.view.orderHostile,
                                e.task == Task::Rest && !sick && (c.w.night() || e.within), e.task == Task::Down, sick, cold, grieving || e.task == Task::Mourn, e.scared(c.w.now()),
                                c.view.words.who == e.id.v && c.view.words.on(), c.view.words.who == e.id.v ? c.view.words.mouth() : Mouth{0, 0}};
                p = portray(who, mien, c.time + static_cast<float>(e.seed % 97), breathe);
                if (hunter) held = Held::Spear;
                break;
            }
            case Act::Point: p = point(c.time); held = hunter ? Held::Spear : Held::None; break;
            case Act::March: {                      // bent into the wind, the spear for a staff, the other hand holding the furs shut
                gait(p, who, m.phase, 0, 0, false, manner);
                const float reach_ = std::sin(walked_ / scale / kStride * kPi);
                p.lean += 0.15f, p.nod += 0.12f, p.shrug[R] += 0.08f, p.shrug[L] += 0.10f;
                p.hand[L] = {-0.01f, 0.535f, 0.165f}, p.curl[L] = 0.8f, p.thumb[L] = {0, 1, 0};
                p.grip = {-0.250f, 0.595f + 0.02f * reach_, 0.190f + 0.05f * reach_}, p.shaft = glm::normalize(vec3(-0.04f, 1, 0.16f - 0.10f * reach_));
                if (hunter) p.hand[R] = p.grip, held = Held::Spear;
                p.frown = 0.5f, p.shut[R] = p.shut[L] = 0.35f;
                break;
            }
            case Act::Tend: step = glm::clamp(reach - 0.45f, -0.1f, 0.3f), p = tend(u); break;
            case Act::Throw: p = throwSpear(std::min(u, 18.0f)); held = u < 9 || u > 15 ? Held::Spear : Held::None; break;
            case Act::Watch: p = awe(breathe); break;
            case Act::Warm: p = warm(c.time + static_cast<float>(e.seed % 50), cold); break;
            case Act::Rest:
            case Act::Down: p = lying(act == Act::Rest ? breathe : breathe * 0.3f); break;
            case Act::Walk: gait(p, who, m.phase, m.run, hurt, child && m.run > 0.5f && engine::hash01(e.seed + 7) < 0.7f, manner, steps); break;
            case Act::Wade: {
                Manner high = manner;
                high.lift *= 1.9f, high.sway *= 1.5f;
                gait(p, who, m.phase, 0, hurt, false, high, steps);
                p.lean += 0.10f, p.nod += 0.10f;
                for (int h = 0; h < 2; ++h) p.hand[h] = dangle(p, who, h, 0.15f, 0.85f + 0.12f * std::sin(m.phase * kTau + static_cast<float>(h)), 0.55f), p.curl[h] = -0.3f, p.shrug[h] = 0.12f;
                break;
            }
            case Act::Stand: {
                const float t = c.time * 0.28f + static_cast<float>(e.seed % 1000) * 0.13f;
                const float turns = c.time * 0.085f + engine::hash01(e.seed + 9) * 40, since = turns - std::floor(turns);
                const auto spell = [&](int back) {              // now one way of standing, after a while another
                    const uint32_t k = e.seed * 13u + static_cast<uint32_t>(static_cast<int>(turns) + back) * 7u;
                    const float r = engine::hash01(k), side = engine::hash01(k + 1) < 0.5f ? -1.0f : 1.0f, kLong = back ? 0.0f : since / 0.085f;
                    if (hunter) return leaning(who, r < 0.42f ? 0 : r < 0.62f ? 1 : r < 0.84f ? 2 : 3, c.time, breathe);
                    if (child) return idle(who, r < 0.45f ? 0 : r < 0.65f ? 1 : r < 0.85f ? 4 : 7, side, kLong, breathe);
                    if (sage) return leaning(who, r < 0.55f ? 0 : 1, c.time, breathe);
                    if (old) return idle(who, r < 0.30f ? 0 : r < 0.65f ? 3 : r < 0.85f ? 8 : 5, side, kLong, breathe);
                    return idle(who, r < 0.24f ? 0 : r < 0.44f ? 1 : r < 0.58f ? 2 : r < 0.70f ? 3 : r < 0.78f ? 4 : r < 0.85f ? 5 : r < 0.91f ? 6 : r < 0.96f ? 7 : 8, side, kLong, breathe);
                };
                p = blendPose(spell(0), spell(1), smooth01((since - 0.92f) / 0.08f));
                if (hunter) held = Held::Spear;
                if (sage) held = Held::Staff, p.lean += 0.05f;
                p.look += noise1(t, e.seed) * 0.42f, p.tilt += noise1(t * 0.7f, e.seed + 2) * 0.10f, p.nod += noise1(t * 0.6f, e.seed + 3) * 0.10f;
                if (grieving || e.task == Task::Mourn) p.nod = 0.52f, p.look *= 0.15f, p.lean = 0.12f, p.smile = -0.8f, p.shut[R] = p.shut[L] = 0.5f, p.shrug[R] = p.shrug[L] = -0.05f;
                if (cold && !hunter && !sage) {
                    p.hand[R] = {0.085f, 0.575f, 0.135f}, p.hand[L] = {-0.085f, 0.545f, 0.150f}, p.thumb[R] = p.thumb[L] = {0, 1, 0};
                    p.lean = 0.16f, p.nod += 0.12f, p.knee[R] = p.knee[L] = -0.08f;
                }
                if (cold) p.shrug[R] = p.shrug[L] = 0.24f, p.frown = 0.5f;
                break;
            }
        }
        p.root.z += step;

        const bool afoot = act == Act::Stand || act == Act::Walk || act == Act::Wade;
        if (sick && act != Act::Rest && act != Act::Down) p.lean += 0.14f, p.nod += 0.20f, p.shut[R] = p.shut[L] = 0.45f, p.smile = -0.6f, p.wonder = 0.3f;

        // --- what they carry while going about
        const bool saves = e.task == Task::Tend && target && target->bearer == e.id, bears = saves || (e.task == Task::Bury && target && target->rite == Rite::Carried);
        const int load = e.cargo > 0 && afoot && !bears ? e.cargo : 0;
        const Type goods = !e.hasLoot() ? e.cargoFrom : e.cargoRes == Res::Food ? Type::Carcass : e.cargoRes == Res::Wood ? Type::Tree : Type::Flint;
        const bool logs = load && goods == Type::Tree, haunch = e.cargo > 0 && goods == Type::Carcass && (afoot || act == Act::Throw);  // stays slung while they throw
        // Away from the fire nobody goes without a light: in the left hand if that is free, else stuck in the ground beside them. In a tableau the director hands them out.
        const bool dark = posing_ < 0 && !child && !wading && !dead_ && c.night > 0.6f && farFromFire(e), free = !load || ((logs || haunch) && !hunter && !sage);
        const bool torch = posing_ < 0 ? dark && ((afoot && free && !bears && e.gift != Gift::Furs) || act == Act::Throw) : afoot && !child && !wading && e.rushing != 0;
        const bool stuck = dark && !torch && !afoot;
        uint32_t burden = 0;                                // changes when their hands get something else to do
        if (afoot) {
            const float swing = moving ? std::cos(m.phase * kTau - 0.3f) : 0.0f;
            if (logs) {
                p.lean += 0.20f, p.nod -= 0.12f;                                // across the back, a strap over each shoulder and a hand on each strap: so the face stays free
                for (int h = 0; h < 2; ++h) p.hand[h] = {h == R ? -0.104f : 0.104f, 0.672f, 0.150f + 0.008f * swing}, p.curl[h] = 0.95f, p.thumb[h] = {0, 1, 0.3f}, p.elbow[h] = 0, p.wrist[h] = 0, p.shrug[h] = 0.10f;
                p.effort = std::max(p.effort, 0.3f), burden = 1;
            }
            if (haunch) p.lean += 0.17f, p.hand[R] = {-0.105f, 0.745f, 0.150f}, p.curl[R] = 0.9f, p.thumb[R] = {0.6f, 1, 0}, p.elbow[R] = 0, p.nod -= 0.05f, burden = 2;
            if (e.gift == Gift::Food || (load && isPlant(e.cargoFrom))) held = Held::Basket, p.hand[L] = {0.215f, 0.480f, 0.115f + 0.02f * swing}, p.roll -= 0.05f, p.elbow[L] = 0.15f, burden = 3;
            if (bears) p.hand[R] = {-0.2f, 0.49f, 0.25f}, p.hand[L] = {0.2f, 0.49f, 0.25f}, p.lean -= 0.10f, p.nod += 0.2f, p.shut[R] = p.shut[L] = 0.5f, p.smile = -0.8f, burden = 4;
            if (e.gift == Gift::Furs) p.hand[R] = {-0.12f, 0.46f, 0.24f}, p.hand[L] = {0.12f, 0.46f, 0.24f}, p.lean -= 0.04f, burden = 5;
            if (load && e.cargoFrom == Type::Shoal) p.hand[R] = {-0.250f, 0.520f, 0.120f + 0.03f * swing}, p.elbow[R] = 0.2f, burden = 6;
            if (load && e.cargoFrom == Type::Snare) p.hand[R] = {-0.245f, 0.640f, 0.130f}, p.elbow[R] = 0.1f, burden = 7;
            if (load && goods == Type::Flint) p.hand[R] = {-0.075f, 0.470f, 0.215f}, p.hand[L] = {0.075f, 0.470f, 0.215f}, p.lean -= 0.03f, p.thumb[R] = {-0.6f, 1, 0}, p.thumb[L] = {0.6f, 1, 0}, burden = 8;
            if (burden || e.gift != Gift::None) p.curl[R] = std::max(p.curl[R], 0.5f), p.curl[L] = std::max(p.curl[L], 0.5f);
            if ((hunter || sage) && !bears && e.gift != Gift::Furs && (moving || load || e.gift != Gift::None)) {  // the spear never leaves a hunter's hand, nor the staff that of an elder
                const int h = load && burden != 3 ? L : R;
                const float x = h == R ? -1.0f : 1.0f, k = h == R ? -swing : swing;
                if (burden) {
                    p.hand[h] = {x * 0.250f, 0.585f, 0.130f + 0.02f * k};
                    p.shaft = glm::normalize(vec3(x * 0.06f, 1, sage ? -0.16f * k : 0.22f));
                } else if (sage) {                          // set down ahead of them, left behind, and taken along again, with the foot of the other side
                    p.hand[h] = dangle(p, who, h, 0.20f + 0.15f * k, 0.18f, 1.00f - 0.08f * k, 0.1f);
                    p.hand[h].y += 0.030f * std::max(0.0f, std::sin(m.phase * kTau - 0.3f) * (h == R ? -1.0f : 1.0f));
                    p.shaft = glm::normalize(vec3(-x * 0.05f, 1, -0.20f * k)), p.curl[h] = 1, p.lean += 0.05f;
                } else {                                    // walking it leans on the crook of the arm, running it is carried level, low at the side
                    const vec3 walk = dangle(p, who, h, 0.05f + 0.16f * k, 0.16f, 1.05f + 0.06f * k, 0.1f), run = dangle(p, who, h, -0.04f + 0.34f * k, 0.20f, 0.42f, 0.1f);
                    p.hand[h] = glm::mix(walk, run, m.run);
                    p.shaft = glm::normalize(glm::mix(vec3(x * 0.16f, 0.90f, 0.42f - 0.05f * k), vec3(-x * 0.04f, 0.16f - 0.10f * k, 1), m.run));
                }
                p.grip = p.hand[h], p.thumb[h] = vec3(0), p.wrist[h] = 0;
                held = sage ? Held::Staff : Held::Spear;
            }
            if (torch) {
                p.hand[L] = {0.255f, 0.730f + 0.008f * swing, 0.200f}, p.elbow[L] = 0.12f, p.curl[L] = 1, p.thumb[L] = {0, 1, 0}, p.shrug[L] = 0.06f, burden += 16;
                if (!hunter && !sage) p.grip = p.hand[L];
            }
        }
        if (torch && act == Act::Throw) p.hand[L] = glm::mix(p.hand[L], vec3(0.270f, 0.760f, 0.180f), 0.8f), p.elbow[L] = 0.12f, p.curl[L] = 1, p.thumb[L] = {0, 1, 0};
        // --- what the fingers do
        if (held == Held::Axe || held == Held::Pick || held == Held::Stick) p.curl[R] = p.curl[L] = 1;
        else if (held == Held::Spear || held == Held::Staff) p.curl[R] = std::max(p.curl[R], act == Act::Stand ? p.curl[R] : 1.0f);
        else if (held == Held::Hammerstone) p.curl[R] = 0.80f;
        else if (held == Held::Basket) p.curl[L] = 0.9f;
        const float shiver = cold && act != Act::Down ? 1.0f : 0.0f;
        who.armed = held == Held::Axe || held == Held::Pick || held == Held::Stick || held == Held::Spear;

        // --- where they look: at what they were told, at whoever chose them, at what goes on
        if (posing_ < 0 && !dead_ && (afoot || act == Act::Warm)) {
            float side = 0, down = 0, much = 0;
            const float since = c.time - m.pickedAt;
            const auto towards = [&](vec3 eye, float k) {
                const vec3 to = eye - (at + vec3(0, 1.25f * scale, 0));
                side = std::clamp(std::remainder(std::atan2(to.x, to.z) - m.yaw, kTau), -1.35f, 1.35f), down = std::clamp(-std::atan2(to.y, glm::length(vec2(to.x, to.z))), -0.55f, 0.5f), much = k;
            };
            if (const float k = smooth01(since * 4) * (1 - smooth01((since - 2.2f) * 1.5f)); k > 0.01f && since >= 0) towards(at + vec3(0, 1.25f * scale, 0) - Camera::forward() * 10.0f, k * (moving ? 0.55f : 1.0f));     // up at the player
            else if (act == Act::Stand && !grieving && noise1(c.time * 0.22f, e.seed + 14) > -0.15f) {
                if (const Entity* o = interesting(c.w, e)) towards(vec3(flat2(o->pos).x, at.y + (isAnimal(o->type) ? 0.7f : 1.2f), flat2(o->pos).y), 0.85f);
            }
            const float hurry = m.fresh ? 1.0f : 1 - std::exp(-c.dt * 6);
            m.look += (side * much - m.look) * hurry, m.nod += (down * much - m.nod) * hurry;
            const float over = std::clamp(std::abs(m.look) - 0.65f, 0.0f, 0.7f) * (m.look > 0 ? 1.0f : -1.0f);
            p.look = p.look * (1 - 0.8f * much) + m.look * 0.86f, p.nod += m.nod * 0.8f, p.twist += over * 0.6f;       // the shoulders help when the neck does not reach
            if (since >= 0 && since < 2.5f && act == Act::Stand) p.wonder += 0.7f * much, p.smile += 0.5f * much, p.nod += 0.16f * std::sin(std::clamp(since - 0.25f, 0.0f, 0.5f) * kTau);
        }
        if (moving && afoot) {                              // into a turn the head goes first, then the shoulders, and the body leans
            const float t = std::clamp(m.turning * 0.16f, -0.5f, 0.5f);
            p.look += t * 0.8f, p.twist += t * 0.3f, p.roll -= t * (0.12f + 0.30f * m.run);
        }
        const bool lies = act == Act::Rest || act == Act::Down;

        // --- ease from one action into the next
        const uint32_t doing = static_cast<uint32_t>(act) | static_cast<uint32_t>(held) << 8 | burden << 12;
        if (held != Held::None && !m.fresh && (m.doing >> 8 & 15) != static_cast<uint32_t>(held)) {     // a tool taken up is in the hand at once
            m.shown.shaft = p.shaft, m.shown.edge = p.edge, m.shown.grip = m.shown.hand[R] + p.grip - p.hand[R];
        }
        m.has = m.fresh || posing_ >= 0 ? (logs || haunch ? 1.0f : 0.0f) : std::clamp(m.has + (logs || haunch ? c.dt / 0.42f : -c.dt / 0.34f), 0.0f, 1.0f);
        if (m.fresh && lies) m.fell = c.time - 3;            // has been lying there for a while
        m.lie = m.fresh ? (lies ? 1.0f : 0.0f) : std::clamp(m.lie + (lies ? 1.0f : -1.0f) * c.dt / 0.55f, 0.0f, 1.0f);
        const bool talks = c.view.words.who == e.id.v && c.view.words.on() && !dead_;
        if (picked && c.view.orderAge < 1.0f && !dead_) {           // one of them answers, the others nod
            const float t = c.view.orderAge;
            p.frown += 0.3f * (1 - t);
            if (!talks && !lies) p.nod += 0.16f * std::sin(kPi * std::min(t / 0.55f, 1.0f));
        }
        const bool changed = m.doing != doing;
        settle(m, p, doing, c.dt);
        Pose q = m.shown;
        if (talks && act != Act::Portray) {                 // the same words as in the portrait, spoken up a little: it is far from there to here
            const Mouth mouth = c.view.words.mouth();
            q.jaw = std::max(q.jaw, 0.04f + 0.95f * mouth.open), q.smile = glm::mix(q.smile, mouth.wide, 0.6f), q.nod -= 0.07f * mouth.open;
        }
        if (shiver > 0) q.hips.x += std::sin(c.time * 41) * 0.005f, q.tilt += std::sin(c.time * 37) * 0.03f, q.jaw += 0.10f + 0.10f * std::sin(c.time * 53);
        if (!dead_ && c.dt > 0) for (float& eye : q.shut) eye = std::max(eye, blink(c.time, e.seed) * c.view.awake);
        q.gaze[0] += 0.45f * noise1(c.time * 1.4f, e.seed + 21), q.gaze[1] += 0.25f * noise1(c.time * 1.1f, e.seed + 22);

        // A blow goes through the whole body: away from it, head and shoulders drawn in, and back within half a second.
        if (const float since = c.time - m.hitAt; since < 0.7f && !lies && posing_ < 0) {
            const float k = std::min(since / 0.045f, 1.0f) * std::exp(-6.5f * since), ahead = m.hitFrom.x * std::sin(m.yaw) + m.hitFrom.y * std::cos(m.yaw), side = m.hitFrom.x * std::cos(m.yaw) - m.hitFrom.y * std::sin(m.yaw);
            q.lean -= 0.42f * ahead * k, q.roll -= 0.34f * side * k, q.twist -= 0.45f * side * k, q.nod += 0.30f * k, q.tilt -= 0.22f * side * k;
            q.hips += vec3(-0.030f * side, -0.022f, -0.034f * ahead) * k;
            for (int h = 0; h < 2; ++h) q.shrug[h] += 0.34f * k, q.shut[h] = std::max(q.shut[h], std::min(1.4f * k, 1.0f)), q.curl[h] = std::max(q.curl[h], k);
            if (held == Held::None || held == Held::Basket) q.hand[R] = glm::mix(q.hand[R], vec3(-0.03f, 0.62f, 0.15f), std::min(1.0f, 1.1f * k));
            q.jaw = std::max(q.jaw, 0.8f * k), q.frown += k, q.smile -= 0.6f * k;
        }

        People::stand(m, q, here, scale, moving, changed, lies || m.lie > 0.02f || e.airborne || (posing_ >= 0 && moved < 1e-5f), c.dt);
        if (!lies && !wading && at.y > 0)                   // every foot finds its own ground
            for (int h = 0; h < 2; ++h) q.foot[h].y += std::clamp((c.ground(m.foot[h].at) - c.ground(here)) / scale / who.tall, -0.16f, 0.16f) * (1 - m.lie);

        // --- hang the meshes on the joints
        mat4 body = place(at, m.yaw, scale);
        if (e.airborne) {                                   // head over heels
            const float round = (static_cast<float>(e.stuck) + c.alpha) * 0.42f;
            body = body * glm::translate(mat4(1), vec3(0, 0.35f, 0)) * glm::rotate(mat4(1), round, vec3(1, 0, 0.3f)) * glm::translate(mat4(1), vec3(0, -0.35f, 0));
        }
        if (m.lie > 0) {
            float k = smooth01(m.lie);
            if (act == Act::Down) {                         // nobody lies down like that: the knees give, then it goes faster and faster
                if (m.lie >= 1 && m.fell < -5) {
                    m.fell = c.time;
                    if (c.dt > 0) burst(c, at + vec3(0, 0.08f, 0), 10, Puff, {0.62f, 0.52f, 0.38f, 0.5f}, 0.09f, 0.8f, 0.25f, 0.7f, 0, false);
                }
                const float after = m.fell < -5 ? 9.0f : c.time - m.fell;
                k = std::pow(m.lie, 2.6f) - 0.055f * std::exp(-7.0f * after) * std::abs(std::sin(after * 13));
            } else m.fell = -9;
            const float side = e.seed & 1 ? 1.0f : -1.0f;
            body = body * glm::translate(mat4(1), vec3(0.45f * side * k, (she || child ? 0.155f : 0.185f) * k, 0)) * glm::rotate(mat4(1), side * 1.50f * k, vec3(0, 0, 1));
        }
        else m.fell = -9;
        if (act == Act::Rest && posing_ < 0 && !dead_ && at.y > 0) {         // on a hide, and under another; who has just lain down pulls it up
            const float k = smooth01(m.lie), shade = 0.80f + 0.35f * engine::hash01(e.seed + 41);
            const mat4 bed = place(at, m.yaw, scale);
            const vec4 of(shade * 1.04f, shade, shade * (0.90f + 0.12f * engine::hash01(e.seed + 42)), 1);
            c.out.add(M::SleepFur, instance(bed, of));
            c.out.add(e.seed & 1 ? M::SleepCoverR : M::SleepCoverL, instance(bed * glm::scale(mat4(1), vec3(0.4f + 0.6f * k, k * (she || child ? 0.86f : 1.0f), 0.7f + 0.3f * k)), of, {0, -1, 1e6f, 1}));
        }
        who.tall = glm::mix(who.tall, 1.0f, smooth01(m.lie));
        const mat4 stand = glm::translate(body, q.root);
        const Hung hung = hang(q, who);
        const mat4 mouth = figure(c, e, q, hung, m, stand, who, hunter, sick, moving ? speed / scale : 0.0f, act == Act::Down);

        // --- things in the hands, and those put away
        const vec4 plain(1), params(static_cast<float>(e.seed % 64), 0.0f, 1e6f, act == Act::Down ? 0.9f : 1.0f);
        const auto up = [&](vec3 v) { return vec3(v.x, v.y * who.tall, v.z); };
        const auto add = [&](M id, const mat4& local, vec4 tint) { c.out.add(id, instance(stand * local, tint, params)); };
        const auto big = [](float k) { return glm::scale(mat4(1), vec3(k)); };
        const auto shift = [](vec3 v) { return glm::translate(mat4(1), v); };
        const auto& unrest = figures_->unrest[static_cast<size_t>(build)];
        const auto on = [&](int bone) { return hung.bone[static_cast<size_t>(bone)] * unrest[static_cast<size_t>(bone)]; };                // a thing placed on the resting body goes where that bone goes
        const auto fist = [&](int h, float along = 0.020f, float inward = 0.026f) { return hung.bone[static_cast<size_t>(HandR + h)] * shift({(h == R ? -1.0f : 1.0f) * inward, along, 0}); };
        const auto inHand = [&](int h, float along = 0.020f, float inward = 0.026f) { return vec3(fist(h, along, inward)[3]); };
        const vec3 shaft = glm::normalize(up(q.shaft)), slack = hung.palm[R] - up(q.hand[R]), grip = up(q.grip) + (glm::length(slack) < 0.3f ? slack : vec3(0));
        const float tools = child ? 0.9f : 1.22f;           // made for these hands
        switch (held) {
            case Held::Axe: add(M::Axe, frameAt(grip, shaft, up(q.edge)) * big(tools), plain); break;
            case Held::Pick: add(M::Pick, frameAt(grip, shaft, up(q.edge)) * big(tools), plain); break;
            case Held::Stick: add(M::DiggingStick, frameAt(grip, shaft, {0, 0, 1}) * big(tools), plain); break;
            case Held::Spear: add(M::Spear, frameAt(grip, shaft, {0, 0, 1}) * big(tools * 1.04f), plain); break;
            case Held::Staff: add(M::Staff, frameAt(grip, shaft, {0, 0, 1}) * big(tools), plain); break;
            case Held::Hammerstone: add(M::Hammerstone, fist(R, -0.004f, 0.034f) * big(tools * 0.86f), plain); break;
            case Held::Basket: add(M::Basket, shift(afoot ? inHand(L) + vec3(0, -0.012f, 0) : up(q.grip)) * euler(0, moving && afoot ? 0.10f * std::sin(m.phase * 2 * kTau) : 0.0f, 0) * big(1.12f), plain); break;
            default: break;
        }
        // What is not needed is slung on the back. Over a cape it lies on the cape: high on one shoulder, and low on whatever way the hide swings.
        const Person& worn = c.out.people.back();
        const auto sling = [&](M id, vec3 middle, vec3 way, vec3 edge, float size) {
            if (!(worn.wears >> static_cast<int>(Wear::Cape) & 1)) return add(id, on(Chest) * frameAt(middle, way, edge) * big(size), plain);
            const auto touches = [&](float high, float out, int bone, int next, float share) {
                const vec3 there = vec3(vec2(middle + way * ((high - middle.y) / way.y)), -out);
                return glm::mix(game::moved(worn, next, there), game::moved(worn, bone, there), share);
            };
            const vec3 above = touches(0.80f, 0.178f, Chest, CapeTop, 0.6f), below = touches(0.45f, 0.218f, CapeTop, CapeTail, 0.45f), along = glm::normalize(above - below);
            const float scaled = glm::length(vec3(stand[0]));
            c.out.add(id, instance(frameAt(above + along * ((middle.y - 0.80f) / glm::normalize(way).y * scaled), along, glm::mat3(stand * on(Chest)) * edge) * big(size * scaled), plain, params));
        };
        if (hunter && held != Held::Spear && !(act == Act::Throw) && !lies) sling(M::Spear, {-0.010f, 0.740f, -0.150f}, {-0.46f, 1, -0.04f}, {0, 0, -1}, tools);
        if (!sage || held == Held::Staff || lies) m.planted = false;
        else if (afoot) m.planted = false, sling(M::Staff, {-0.010f, 0.720f, -0.150f}, {-0.40f, 1, -0.04f}, {0, 0, -1}, tools);
        else {                                              // an elder at work sticks it into the earth beside them
            if (!m.planted || posing_ >= 0) m.planted = true, m.plantedAt = vec2(at.x, at.z) + (vec2(std::cos(m.yaw), -std::sin(m.yaw)) * 0.40f - vec2(std::sin(m.yaw), std::cos(m.yaw)) * 0.20f) * scale;
            const vec3 foot(m.plantedAt.x, c.ground(m.plantedAt), m.plantedAt.y);
            c.out.add(M::Staff, instance(frameAt(foot + vec3(0, 0.49f * tools * scale, 0), {0.07f, 1, 0.03f}, vec3(std::sin(m.yaw), 0, std::cos(m.yaw))) * big(tools * scale), plain, params));
        }
        if (!hunter && !child && !sage && held != Held::Axe && !lies && posing_ < 0 && !logs) sling(M::Axe, {-0.040f, 0.610f, -0.150f}, {0.42f, 1, -0.05f}, {1, -0.42f, 0}, 1.02f);
        const vec3 palms = (inHand(R) + inHand(L)) * 0.5f;
        if (act == Act::Thread) add(M::Strand, shift(inHand(L) + vec3(0, 0.01f, 0)), plain);
        if (e.gift == Gift::Beads && (afoot || act == Act::Offer))
            add(M::Strand, shift(act == Act::Offer ? palms + vec3(0, 0.02f, 0.02f) : inHand(L)) * euler(0, std::sin(c.time * 5) * (moving ? 0.18f : 0.03f), 0) * big(1.2f), plain);
        if (e.gift == Gift::Furs && (afoot || act == Act::Offer)) add(M::Pelts, shift(palms + vec3(0, 0.09f, 0.03f)) * big(1.15f), plain);
        if (e.gift == Gift::Food && act == Act::Offer) add(M::Basket, shift(palms + vec3(0, 0.14f, 0.04f)) * big(1.12f), plain);
        if (act == Act::Knap) add(M::Hammerstone, fist(R, 0.028f, 0.040f), plain), add(M::FlintLump, fist(L, 0.030f, 0.060f) * big(1.05f), plain);
        if (act == Act::Play) add(M::Flute, frameAt(palms, {0, 0.62f, -0.50f}, {0, 0, 1}) * big(1.15f), plain);
        if (act == Act::Butcher) add(M::FlintLump, fist(R, 0.040f, 0.030f) * glm::scale(mat4(1), vec3(0.4f, 1.1f, 0.5f)), plain);
        // The catch thrashes on the point all the way up.
        if (act == Act::Fish && e.lastStrikeHit && u > s + 3 && u < cyc - 4) {
            const float flap = std::sin(c.time * 21) * 0.8f;
            const vec3 tip = grip + shaft * 0.86f;
            add(M::FishInHand, frameAt(tip - vec3(std::sin(flap) * 0.14f, -0.02f, 0), {std::sin(flap), 0.12f * std::sin(c.time * 33), std::cos(flap) * 0.4f}, {0, 1, 0}) * big(1.4f), plain);
            if (c.dt > 0 && Effects::random() < c.dt * 14)
                burst(c, apply(stand, tip), 1, Drop, {0.82f, 0.9f, 0.9f, 0.9f}, 0.022f, 0.25f, 0.2f, 0.45f, 5, false);
        }
        // What goes on the shoulder is swung up there from the ground, and let down again.
        if (logs || haunch) m.load = logs ? M::LogBundle : M::MeatHaunch;
        if (m.has > 0 && !lies) {
            const bool wood = m.load == M::LogBundle, takes = logs || haunch;
            const mat4 there = wood ? on(Chest) * shift({0.01f, 0.775f, worn.wears >> static_cast<int>(Wear::Cape) & 1 ? -0.285f : -0.235f}) * euler(0.12f, 0, 0.05f + (moving ? 0.03f * std::sin(m.phase * kTau) : 0.0f)) : on(Chest) * frameAt({-0.115f, 0.930f, -0.110f}, {0.62f, -1, -0.10f}, {0, 0, -1});
            const mat4 low = shift({-0.06f, takes ? 0.24f : 0.09f, 0.38f}) * euler(0, 0.5f, 0);
            const float k = takes ? smooth01(m.has) : m.has * (2 - m.has), swing = std::sin(k * kPi);
            const vec3 way = glm::mix(vec3(low[3]), vec3(there[3]), k) + (wood ? vec3(-0.40f, 0.16f, 0) : vec3(-0.10f, takes ? 0.10f : 0.04f, 0.10f)) * swing;      // logs go round the side
            add(m.load, shift(way) * glm::mat4_cast(glm::slerp(glm::quat_cast(glm::mat3(low)), glm::quat_cast(glm::mat3(there)), k)) * big((wood ? 1.0f : 1.55f) * glm::mix(takes ? 0.7f : 1.0f, 1.0f, k)), plain);
            if (wood && logs && k > 0.9f) {
                if (!hunter && !child && !sage) add(M::Axe, there * frameAt({0.17f, -0.03f, -0.150f}, {-1, 0.22f, 0}, {0, -1, 0}) * big(1.02f), plain);         // stuck behind the cords
                for (int h = 0; h < 2; ++h) {
                    const float x = h == R ? -1.0f : 1.0f, high = worn.wears >> static_cast<int>(Wear::Mantle) & 1 ? 0.030f : 0.0f;
                    const bool busy = h == L && (torch || held == Held::Staff || held == Held::Spear);
                    const vec3 tied(apply(there, {x * 0.105f, 0.150f, -0.01f})), over(apply(on(Chest), {x * 0.092f, 0.893f + high, -0.005f})), held_ = busy ? vec3(apply(on(Chest), {x * 0.110f, 0.72f, 0.105f})) : inHand(h);
                    for (const auto& [from, to] : {std::pair{tied, over}, std::pair{over, held_}})
                        add(M::Strap, frameAt(from, to - from, {0, 0, 1}) * glm::scale(mat4(1), vec3(1, glm::distance(from, to), 1)), plain);
                }
            }
            if (!takes && m.has <= c.dt / 0.34f && c.dt > 0) burst(c, apply(stand, vec3(low[3])), 5, Puff, {0.62f, 0.52f, 0.38f, 0.45f}, 0.07f, 0.4f, 0.2f, 0.6f, 0, false);
        }
        if (load && e.cargoFrom == Type::Shoal)
            for (int i = 0; i < (load > 5 ? 2 : 1); ++i)
                add(M::FishInHand, frameAt(inHand(R) + vec3(-0.035f * static_cast<float>(i), -0.02f, 0.02f * static_cast<float>(i)),
                                           {std::sin(c.time * 3 + static_cast<float>(i)) * 0.12f - 0.15f * static_cast<float>(i), -1, 0}, {0, 0, 1}) * big(1.25f), plain);
        if (load && e.cargoFrom == Type::Snare)
            for (int i = 0; i < (load > kHare ? 2 : 1); ++i)
                add(M::Hare, frameAt(inHand(R) + vec3(-0.05f * static_cast<float>(i), 0, 0.03f * static_cast<float>(i)), {std::sin(c.time * 3 + static_cast<float>(i)) * 0.08f, 1, 0}, {0, 0, 1}) * big(1.15f), plain);
        if (load && goods == Type::Flint) add(M::FlintLump, shift(palms + vec3(0, 0.05f, 0.02f)) * big(1.7f), plain);
        if (torch) flame(c, e, stand, inHand(L), glm::normalize(vec3(0.10f, 1, 0.12f)));
        if (!stuck) m.lit = false;
        else {
            const bool dropped = act == Act::Down;
            if (!m.lit) m.lit = true, m.litAt = vec2(at.x, at.z) + (vec2(std::cos(m.yaw), -std::sin(m.yaw)) * 0.62f + vec2(std::sin(m.yaw), std::cos(m.yaw)) * 0.12f) * scale;
            const mat4 there = glm::translate(mat4(1), vec3(m.litAt.x, c.ground(m.litAt), m.litAt.y)) * glm::scale(mat4(1), vec3(scale * (dropped ? 1.0f : 1.35f)));
            if (dropped) flame(c, e, there, {0, 0.045f, 0}, glm::normalize(vec3(0.8f, 0.10f, 0.6f)));
            else flame(c, e, there, {0, 0.20f, 0}, glm::normalize(vec3(0.10f, 1, -0.06f)));
        }

        const float heading = m.yaw;
        atmosphere(c, e, m, at, stand, mouth, act, moving, speed, wading, breathe);
        if (const vec3 arms = at + vec3(std::sin(heading) * 0.3f, 0.62f, std::cos(heading) * 0.3f); saves) draw(c, *target, arms, heading);
        else if (bears) this->body(c, *target, arms, heading);      // last: it may move the memories about
    }

    // While somebody tells: a few dance if it is a good story, one plays if they know how, the others sit and listen.
    static Act evening(const World& w, const Entity& e) {
        const Player& pl = w.player(e.owner);
        if (pl.teller == e.id) return Act::Tell;
        if (e.sick || e.hp * 2 < def(e.type).hp) return Act::Warm;
        if (pl.has(Tech::Flute) && !w.child(e)) {
            const Entity* player = nullptr;
            for (const Entity& o : w.entities())
                if (o.owner == e.owner && o.task == Task::Supper && o.id != pl.teller && !w.child(o) && !o.sick && (!player || o.seed < player->seed)) player = &o;
            if (player == &e) return Act::Play;
        }
        const Deed& d = pl.deeds[static_cast<size_t>(pl.tale)];
        const bool glad = d.kind != Deed::Death && d.kind != Deed::Famine && d.kind != Deed::Robbed && d.kind != Deed::Buried && !pl.grief;
        return glad && e.seed % 5 < (w.child(e) ? 4u : 2u) ? Act::Dance : Act::Warm;
    }

    // The strands a tribe keeps are worn, the oldest first.
    // What the season asks for and what the tribe knows how to make. Not everybody changes on the same morning.
    struct Clothes { int chill = 0; bool legs = false, shirt = false, coat = false, boots = false; };
    static Clothes clothes(const Ctx& c, const Entity& e) {
        Clothes k;
        const auto learned = [&](Tech t) { return c.view.wardrobe < 0 && c.w.player(e.owner).has(t); };
        bool sewn = learned(Tech::Furs), coats = learned(Tech::FurCoats);
        const float who = engine::hash01(e.seed + 83);
        k.boots = learned(Tech::Boots);
        if (c.view.wardrobe >= 0) {
            k.chill = std::min(c.view.wardrobe, 2), sewn = c.view.wardrobe >= 2, coats = c.view.wardrobe >= 3, k.boots = c.view.wardrobe >= 1;
            if (c.view.wardrobe == 2) k.chill = 1;
        } else {
            constexpr int cold[] = {1, 0, 0, 1, 2, 2};
            k.chill = cold[static_cast<size_t>((c.w.now() + kDayTicks * 6 - static_cast<int>(who * 0.12f * kDayTicks)) / kDayTicks % 6)];
            const float above = c.w.map().height(e.pos).toFloat() - kSnowLine.toFloat() + 0.6f * who;           // on the ice, whatever the season
            if (above > 0) k.chill = std::max(k.chill, above > 1.6f || c.w.storm(e.pos) > Fixed::ratio(1, 4) ? 2 : 1), k.boots = true;
        }
        k.legs = k.chill > 0;
        k.coat = coats && k.chill == 2;
        k.shirt = sewn && !k.coat && (k.chill > 0 || who < 0.25f);
        k.boots |= k.chill == 2;
        return k;
    }

    static bool adorned(const World& w, const Entity& e) {
        int left = e.owner ? w.player(e.owner).beads : 0;
        if (!left) return false;
        for (const Entity& o : w.entities())
            if (o.type != Type::None && o.owner == e.owner && isHuman(o.type) && !w.child(o) && (o.born < e.born || (o.born == e.born && o.id.v < e.id.v)) && !--left) return false;
        return true;
    }

    // Hangs capes and flaps on the skeleton, and dresses the person. Returns where the head went.
    static mat4 figure(Ctx& c, const Entity& e, const Pose& q, const Hung& hung, Memory& m, const mat4& stand, const Stature& who, bool hunter, bool sick, float speed, bool down) {
        const Build build = who.build;
        const bool child = build == Build::Child, she = build == Build::Woman;
        const Rest rest = restOf(build);
        std::array<mat4, BoneCount> b = hung.bone;
        const auto at = [](vec3 p) { return glm::translate(mat4(1), p); };

        // The cape lies on the back, and from there it hangs straight down, unless the seat, a leg or the ground is in its way. It swings after whoever wears it.
        const float sway = std::sin(c.time * 1.3f + static_cast<float>(e.seed % 31)) * 0.03f, trail = std::min(speed, 2.6f) * 0.15f;
        const float gust = std::sin(c.time * 7.0f + static_cast<float>(e.seed % 17)) * trail * 0.25f;
        const float yaw = std::atan2(b[Chest][2].x, b[Chest][2].z);
        const vec3 top(0, 0.87f, -0.06f), tail(0, 0.58f, -0.13f), ahead(std::sin(yaw), 0, std::cos(yaw)), nape = apply(b[Chest], top - rest.ribs);
        const auto clears = [&](vec3 from, float reach, std::initializer_list<int> what) {     // how far a cloth that hangs from there has to stand out behind
            float most = -0.4f;
            for (const int k : what) {
                const vec3 d = vec3(b[static_cast<size_t>(k)][3]) - from;
                const float r = k == Pelvis ? 0.150f : k == ThighR || k == ThighL ? 0.120f : 0.070f, z = glm::dot(d, ahead), far = std::hypot(z, d.y);
                const float need = std::asin(std::min(r / std::max(far, r), 1.0f)) - std::atan2(z, -d.y);
                most = std::max(most, glm::mix(-0.4f, need, smooth01((reach + r * 0.6f - far) / 0.12f)));
            }
            return most;
        };
        const float lies = std::max(q.lean * 0.98f + 0.05f, clears(nape, 0.30f, {Pelvis})) + trail * 0.55f;
        const vec3 fold = nape + glm::angleAxis(yaw, vec3(0, 1, 0)) * vec3(0, -0.29f * std::cos(lies) + 0.07f * std::sin(lies), -0.29f * std::sin(lies) - 0.07f * std::cos(lies));
        constexpr float kLong = 0.36f;
        float hangs = std::max(clears(fold, kLong, {Pelvis, ThighR, ThighL, ShinR, ShinL, FootR, FootL}) - 0.20f, 0.0f);
        if (const float over = (fold.y - 0.02f) / kLong; over < 1) hangs = std::max(hangs, std::acos(std::clamp(over, 0.0f, 1.0f)));
        const float wants[3] = {lies, std::min(hangs, 1.45f) + std::max(q.lean, 0.0f) * 0.12f + trail * 1.35f + sway + gust, q.roll * 0.6f - q.list * 0.5f + sway};
        for (int i = 0; i < 3; ++i) {
            if (m.cape[i].x == 0 && m.cape[i].y == 0) m.cape[i].x = wants[i];
            spring(m.cape[i], wants[i], i == 1 ? 55.0f : 90.0f, i == 1 ? 6.0f : 9.0f, c.dt);
        }
        b[CapeTop] = at(nape) * euler(yaw * 0.9f, m.cape[0].x, m.cape[2].x * 0.6f);
        b[CapeTail] = at(apply(b[CapeTop], tail - top)) * euler(yaw * 0.7f, m.cape[1].x, m.cape[2].x);

        // The flap in front rides on whichever thigh is lifted higher.
        float raised = 0;
        for (const int t : {ThighR, ThighL}) raised = std::max(raised, std::atan2(b[static_cast<size_t>(t)][1].z, -b[static_cast<size_t>(t)][1].y));
        b[Apron] = at(apply(b[Pelvis], vec3(0, 0.545f, 0.09f) - rest.hips)) * euler(std::atan2(b[Pelvis][2].x, b[Pelvis][2].z), -std::clamp(raised > 0.9f ? raised * 0.95f : raised * (0.45f + 0.55f * raised), -0.2f, 1.5f), 0);

        Person p{};
        const auto& unrest = figures_->unrest[static_cast<size_t>(build)];
        for (size_t i = 0; i < b.size(); ++i) {
            const mat4 bone = glm::transpose(stand * b[i] * unrest[i]);
            for (size_t k = 0; k < 3; ++k) p.bone[i * 3 + k] = bone[static_cast<glm::length_t>(k)];
        }
        for (size_t i = 0; i < hung.flex.size(); ++i) p.flex[i / 4][static_cast<glm::length_t>(i % 4)] = hung.flex[i];
        p.face = {std::clamp(q.gaze[0], -1.0f, 1.0f), std::clamp(q.gaze[1], -1.0f, 1.0f), std::clamp(q.effort * 0.7f + 0.25f * q.smile, 0.0f, 1.0f), std::clamp((q.shut[0] + q.shut[1]) * 0.5f, 0.0f, 1.0f)};
        const auto roll = [&](uint32_t salt) { return engine::hash01(e.seed + salt); };
        const bool old = elder(e, child);
        const vec4 pigment(tribeColor(e.owner), 1), skin = pick(kSkinTones, e.seed + 41), hair = old ? pick(kGreyTones, e.seed + 23) : pick(kHairTones, e.seed + 23);
        const auto dye = [&p](Stuff s) -> vec4& { return p.dye[static_cast<size_t>(s)]; };
        dye(Stuff::Skin) = sick ? glm::mix(skin, vec4(0.62f, 0.62f, 0.50f, 1), 0.5f) : skin;
        dye(Stuff::Hair) = hair;
        dye(Stuff::Fur) = pick(kPeltTones, e.seed + 47) * 1.15f;
        dye(Stuff::Hide) = pick(kHideTones, e.seed + 43);
        if (she || child) dye(Stuff::Hide) = glm::mix(dye(Stuff::Hide), vec4(0.64f, 0.57f, 0.45f, 1), 0.35f + 0.5f * roll(44));      // well-scraped, pale
        dye(Stuff::Bone) = ::game::dye(0xd8c9a6);
        dye(Stuff::Eye) = pick(kEyeTones, e.seed + 61);
        dye(Stuff::Pigment) = pigment * 1.12f;
        dye(Stuff::Plain) = vec4(1);
        p.params = {static_cast<float>(e.seed % 64), 1, child ? -1 : old ? 1 : 0, 0};
        p.origin = {vec3(stand[3]), roll(71)};
        p.level = c.out.frame.right.w > kPortraitPixels ? 2 : c.out.frame.right.w > 105 ? 1 : 0;

        const float style = roll(17), other = roll(18);
        p.wear(child ? Wear::ChildBody : she ? Wear::WomanBody : Wear::ManBody);
        const Clothes has = clothes(c, e);
        p.params.w = has.coat ? 1 : 0;
        const auto fit = [&](Wear man) { p.wear(static_cast<Wear>(static_cast<int>(man) + static_cast<int>(build))); };
        fit(has.coat ? Wear::ManCoat : has.shirt ? Wear::ManShirt : Wear::ManGarb);
        fit(has.boots ? Wear::ManBoots : Wear::ManShoes);
        if (has.legs) fit(Wear::ManLegs);
        if (child) {
            p.wear(Wear::FaceChild);
            p.wear(has.coat ? Wear::Hood : Wear::Mop);
        } else {
            if (old) p.wear(she ? Wear::FaceCrone : Wear::FaceSage);
            else p.wear(she ? (other < 0.5f ? Wear::FaceSharp : Wear::FaceSoft) : other < 0.5f ? Wear::FaceHawk : Wear::FaceBroad);
            const bool hood = hunter && style < 0.55f;
            const bool strand = adorned(c.w, e) || (c.view.lineUp && roll(87) < 0.35f), hooded = has.coat && !hood && roll(26) < 0.72f;
            if (hood) p.wear(Wear::WolfHood);
            else if (hooded) p.wear(Wear::Hood);
            else if (she) p.wear(style < 0.75f ? Wear::Braids : Wear::Loose);
            else p.wear(roll(19) < 0.36f ? Wear::Mane : roll(19) < 0.68f ? Wear::Topknot : Wear::Ropes);
            if (!she && roll(20) < 0.80f) p.wear(roll(20) < 0.45f ? Wear::BeardLong : Wear::BeardShort);
            if (has.coat) {
                if (!hooded) p.wear(Wear::Cowl);
            } else {
                if (strand) p.wear(has.shirt ? she ? Wear::WomanIvory : Wear::ManIvory : Wear::Beads);
                if (hunter) p.wear(Wear::Mantle), p.wear(Wear::Cape);
                else if (roll(21) < (has.chill == 0 ? 0.0f : has.chill == 1 ? has.shirt ? 0.35f : 0.80f : 1.0f)) p.wear(Wear::Cape), p.wear(Wear::Mantle);
                if (!strand && !has.shirt && !she) p.wear(Wear::Teeth);
            }
            if (!hood && !hooded && (hunter || roll(22) < 0.3f)) p.wear(Wear::Feathers);
        }
        const int warlike[] = {1, 2, 5, 3}, peaceful[] = {0, 3, 4, 1, 0, 4};
        const float lost = 1 - static_cast<float>(e.hp) / static_cast<float>(def(e.type).hp), hurt = std::clamp((lost - 0.10f) * 1.3f, 0.0f, child ? 0.12f : 0.98f);
        p.look = {child ? 0.0f : static_cast<float>(hunter ? warlike[static_cast<size_t>(roll(29) * 4)] : peaceful[static_cast<size_t>(roll(29) * 6)]),
                  (child ? 0.0f : 1.0f + std::floor(roll(30) * 3)) + hurt, child ? 0.55f : 0.6f + 0.4f * roll(31), down ? 0.85f : 1.0f};
        c.out.people.push_back(p);
        return b[Head] * unrest[Head];
    }

    // A row of sample people for the studio, so that every kind can be judged side by side.
    void lineUp(Ctx& c) {
        const Entity* like = nullptr;
        for (const Entity& e : c.w.entities()) if (isHuman(e.type) && !c.w.child(e)) { like = &e; break; }
        if (!like) return;
        const int first = c.view.lineUpOnly;                    // one of them alone, for a portrait
        const bool row = first < 0 || c.view.strip >= 0;
        for (int i = row ? 0 : first; i < (row ? 8 : first + 1); ++i) {
            Entity e = *like;
            e.id.v = 0xFFFF0000u + static_cast<uint32_t>(i);
            const int k = c.view.strip >= 0 ? std::max(first, 0) : i;               // who of them
            e.seed = static_cast<uint32_t>(c.view.lineUp) * 100 + static_cast<uint32_t>(k) * 7 + 1;
            e.type = k < 4 ? Type::Hunter : Type::Gatherer;
            e.grownAt = k == 5 && c.view.lineUp % 2 == 0 ? c.w.now() + 9999 : 0;
            e.name = static_cast<decltype(e.name)>(k % 4 == 3 || k == 6 ? 1 : 0);
            e.task = Task::Idle, e.work = Work::None, e.target = {}, e.cargo = c.view.load == Type::None ? 0 : 10, e.cargoFrom = c.view.load, e.prev = e.pos, e.hp = def(e.type).hp, e.warmth = kWarm, e.sick = 0;
            const vec2 at = c.cam.target + vec2(0.7071f, -0.7071f) * (row ? static_cast<float>(i) - 3.5f : 0.0f) * 0.72f * kBigness;
            if (c.view.lineUpWork && c.view.strip < 0) {            // each at another kind of work, or walking on the spot
                posing_ = (i + 8 * (c.view.lineUpWork - 1)) % 19;
                e.workTick = static_cast<int>(c.w.now()) % 26;
                walked_ = c.time * 1.4f;
            }
            if (c.view.strip >= 0) {
                running_ = std::string_view(kActNames[c.view.strip]) == "Run";
                posing_ = running_ ? static_cast<int>(Act::Walk) : c.view.strip;
                const float moment = static_cast<float>(i) / 8, cycle = [&] {
                    switch (static_cast<Act>(posing_)) {
                        case Act::Chop: return 26.0f;
                        case Act::Throw: return 18.0f;
                        case Act::Fish: return 90.0f;
                        case Act::Practise: case Act::Knap: case Act::Tend: return 30.0f;
                        default: return 26.0f;
                    }
                }();
                e.workTick = static_cast<int>(moment * cycle), e.lastStrikeHit = true;
                stripCycle_ = Stroke{static_cast<int>(cycle), static_cast<int>(cycle * (posing_ == static_cast<int>(Act::Fish) ? 0.578f : 0.58f)), 1};
                walked_ = moment * (running_ ? kLope : kStride) * kBigness;
            }
            draw(c, e, {at.x, c.ground(at), at.y}, kPi / 4 + c.view.facing);
            posing_ = -1, running_ = false, stripCycle_ = {};
        }
    }

    bool farFromFire(const Entity& e) const {
        return std::none_of(fires_.begin(), fires_.end(), [&](Vec2 f) { return distance(f, e.pos) < 6; });
    }

    void flame(Ctx& c, const Entity& e, const mat4& stand, vec3 hand, vec3 way) {
        c.out.add(M::Torch, instance(stand * frameAt(hand, way, {0, 0, 1}) * glm::scale(mat4(1), vec3(1.2f))));
        const vec3 tip = apply(stand, hand + way * 0.42f);
        const float flick = 0.85f + 0.15f * std::sin(c.time * 13 + static_cast<float>(e.seed % 50)) * std::sin(c.time * 7.3f);
        const float seed = engine::hash01(e.seed);
        c.out.particles.push_back({tip + vec3(0, 0.03f, 0), 0.085f * flick, {0.85f, 0.3f, 0.06f, 0.95f}, Flame, 0, seed, 0});
        c.out.particles.push_back({tip + vec3(std::sin(c.time * 9) * 0.015f, 0.085f, 0), 0.05f * flick, {0.95f, 0.48f, 0.08f, 0.9f}, Flame, 0, seed, 0});
        c.out.particles.push_back({tip + vec3(0, 0.025f, 0), 0.04f, {1.0f, 0.78f, 0.3f, 1}, Flame, 0, seed, 0});
        if (c.dt > 0 && Effects::random() < c.dt * 3)
            burst(c, tip + vec3(0, 0.1f, 0), 1, Spark, {1.0f, 0.6f, 0.15f, 1}, 0.012f, 0.2f, 0.7f, 0.7f, 0, false);
        if (int& lit = torchLights_[static_cast<int>(e.owner) == c.view.player ? 0 : 1]; lit < 5) {      // so many of one's own, and as many of everybody else's
            ++lit;
            if (posing_ >= 0) c.light(tip + vec3(0, 0.25f, 0), 4.0f, vec3(1.0f, 0.55f, 0.22f) * flick);
            else c.light(tip + vec3(0, 0.45f, 0) - Camera::forward() * 0.9f, 5.5f, vec3(1.0f, 0.55f, 0.22f) * 2.6f * flick);       // it shines from a little nearer to the eye than it burns, or nobody would see who holds it
        }
    }

    // Dust, breath, ripples, and the marks of the fallen.
    static void atmosphere(Ctx& c, const Entity& e, Memory& m, vec3 at, const mat4& body, const mat4& head, Act act,
                           bool moving, float speed, bool wading, float breathe) {
        if (e.task == Task::Down && !dead_) {
            const float left = glm::clamp(1 - (static_cast<float>(c.w.now() - e.downedAt) + c.alpha) / static_cast<float>(e.diesAt() - e.downedAt), 0.0f, 1.0f);
            const float seed = engine::hash01(e.seed + 1);
            const bool frozen = e.harm == Cause::Cold;      // no blood then, and the heart is blue
            if (!frozen) {
                c.out.decals.push_back({{at.x, at.y + 0.03f, at.z}, 0.42f, {0.2f, 0.03f, 0.02f, 0.6f}, Puff, 1, seed, 1});
                c.out.decals.push_back({{at.x + 0.2f, at.y + 0.035f, at.z - 0.12f}, 0.2f, {0.2f, 0.03f, 0.02f, 0.55f}, Puff, 2, seed, 1});
            }
            const float throb = 1 + 0.18f * std::pow(std::max(0.0f, std::sin(c.time * (3 + 5 * (1 - left)))), 4.0f);
            c.out.particles.push_back({at + vec3(0, 0.95f + breathe * 0.02f, 0), 0.11f * throb, vec4(frozen ? vec3(0.25f, 0.45f, 0.75f) : vec3(0.68f, 0.1f, 0.07f), 0.25f + 0.75f * left), Heart, 0, 0.3f, 0});
        }
        if (c.dt <= 0) return;
        if (wading && act != Act::Fish && Effects::random() < c.dt * (moving ? 5 : 0.7f)) ripple(c, at, 0.12f, 0.35f, 1.0f);
        if (act == Act::Walk && m.run > 0.6f && !wading) {
            if (glm::fract(m.phase * 2) < speed * c.dt / 0.8f)
                burst(c, at + vec3(0, 0.05f, 0), 3, Puff, {0.62f, 0.52f, 0.38f, 0.5f}, 0.06f, 0.35f, 0.25f, 0.55f, 0, false);
        }
        if ((c.snow > 0.4f || c.w.temperature() < 6 || e.warmth < 300) && act != Act::Down) {
            m.breath -= c.dt;
            if (m.breath <= 0) {
                m.breath = act == Act::Walk ? 1.1f : 2.2f;
                const mat4 mouth = body * head;
                Effects::Spec s;
                s.look = {apply(mouth, {0, 0.972f, 0.115f}), 0.024f, {0.86f, 0.88f, 0.9f, 0.34f}, Puff, 0, Effects::random(), 0};
                s.velocity = glm::vec3(mouth * vec4(0, 0, 0.28f, 0)) + vec3(0, 0.09f, 0);
                s.drag = 1.4f, s.grow = 0.09f, s.life = 1.1f;
                c.fx.spawn(s);
            }
        }
    }
};
}  // namespace

std::unique_ptr<Part> makePeople(const Models& m) { return std::make_unique<People>(m.figures); }

bool elder(const Entity& e, bool child) { return !child && e.old; }
bool woman(const Entity& e) { return her(e.name); }

}  // namespace game
