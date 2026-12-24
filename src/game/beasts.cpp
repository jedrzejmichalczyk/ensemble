// Animals and their carcasses, drawn after the painted beasts of Lascaux and Chauvet: how they stand, graze, run, fight and fall.
// Their bodies are sculpted in creature.cpp.
#include "game/creature.h"
#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <unordered_map>

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {
constexpr float kTau = glm::two_pi<float>(), kPi = glm::pi<float>();
constexpr uint32_t kCharcoal = 0x241a15, kBone = 0xd6c49c;

void sculptRibcage(Models& m) {
    auto& b = m.builder;
    b.color(0x8a6a4a).tube({{0.02f, 0.19f, -0.3f}, {0, 0.25f, -0.1f}, {0, 0.26f, 0.1f}, {-0.01f, 0.2f, 0.26f}}, {0.018f, 0.028f, 0.03f, 0.02f}, 6);
    b.color(kBone);
    for (int i = 0; i < 9; ++i) b.blob({0, 0.245f - 0.004f * std::abs(i - 4.5f), -0.24f + 0.06f * static_cast<float>(i)}, {0.028f, 0.038f, 0.022f}, 0.1f, 4, 6);
    for (int i = 0; i < 6; ++i) {
        const float z = -0.16f + 0.078f * static_cast<float>(i), w = 0.2f - 0.012f * std::abs(i - 2.5f);
        for (float s : {-1.0f, 1.0f}) {
            const bool broken = (i * 2 + (s > 0)) % 7 == 3;
            std::vector<vec3> rib{{s * 0.02f, 0.245f, z}, {s * w * 0.75f, 0.23f, z + 0.01f}, {s * w, 0.13f, z + 0.03f},
                                  {s * w * 0.8f, 0.02f, z + 0.045f}};
            if (broken) rib.resize(3);
            b.tube(rib, broken ? std::vector<float>{0.018f, 0.015f, 0.004f} : std::vector<float>{0.018f, 0.016f, 0.014f, 0.006f}, 5);
        }
    }
    b.blob({0.03f, 0.075f, 0.39f}, {0.07f, 0.065f, 0.075f}, 0.08f, 5, 8);  // skull
    b.tube({{0.03f, 0.06f, 0.43f}, {0.06f, 0.035f, 0.53f}}, {0.04f, 0.022f}, 6);
    b.color(kCharcoal).ink(0);
    for (float s : {-1.0f, 1.0f}) b.blob({0.035f + s * 0.042f, 0.105f, 0.43f}, vec3(0.02f), 0, 3, 6);
    b.color(kBone).ink(1);
    for (const vec4& p : {vec4(0.3f, -0.22f, 0.42f, -0.34f), vec4(-0.28f, 0.2f, -0.36f, 0.02f), vec4(-0.14f, -0.38f, 0.1f, -0.42f)}) {
        const vec3 a(p.x, 0.025f, p.y), c(p.z, 0.025f, p.w);
        b.tube({a, c}, {0.018f, 0.018f}, 5);
        b.blob(a, vec3(0.03f), 0.1f, 4, 6);
        b.blob(c, vec3(0.03f), 0.1f, 4, 6);
    }
    b.color(0x6e2c1e).blob({0, 0.21f, -0.02f}, {0.06f, 0.035f, 0.16f}, 0.2f, 4, 8);
    m.range[static_cast<size_t>(M::Ribcage)] = b.finish();
}
}  // namespace

void sculptBeasts(Models& m) { sculptRibcage(m); }

// --- animation -------------------------------------------------------------------------------

namespace {
struct Species {        // lengths in tiles
    Beast beast;
    Wear wear;
    float bodyY;                          // the middle of the body above the ground
    float stride, duty, lift, fold;       // distance per cycle, the share of it on the ground, how high the feet go and how far they fold
    float graze, bow, nod;                // head pitch with the nose to the ground; how neck and head share it
    float halfWidth, bones;               // for lying on the side; scale of the ribcage
};

const Species& speciesOf(Type t) {
    static const Species deer{Beast::Deer, Wear::Deer, 0.62f, 0.85f, 0.60f, 0.11f, 1.10f, 1.55f, 1.25f, 0.80f, 0.13f, 1.0f};
    static const Species wolf{Beast::Wolf, Wear::Wolf, 0.40f, 0.75f, 0.55f, 0.07f, 0.95f, 1.15f, 1.55f, 1.20f, 0.09f, 0.8f};
    static const Species lion{Beast::Lion, Wear::Lion, 0.48f, 1.00f, 0.60f, 0.08f, 0.85f, 1.00f, 1.50f, 1.20f, 0.13f, 1.15f};
    static const Species bear{Beast::Bear, Wear::Bear, 0.57f, 1.05f, 0.65f, 0.09f, 0.60f, 0.85f, 1.40f, 1.20f, 0.22f, 1.6f};
    static const Species mammoth{Beast::Mammoth, Wear::Mammoth, 1.16f, 1.70f, 0.72f, 0.16f, 0.0f, 0.16f, 0.40f, 1.00f, 0.42f, 3.0f};
    switch (t) {
        case Type::Wolf: return wolf;
        case Type::Lion: return lion;
        case Type::Bear: return bear;
        case Type::Mammoth: return mammoth;
        default: return deer;
    }
}

mat4 shift(vec3 v) { return glm::translate(mat4(1), v); }
mat4 turn(float a, vec3 axis) { return glm::rotate(mat4(1), a, axis); }
mat4 pitch(float a) { return turn(a, {1, 0, 0}); }  // positive: nose down
mat4 yawed(float a) { return turn(a, {0, 1, 0}); }
mat4 roll(float a) { return turn(a, {0, 0, 1}); }
mat4 about(vec3 p, const mat4& m) { return shift(p) * m * shift(-p); }
float ramp(float t, float from, float to) { return smooth01((t - from) / (to - from)); }

struct Memory {
    vec2 last{0};
    float phase = 0, moving = 0;
    bool placed = false, lying = false;
    int hitTick = -1000;
    float breath = 0;
    uint32_t frame = 0;
};

// Everything that varies between two pictures of the same animal.
struct Pose {
    vec3 offset{0};                       // of the body, in the animal's own frame
    float pitch = 0, roll = 0, sway = 0;
    float rear = 0;                       // standing up on the hind legs, radians
    float headPitch = 0, headYaw = 0, headRoll = 0;
    float tailWag = 0, tailLift = 0;
    float reach = 0;                      // forepaws thrown forward in a pounce
    float swipe = -1;                     // bear: 0 paw raised .. 1 paw struck down
    float tuck = 0;                       // feet drawn up in mid-leap
    float arch = 0;                       // of the back: + gathered, - stretched
    float gape = 0;                       // of the jaws
    float girth = 1;                      // a butchered body grows thin
};

enum class Gait { Walk, Trot, Gallop };

class Beasts : public Part {
    bool owns(Type t) const override { return isAnimal(t) || t == Type::Carcass; }

    void onEvent(const World& w, const Event& e) override {
        if (e.kind == Event::Hit && isAnimal(e.type)) memory_[e.target.v].hitTick = static_cast<int>(w.now());
    }

    void begin(Ctx&) override {
        if (++frame_ % 256 == 0) std::erase_if(memory_, [&](const auto& m) { return frame_ - m.second.frame > 600; });
    }

    void draw(Ctx& c, const Entity& e, vec3 at, float yaw) override {
        Memory& mem = memory_[e.id.v];
        mem.frame = frame_;
        if (e.type == Type::Carcass) carcass(c, e, at, yaw, mem);
        else alive(c, e, at, yaw, mem);
    }

    // Seeds differ per animal; `n` picks an independent number.
    static float vary(const Entity& e, uint32_t n) { return engine::hash01(e.seed * 31u + n); }
    static float sizeOf(const Entity& e) { return 0.94f + 0.12f * vary(e, 1); }

    void alive(Ctx& c, const Entity& e, vec3 at, float yaw, Memory& mem) {
        const Species& s = speciesOf(e.type);
        const bool deer = e.type == Type::Deer, mammoth = e.type == Type::Mammoth, wolf = e.type == Type::Wolf;
        const bool predator = wolf || e.type == Type::Lion || e.type == Type::Bear;
        const Anatomy& r = anatomyOf(s.beast);
        const float size = sizeOf(e) * c.loom * r.scale;     // of the sculpture
        const float now = static_cast<float>(c.w.now()) + c.alpha;
        const float t = c.time + vary(e, 2) * 40;

        // the legs are driven by the ground actually covered, so they never skate
        const vec2 here(at.x, at.z);
        const float went = mem.placed ? glm::distance(here, mem.last) : 0;
        mem.last = here;
        mem.placed = true;
        const bool moving = !(e.pos == e.prev);
        const Gait gait = (deer && e.task == Task::Flee) || (predator && (e.task == Task::Attack || e.task == Task::Flee)) ? Gait::Gallop
                          : mammoth || e.type == Type::Bear                                                              ? Gait::Walk
                                                                                                                         : Gait::Trot;
        const bool leaping = deer && gait == Gait::Gallop;
        const float stride = s.stride / r.scale * size * (gait == Gait::Gallop ? (deer ? 2.0f : 1.55f) : 1.0f);
        const float before = mem.phase;
        if (went < 1.0f) mem.phase = std::fmod(mem.phase + went / stride, 1.0f);
        mem.moving = glm::mix(mem.moving, moving ? 1.0f : 0.0f, std::min(1.0f, c.dt * 9));
        const float walk = mem.moving, p = mem.phase * kTau;

        Pose pose;
        // --- standing about
        const float rest = 1 - walk;
        const float breath = std::sin(t * (mammoth ? 1.4f : 2.6f));
        pose.offset.y = breath * 0.006f * (1 + s.bodyY) * rest;
        pose.tailWag = std::sin(t * (deer ? 1.3f : 1.8f)) * 0.25f + (deer && std::fmod(t, 3.1f) < 0.35f ? std::sin(t * 36) * 0.5f : 0);
        if (e.work == Work::Eat && e.task == Task::Idle) {
            // head down to feed, now and then up to look about
            const float cycle = std::fmod(t, 7.0f + 3 * vary(e, 3));
            const float up = ramp(cycle, 4.2f, 4.8f) * (1 - ramp(cycle, 6.4f, 7.0f));
            const float down = s.graze * (predator ? 0.55f : 1.0f) + (mammoth ? 0 : std::sin(t * 7) * 0.05f);
            pose.headPitch = glm::mix(down, mammoth ? -0.1f : -0.12f, up) * rest;
            pose.headYaw = up * std::sin(t * 1.7f) * 0.6f + (predator ? std::sin(t * 1.1f) * 0.25f * (1 - up) : 0);
            if (!mammoth) pose.pitch = 0.07f * (1 - up) * rest;
        }
        const bool asleep = e.type == Type::Bear && c.w.winter() && e.task == Task::Idle;
        if (asleep) {  // through the winter: down on its belly, breathing slowly
            pose = {};
            pose.offset.y = -0.5f * s.bodyY + std::sin(t * 1.1f) * 0.03f;
            pose.headPitch = 0.45f;
        }
        const float flick = asleep ? 1.0f : std::fmod(t + vary(e, 4) * 9, 4.3f);  // shaking off flies
        if (flick < 0.3f) pose.headRoll = std::sin(flick * 42) * (0.3f - flick) * (mammoth ? 0.3f : 0.9f);

        // wolves sing to the dark
        float howl = 0;
        if (wolf && c.night > 0.6f && e.task == Task::Idle) {
            const float cycle = std::fmod(t * 0.9f + vary(e, 5) * 17, 17.0f);
            howl = ramp(cycle, 0, 0.7f) * (1 - ramp(cycle, 2.6f, 3.4f)) * rest;
            pose.headPitch = glm::mix(pose.headPitch, -1.05f + std::sin(t * 9) * 0.02f, howl);
            pose.headYaw *= 1 - howl;
            pose.pitch = glm::mix(pose.pitch, -0.22f, howl);
            pose.offset.y -= 0.04f * howl;
            pose.gape = 0.30f * howl;
        }

        // --- on the move
        if (leaping) {
            const float air = std::max(0.0f, std::sin(p));
            pose.offset.y += (air * 0.34f - (1 - air) * 0.02f) * walk;
            pose.pitch += -0.3f * std::cos(p) * walk;
            pose.headPitch += (-0.15f + 0.2f * std::cos(p)) * walk;
            pose.tuck = air * walk;
            pose.tailLift = 1.1f * walk;
            pose.arch = -0.16f * std::cos(p) * walk;
        } else if (gait == Gait::Gallop) {
            pose.offset.y += (std::abs(std::sin(p)) * 0.1f - 0.04f) * s.bodyY * walk;
            pose.pitch += std::cos(p) * 0.12f * walk;
            pose.headPitch += -std::cos(p) * 0.08f * walk;
            pose.tailLift = 0.5f * walk;
            pose.arch = std::cos(p) * 0.20f * walk;
        } else {
            pose.offset.y += std::abs(std::sin(p * (mammoth ? 1 : 2))) * (mammoth ? 0.05f : 0.025f) * s.bodyY * walk;
            pose.headPitch += std::sin(p * 2) * (mammoth ? 0.04f : 0.07f) * walk;
            pose.tailWag += std::sin(p) * 0.3f * walk;
            if (mammoth) {
                pose.roll = std::sin(p) * 0.055f * walk;
                pose.sway = std::sin(p) * 0.05f * walk;
                pose.headYaw += std::sin(p) * 0.09f * walk;
            }
        }

        // --- the hunt: low body, head down, ears back; then the blow
        float toss = 0;
        if (e.task == Task::Attack) {
            const float low = predator && e.type != Type::Bear ? 1.0f : 0.35f;
            pose.offset.y -= 0.09f * s.bodyY * low;
            pose.headPitch += mammoth ? 0.25f : 0.3f * low + 0.08f;
            pose.tailLift += 0.25f;
            pose.tailWag += std::sin(t * 7) * 0.35f;
            if (predator) pose.gape = 0.16f;
        }
        if (e.task == Task::Menace) {
            if (e.type == Type::Bear) {                             // up on its hind legs, swaying, all teeth
                const float up = glm::clamp(1.2f - 0.5f * std::sin(t * 0.9f), 0.0f, 1.0f);
                pose.rear = 0.85f * up;
                pose.headPitch = 0.45f * up + std::sin(t * 5) * 0.06f;
                pose.headYaw = std::sin(t * 1.6f) * 0.35f;
                pose.roll = std::sin(t * 1.6f) * 0.05f;
                pose.gape = 0.42f + 0.14f * std::sin(t * 2.3f);
            } else if (mammoth) {                                   // in a tableau only: up against the light, trunk high
                const float up = 0.80f + 0.20f * std::sin(t * 0.8f);
                pose.rear = 0.50f * up;
                pose.headPitch = -0.30f - 0.12f * std::sin(t * 1.7f);
                pose.headYaw = std::sin(t * 1.1f) * 0.30f;
                pose.roll = std::sin(t * 0.9f) * 0.05f;
                toss = 0.82f + 0.12f * std::sin(t * 1.3f);
            } else {
                pose.offset.y -= (e.type == Type::Lion ? 0.2f : 0.1f) * s.bodyY;
                pose.headPitch += 0.34f;
                pose.tailWag = std::sin(t * 9) * (e.type == Type::Lion ? 0.5f : 0.15f);
                pose.gape = 0.26f + 0.16f * std::max(0.0f, std::sin(t * 2.1f));
            }
        }
        if (e.work == Work::Throw) {
            const float k = static_cast<float>(e.workTick) + c.alpha;  // blow lands on tick 8 of 16
            const float wind = ramp(k, 0, 5.5f) * (1 - ramp(k, 6, 7.8f));
            const float snap = ramp(k, 6, 8) * (1 - ramp(k, 10, 16));
            const float after = k > 8 ? std::sin((k - 8) * 1.3f) * std::exp(-(k - 8) * 0.45f) : 0;
            if (predator) pose.gape = 0.62f * std::max(wind, ramp(k, 4, 6) * (1 - ramp(k, 7, 8.2f))) + 0.12f;
            switch (e.type) {
                case Type::Wolf:
                    pose.offset += vec3(0, -0.09f * wind + 0.17f * snap, -0.16f * wind + 0.4f * snap);
                    pose.pitch += 0.18f * wind - 0.22f * snap;
                    pose.headPitch += 0.25f * wind - 0.75f * snap + after * 0.5f;
                    pose.headRoll += after * 0.9f;  // worrying at it
                    pose.reach = 0.5f * snap;
                    break;
                case Type::Lion:
                    pose.offset += vec3(0, -0.13f * wind + 0.3f * snap, -0.16f * wind + 0.42f * snap);
                    pose.pitch += 0.12f * wind - 0.4f * snap;
                    pose.headPitch += 0.2f * wind - 0.2f * snap + after * 0.4f;
                    pose.tailLift += 0.7f * wind;
                    pose.reach = snap;
                    break;
                case Type::Bear: {
                    const float up = ramp(k, 0, 6) * (1 - ramp(k, 9, 15.5f));
                    pose.rear = 0.95f * up;
                    pose.offset.z += 0.12f * snap;
                    pose.headPitch = 0.55f * up - 0.3f * wind + 0.25f * snap;
                    pose.headYaw = 0.25f * wind - 0.3f * snap;
                    pose.swipe = ramp(k, 5.8f, 8.4f);
                    pose.roll = 0.12f * wind - 0.14f * snap;
                    break;
                }
                default:  // mammoth: the head goes down, then the tusks come up
                    pose.headPitch += 0.42f * wind - 0.95f * snap + after * 0.25f;
                    pose.offset += vec3(0, -0.1f * wind + 0.08f * snap, -0.18f * wind + 0.3f * snap);
                    pose.pitch += 0.09f * wind - 0.16f * snap;
                    toss = snap;
                    break;
            }
        }

        const float hurt = (now - static_cast<float>(mem.hitTick)) / 7;
        float bright = 1;
        if (hurt >= 0 && hurt < 1) {
            const float k = std::sin(hurt * kPi);
            pose.offset += vec3(0, -0.05f, -0.09f) * (k * (mammoth ? 1.4f : 1.0f));
            pose.roll += 0.14f * k;
            pose.headPitch -= 0.35f * k;
            bright = 1 + 0.35f * (1 - hurt);
        }

        const mat4 root = place(at, yaw, size);
        const mat4 head = figure(c, e, s, pose, root, mem.phase, walk, stride / size, gait, bright, 1, {t, toss});

        if (mammoth && moving && c.dt > 0) {  // the ground shakes under every footfall
            for (int leg = 0; leg < 4; ++leg) {
                const float off = static_cast<float>(leg) * 0.25f;
                if (std::fmod(before + off, 1.0f) <= std::fmod(mem.phase + off, 1.0f)) continue;
                const bool front = leg == 1 || leg == 3;
                const vec3 sole = front ? r.fore[3] : r.hind[3], foot = apply(root, {leg < 2 ? -sole.x : sole.x, 0.02f, sole.z + 0.15f});
                dust(c, foot, 0.14f, 4);
            }
        }
        if (predator && c.night > 0.45f) glints(c, head, r, c.night);
        if (c.w.temperature() < 0) {
            mem.breath -= c.dt;
            if (c.dt > 0 && mem.breath <= 0) {
                mem.breath = (moving ? 0.7f : 2.2f) * (0.8f + 0.4f * Effects::random());
                const vec3 nose = apply(head, r.muzzle);
                const vec3 ahead = glm::normalize(vec3(head[2]));
                for (int i = 0; i < 3; ++i)
                    c.fx.spawn({.look = {nose, (mammoth ? 0.09f : 0.04f), {0.9f, 0.92f, 0.95f, 0.45f}, Puff, 0, Effects::random(), 0},
                                .velocity = ahead * (0.35f - 0.08f * static_cast<float>(i)) + vec3(0, 0.08f, 0), .drag = 1.2f,
                                .life = 0.9f + 0.2f * static_cast<float>(i), .grow = mammoth ? 0.14f : 0.07f});
            }
        }
    }

    struct Trunk { float time = 0, toss = 0; };

    // Sets every bone and hands the beast to the renderer. `root` puts the sculpture in the world; returns where the skull went.
    mat4 figure(Ctx& c, const Entity& e, const Species& s, const Pose& q, const mat4& root, float phase, float walk,
                float stride, Gait gait, float bright, float alpha, Trunk trunk, bool limp = false) {
        using namespace joint;
        const Anatomy& r = anatomyOf(s.beast);
        std::array<mat4, BoneCount> b;
        b.fill(mat4(1));

        // --- the back: hips and chest swing about the middle of it
        const vec3 mid = glm::mix(r.loins, r.withers, 0.5f), hips(0, r.hind[0].y, r.hind[0].z);
        mat4 body = shift(vec3(q.sway, 0, 0) + q.offset / r.scale) * about(mid, pitch(q.pitch) * roll(q.roll));
        if (q.rear > 0) body = about(hips, pitch(-q.rear)) * body;      // the hind feet stay planted
        const mat4 thin = about(vec3(0, mid.y, 0), glm::scale(mat4(1), {q.girth, q.girth, 1}));
        b[Loins] = body * about(mid, pitch(q.arch)) * thin;
        b[Breast] = body * about(mid, pitch(-q.arch)) * thin;

        const float bowed = q.headPitch * (q.headPitch > 0 ? s.bow : 0.5f), nodded = q.headPitch * (q.headPitch > 0 ? s.nod : 1.0f);
        b[Throat] = b[Breast] * about(r.nape, yawed(q.headYaw * 0.45f) * pitch(bowed) * roll(q.headRoll * 0.35f));
        b[Crown] = b[Throat] * about(r.poll, yawed(q.headYaw * 0.60f) * pitch(nodded - bowed) * roll(q.headRoll * 0.65f));
        b[TailA] = b[Loins] * about(r.tail[0], yawed(q.tailWag * 0.7f) * pitch(q.tailLift));
        b[TailB] = b[TailA] * about(r.tail[1], yawed(q.tailWag * 0.8f) * pitch(q.tailLift * 0.5f));

        // --- the legs. A bone lies along its own y; its x never leaves the side of the body, so nothing twists.
        const vec3 across = glm::normalize(vec3(body[0]));
        const auto lay = [](vec3 from, vec3 to, vec3 x) { return boneFrame(from, to - from, glm::cross(to - from, x), glm::distance(from, to)); };
        for (int i = 0; i < 4; ++i) {
            const bool front = i & 1, left = i >= 2;
            const vec3 side(left ? 1 : -1, 1, 1);
            // order of footfalls: walk LH LF RH RF, trot by diagonals, gallop hind pair then fore pair
            static constexpr float kOffset[3][4] = {{0.0f, 0.25f, 0.5f, 0.75f}, {0.5f, 0.0f, 0.0f, 0.5f}, {0.0f, 0.5f, 0.1f, 0.62f}};
            const float duty = gait == Gait::Gallop ? 0.38f : gait == Gait::Trot ? s.duty * 0.85f : s.duty;
            const float u = std::fmod(phase + kOffset[static_cast<int>(gait)][i], 1.0f);
            float z = 0, lift = 0;
            if (u < duty) z = 0.5f - u / duty;
            else {
                const float k = (u - duty) / (1 - duty);
                z = -0.5f + smooth01(k);
                lift = std::sin(k * kPi);
            }
            const std::array<vec3, 4>& J = front ? r.fore : r.hind;
            const vec3 A = J[0] * side, B = J[1] * side, C = J[2] * side, D = J[3] * side, shank = C - D;
            const float drop = A.y, travel = std::min(stride * duty, drop * 0.95f), upper = glm::distance(A, B) * 1.01f, lower = glm::distance(B, C) * 1.01f;
            const vec3 at = apply(b[front ? Breast : Loins], A);

            // the foot on the ground, its shank tipping forward behind the body and folding as it swings
            vec3 sole = D + vec3(q.sway * 0.3f, lift * s.lift / r.scale * walk + q.tuck * 0.30f, z * travel * walk + q.tuck * (front ? 0.10f : -0.22f));
            const float tip = std::max(-z * travel / drop, 0.0f) * 0.7f * walk + lift * s.fold * walk + q.tuck * (front ? 1.2f : 0.7f);
            vec3 ankle = sole + vec3(pitch(tip) * vec4(shank, 0));
            // or in the air: the paws of a leap, a bear on its hind legs, a body on its side
            float aloft = 0;
            vec3 reach = sole;
            if (front && q.reach > 0) reach = at + vec3(side.x * 0.05f, -0.45f, 0.85f) * drop, aloft = q.reach;
            if (front && q.rear > 0) {
                reach = at + vec3(side.x * 0.13f, -0.40f, 0.50f) * drop;
                if (left && q.swipe >= 0)       // one paw goes back and high, then raking down across
                    reach = at + glm::mix(vec3(0.75f, 0.58f, 0.0f), vec3(-0.44f, -0.58f, 0.75f), q.swipe) * drop;
                aloft = std::min(q.rear / 0.80f, 1.0f);
            }
            if (limp) reach = apply(body, {A.x, A.y - drop * (0.93f - 0.05f * static_cast<float>(i)), A.z + (front ? 0.14f : -0.12f) * drop}), aloft = 1;
            if (aloft > 0) {
                const vec3 way = glm::normalize(reach - at);
                ankle = glm::mix(ankle, reach - way * glm::length(shank), aloft);
                sole = glm::mix(sole, reach, aloft);
            }

            const vec3 knee = bend(at, ankle, upper, lower, vec3(0, 0, front && !r.pillars ? -1.0f : 1.0f));
            const vec3 end = knee + glm::normalize(ankle - knee) * lower;
            const auto L = static_cast<size_t>(left);
            const vec3 X(1, 0, 0);
            b[static_cast<size_t>(front ? UpperForeR : UpperHindR) + L] = lay(at, knee, across) * glm::inverse(lay(A, B, X));
            b[static_cast<size_t>(front ? LowerForeR : LowerHindR) + L] = lay(knee, end, across) * glm::inverse(lay(B, C, X));
            if (!r.pillars) b[static_cast<size_t>(front ? ForeFootR : HindFootR) + L] = lay(end, end + glm::normalize(sole - ankle) * glm::length(shank), across) * glm::inverse(lay(C, D, X));
        }

        if (r.pillars) hang(b, r, root, q, trunk, phase * kTau, walk, e.task == Task::Idle && e.type == Type::Mammoth, limp);
        else b[Jaw] = b[Crown] * about(r.hinge, pitch(q.gape));

        Person p{};
        for (size_t i = 0; i < b.size(); ++i) {
            const mat4 m = glm::transpose(root * b[i]);
            for (size_t k = 0; k < 3; ++k) p.bone[i * 3 + k] = m[static_cast<glm::length_t>(k)];
        }
        const float tone = 0.88f + 0.24f * vary(e, 8), warm = (vary(e, 9) - 0.5f) * 0.12f;
        for (vec4& d : p.dye) d = vec4(1);
        p.dye[static_cast<size_t>(Stuff::Fur)] = vec4(vec3(1 + warm, 1, 1 - warm) * tone, 1);
        p.params = {static_cast<float>(e.seed % 64), alpha, 0, 0};
        p.origin = {vec3(root[3]), vary(e, 10)};
        p.look = {0, 0, 0, bright};
        p.level = c.out.frame.right.w > kPortraitPixels ? 2 : c.out.frame.right.w > 105 ? 1 : 0;
        p.wear(s.wear);
        if (s.beast == Beast::Deer && !(bull(e) && c.w.winter())) p.wear(bull(e) ? Wear::Antlers : Wear::Spikes);      // bulls shed theirs when the rut is over, cows keep them until spring
        c.out.people.push_back(p);
        return root * b[Crown];
    }

    static bool bull(const Entity& e) { return vary(e, 7) < 0.45f; }

    // Five bones hung from the face, each bending a little further than the last.
    static void hang(std::array<mat4, BoneCount>& b, const Anatomy& r, const mat4& root, const Pose& q, Trunk trunk, float p, float walk, bool feeding, bool limp) {
        using namespace joint;
        constexpr int kBones[] = {TrunkA, TrunkB, TrunkC, TrunkD, TrunkE};
        const float t = trunk.time;
        // now and then a mouthful is curled up to the mouth
        const float cycle = std::fmod(t, 6.0f);
        const float mouthful = feeding ? ramp(cycle, 2.6f, 3.6f) * (1 - ramp(cycle, 4.4f, 5.4f)) : 0;
        const float scale = glm::length(vec3(root[0])), floor = root[3].y + 0.07f;
        const vec3 down = glm::normalize(glm::inverse(glm::mat3(root)) * vec3(0, -1, 0)), side(1, 0, 0), ahead(0, 0, 1);
        vec3 at = apply(b[Crown], r.trunk[0]);
        for (size_t i = 0; i < 5; ++i) {
            const float f = static_cast<float>(i);
            // angle from straight down, positive swings forward
            float a = 0.32f - 0.13f * f + 0.16f * std::max(0.0f, f - 2.5f) * 2.2f - q.headPitch * 0.35f;
            a = glm::mix(a, 0.15f - 0.55f * f, mouthful);
            a = glm::mix(a, 1.1f + 0.45f * f, trunk.toss);
            a += std::sin(t * 1.6f - f * 0.8f) * 0.11f * f * 0.5f * (1 - trunk.toss) + std::sin(p * 2 - f * 0.9f) * 0.1f * walk;
            const float wag = std::sin(t * 0.9f - f * 0.6f) * 0.07f * f + std::sin(p - f * 0.7f) * 0.12f * walk;
            vec3 dir = glm::normalize(down * std::cos(a) + ahead * std::sin(a) + side * wag);
            if (limp) dir = glm::normalize(ahead * 0.6f + down * (1.0f - 0.2f * f));
            const vec3 A = r.trunk[i], B = r.trunk[i + 1];
            const float len = glm::distance(A, B);
            vec3 next = at + dir * len;
            if (const float under = floor - apply(root, next).y; under > 0) next = at + glm::normalize(next - down * under / scale + ahead * 0.3f * len - at) * len;
            const auto lay = [&](vec3 from, vec3 to) { return boneFrame(from, to - from, glm::cross(to - from, side), glm::distance(from, to)); };
            b[static_cast<size_t>(kBones[i])] = lay(at, next) * glm::inverse(lay(A, B));
            at = next;
        }
    }

    static void dust(Ctx& c, vec3 at, float size, int n) {
        for (int i = 0; i < n; ++i) {
            const float a = Effects::random(0, kTau);
            const vec3 d(std::cos(a), 0, std::sin(a));
            const vec4 color = c.snow > 0.5f ? vec4(0.86f, 0.88f, 0.92f, 0.7f) : vec4(0.55f, 0.43f, 0.28f, 0.65f);
            c.fx.spawn({.look = {at + d * size, size * Effects::random(0.5f, 0.9f), color, Puff, a, Effects::random(), 0},
                        .velocity = d * 0.5f + vec3(0, Effects::random(0.15f, 0.4f), 0), .drag = 2.5f, .life = Effects::random(0.6f, 1.0f),
                        .grow = size * 0.8f});
        }
    }

    // Eyes catching the light in the dark: shown only when the face is turned our way.
    static void glints(Ctx& c, const mat4& head, const Anatomy& r, float night) {
        const vec3 toEye = -Camera::forward();
        if (glm::dot(glm::normalize(vec3(head[2])), toEye) < 0.05f) return;
        for (float side : {-1.0f, 1.0f}) {
            const vec3 at = apply(head, {r.eye.x * side, r.eye.y, r.eye.z}) + toEye * 0.07f;
            c.out.particles.push_back({at, 0.02f, {0.75f, 0.7f, 0.2f, smooth01((night - 0.45f) * 3)}, Spark, 0, 0.5f, 0});
        }
    }

    void carcass(Ctx& c, const Entity& e, vec3 at, float yaw, Memory& mem) {
        const Species& s = speciesOf(e.was);
        const float size = sizeOf(e);
        const float age = static_cast<float>(c.w.now() - e.born) + c.alpha;
        const float k = glm::clamp(age / 14, 0.0f, 1.0f);
        // topples slowly, then faster, and bounces once
        const float bounce = age > 14 && age < 22 ? std::sin((age - 14) / 8 * kPi) * 0.1f : 0;
        const float fall = k * k * 1.5f - bounce;
        const float flop = vary(e, 6) < 0.5f ? 1.0f : -1.0f;
        const float left = static_cast<float>(e.amount) / static_cast<float>(std::max(1, def(e.was).amount));
        const float flesh = smooth01((left - 0.53f) / 0.04f);  // a brief change, dithering looks poor held still

        // the hide goes over about the feet; slide back so the beast still lies where it died
        const float grain = anatomyOf(s.beast).scale;
        const mat4 root = place(at, yaw, size * grain) * shift(vec3(-flop * s.bodyY * 0.8f * std::sin(fall), s.halfWidth * std::sin(fall) * 0.8f, 0) / grain) *
                          roll(-flop * fall);
        const vec2 spot(at.x, at.z);
        const float scale = s.bones * size;

        const float stain = smooth01((age - 10) / 60);
        for (int i = 0; i < 3; ++i) {
            const vec2 o(vary(e, 10 + i) - 0.5f, vary(e, 20 + i) - 0.5f);
            const vec2 p = spot + o * 0.45f * scale;
            c.out.decals.push_back({{p.x, c.ground(p) + 0.02f, p.y}, (0.24f + 0.1f * vary(e, 30 + i)) * scale * (0.5f + 0.5f * stain),
                                    {0.17f, 0.045f, 0.025f, 0.6f * stain}, Puff, vary(e, 40 + i) * kTau, vary(e, 50 + i), 1});
        }

        if (flesh > 0.01f) {
            Pose q;
            q.headPitch = e.was == Type::Mammoth ? -0.15f * k : 0.25f * k;
            q.headYaw = flop * 0.3f * k;
            q.tailLift = 0.3f;
            // a shrinking body, darker as it is cut up
            const float bright = 1 - 0.3f * (1 - left);
            q.girth = 0.75f + 0.25f * smooth01((left - 0.55f) / 0.45f);
            figure(c, e, s, q, root, 0, 0, s.stride / grain, Gait::Walk, bright, flesh, {}, k > 0.4f);
        }
        if (flesh < 0.99f)
            c.out.add(M::Ribcage, instance(place(at, yaw, scale), {1, 1, 1, 1 - flesh}));

        const bool down = age >= 14;
        if (down && !mem.lying && age < 24) dust(c, at + vec3(0, 0.05f, 0), 0.14f * std::sqrt(scale), 8);
        mem.lying = down;

        if (age > 200 && c.snow < 0.5f)
            for (int i = 0; i < 5; ++i) {
                const float f = static_cast<float>(i);
                const float a = c.time * (2.1f + 0.5f * f) * (i % 2 ? 1.0f : -1.0f) + f * 1.3f;
                const float r = (0.16f + 0.05f * f) * std::sqrt(scale);
                const vec3 fly = at + vec3(std::cos(a) * r, 0.28f * std::sqrt(scale) + 0.1f * std::sin(a * 2.3f + f), std::sin(a) * r);
                c.out.particles.push_back({fly, 0.016f, {0.03f, 0.025f, 0.02f, 0.9f}, Puff, a, 0.2f * f, 0});
            }
    }

    std::unordered_map<uint32_t, Memory> memory_;
    uint32_t frame_ = 0;
};
}  // namespace
std::unique_ptr<Part> makeBeasts() { return std::make_unique<Beasts>(); }
}  // namespace game
