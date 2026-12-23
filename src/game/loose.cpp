// Whatever moves by itself: spears in the air and stuck in the ground, boulders at rest and on their way down.
#include <algorithm>
#include <cmath>
#include <glm/gtc/quaternion.hpp>
#include <unordered_map>
#include "game/parts.h"

namespace game {
using namespace sim;
using glm::vec2, glm::vec3, glm::vec4, glm::mat4;

namespace {

constexpr float kSpearTip = 0.8f;       // from the hand to the point

vec3 upright(Vec3 v) { return {v.x.toFloat(), v.z.toFloat(), v.y.toFloat()}; }

class Loose : public Part {
public:
    bool owns(Type t) const override { return t == Type::Boulder; }

    void onEvent(const World&, const Event& e) override {
        if (e.kind == Event::Bump || e.kind == Event::Missed) knocks_.push_back(e);
    }

    void begin(Ctx& c) override {
        carried_.clear();
        for (const Body& b : c.w.bodies()) {
            if (b.kind == Body::Ball) { carried_[b.tag] = &b; continue; }
            const vec3 way = glm::normalize(upright(b.speed) + vec3(0, 1e-4f, 0));
            vec3 tip = glm::mix(upright(b.was), upright(b.at), c.alpha);
            if (!c.seen({tip.x, tip.z})) continue;
            mat4 at = frameAt(tip - way * (kSpearTip - (b.asleep ? 0.10f : 0.0f)), way);
            if (b.asleep) {                                         // it hums for a moment where it struck
                const float age = (static_cast<float>(b.still) + c.alpha) / kTicksPerSecond;
                const float hum = 0.10f * std::exp(-5 * age) * std::sin(age * 55);
                at = glm::translate(at, vec3(0, kSpearTip, 0)) * glm::rotate(mat4(1), hum, vec3(1, 0, 0)) * glm::translate(mat4(1), vec3(0, -kSpearTip, 0));
            }
            c.out.add(M::Spear, instance(glm::scale(at, vec3(1.04f))));
        }
        for (const Event& e : knocks_) if (c.seen({e.at.x.toFloat(), e.at.y.toFloat()})) dust(c, e);
        knocks_.clear();
        std::erase_if(turned_, [&](const auto& t) { return !c.w.find(Id{t.first}); });
    }

    void draw(Ctx& c, const Entity& e, vec3 ground, float) override {
        const auto found = carried_.find(e.id.v);
        if (found == carried_.end()) return;
        const Body& b = *found->second;
        const float r = b.radius.toFloat();
        const vec3 at = glm::mix(upright(b.was), upright(b.at), c.alpha);
        auto [mem, fresh] = turned_.try_emplace(e.id.v);
        Memory& m = mem->second;
        if (fresh) {
            m.turn = glm::angleAxis(engine::hash01(e.seed) * 6.28f, glm::normalize(vec3(engine::hash01(e.seed + 8) - 0.5f, 0.7f, engine::hash01(e.seed + 9) - 0.5f)));
            m.at = at;
        }
        // It turns by as much as it has travelled.
        const vec2 went(at.x - m.at.x, at.z - m.at.z);
        if (const float d = glm::length(went); d > 1e-5f && d < 3) m.turn = glm::normalize(glm::angleAxis(d / r, vec3(went.y, 0, -went.x) / d) * m.turn);
        m.at = at;

        // Somebody has their shoulder to it: it rocks before it goes.
        glm::quat turn = m.turn;
        if (b.asleep && e.progress > 0) {
            const vec2 dir(e.fallDir.x.toFloat(), e.fallDir.y.toFloat());
            const float k = static_cast<float>(e.progress) / kHeave;
            turn = glm::angleAxis(0.16f * k * k + 0.05f * k * std::sin(c.time * 6), vec3(dir.y, 0, -dir.x)) * turn;
        }
        c.out.add(M::RoundStone, instance(glm::translate(mat4(1), at) * glm::mat4_cast(turn) * glm::scale(mat4(1), vec3(2 * r))));

        const vec3 v = upright(b.speed);
        const float speed = glm::length(v);
        if (b.asleep || speed < 1.4f || c.dt <= 0) return;
        const bool wet = ground.y < -0.05f, low = at.y - r < ground.y + 0.1f;
        if (!low || Effects::random() > c.dt * speed * 7) return;
        const vec3 heel(at.x + Effects::random(-r, r) * 0.6f, std::max(ground.y, 0.0f) + 0.07f, at.z + Effects::random(-r, r) * 0.6f);
        if (wet)
            c.fx.spawn({.look = {heel, 0.05f, {0.82f, 0.9f, 0.9f, 0.9f}, Drop, 0, Effects::random(), 0},
                        .velocity = v * 0.3f + vec3(Effects::random(-0.8f, 0.8f), Effects::random(1, 2.4f), Effects::random(-0.8f, 0.8f)), .gravity = 6, .life = 0.7f});
        else {
            c.fx.spawn({.look = {heel, Effects::random(0.10f, 0.2f), dirt(c), Puff, Effects::random() * 6.28f, Effects::random(), 0},
                        .velocity = v * 0.12f + vec3(0, Effects::random(0.2f, 0.6f), 0), .drag = 2, .life = Effects::random(0.7f, 1.4f), .grow = 0.3f});
            clods(c, heel, v * 0.35f, 1, 0.04f);
        }
    }

private:
    struct Memory { glm::quat turn; vec3 at{0}; };

    static vec4 dirt(const Ctx& c) { return glm::mix(vec4(0.55f, 0.47f, 0.35f, 0.42f), vec4(0.86f, 0.89f, 0.93f, 0.55f), c.snow); }

    static void clods(Ctx& c, vec3 at, vec3 way, int n, float size) {
        for (int i = 0; i < n; ++i)
            c.fx.spawn({.look = {at, size * Effects::random(0.6f, 1.5f), glm::mix(vec4(0.24f, 0.19f, 0.13f, 1), vec4(0.85f, 0.88f, 0.92f, 1), c.snow * 0.7f), Chip, Effects::random() * 6.28f, Effects::random(), 0},
                        .velocity = way + vec3(Effects::random(-1.1f, 1.1f), Effects::random(0.8f, 2.4f), Effects::random(-1.1f, 1.1f)),
                        .gravity = 7, .life = Effects::random(1.0f, 2.2f), .spin = Effects::random(-9, 9), .settle = true});
    }

    static void dust(Ctx& c, const Event& e) {
        const vec2 p(e.at.x.toFloat(), e.at.y.toFloat());
        const vec3 at(p.x, std::max(c.ground(p), 0.0f) + 0.08f, p.y);
        if (e.kind == Event::Missed) {
            if (e.type == Type::None) clods(c, at, vec3(0), 3, 0.022f);
            return;
        }
        const int n = std::min(3 + e.value / 6, 16);
        clods(c, at, vec3(0, 0.4f, 0), n, 0.05f);
        for (int i = 0; i < n; ++i)
            c.fx.spawn({.look = {at, Effects::random(0.1f, 0.22f), dirt(c), Puff, Effects::random() * 6.28f, Effects::random(), 0},
                        .velocity = {Effects::random(-1.2f, 1.2f), Effects::random(0.2f, 0.9f), Effects::random(-1.2f, 1.2f)}, .drag = 2.4f, .life = Effects::random(0.7f, 1.5f), .grow = 0.35f});
    }

    static mat4 frameAt(vec3 at, vec3 y) {
        vec3 z = std::abs(y.y) > 0.99f ? vec3(1, 0, 0) : vec3(0, 1, 0);
        z = glm::normalize(z - y * glm::dot(z, y));
        return mat4(vec4(glm::cross(y, z), 0), vec4(y, 0), vec4(z, 0), vec4(at, 1));
    }

    std::unordered_map<uint32_t, const Body*> carried_;
    std::unordered_map<uint32_t, Memory> turned_;
    std::vector<Event> knocks_;
};

}  // namespace

std::unique_ptr<Part> makeLoose() { return std::make_unique<Loose>(); }

}  // namespace game
