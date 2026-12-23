#include "game/parts.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace game {
using namespace sim;
using glm::mat4, glm::vec2, glm::vec3, glm::vec4;

Models buildModels() {
    Models m;
    sculptPeople(m);
    sculptBeasts(m);
    sculptNature(m);
    sculptCamp(m);
    return m;
}

vec3 tribeColor(int player) {
    switch (player) {
        case 1: return {0.50f, 0.185f, 0.105f};   // red ochre
        case 2: return {0.150f, 0.260f, 0.360f};   // woad blue
        default: return {0.60f, 0.52f, 0.40f};
    }
}

// --- helpers ---------------------------------------------------------------------------------

mat4 place(vec3 at, float yaw, float scale) {
    const mat4 m = glm::rotate(glm::translate(mat4(1), at), yaw, vec3(0, 1, 0));
    return glm::scale(m, vec3(scale));
}

mat4 segment(vec3 from, vec3 to, float thickness, vec3 front) {
    const vec3 d = to - from;
    const float len = std::max(glm::length(d), 1e-4f);
    const vec3 y = d / len;
    if (std::abs(glm::dot(y, front)) > 0.98f) front = std::abs(y.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const vec3 x = glm::normalize(glm::cross(y, front)), z = glm::cross(x, y);
    return mat4(vec4(x * thickness, 0), vec4(d, 0), vec4(z * thickness, 0), vec4(from, 1));
}

vec3 bend(vec3 root, vec3 tip, float upper, float lower, vec3 pole) {
    const vec3 d = tip - root;
    const float len = glm::clamp(glm::length(d), 1e-3f, (upper + lower) * 0.999f);
    const vec3 dir = glm::length(d) < 1e-4f ? vec3(0, -1, 0) : glm::normalize(d);
    const float a = (upper * upper - lower * lower + len * len) / (2 * len);
    const float h = std::sqrt(std::max(upper * upper - a * a, 0.0f));
    vec3 side = pole - dir * glm::dot(pole, dir);
    side = glm::length(side) < 1e-4f ? vec3(0) : glm::normalize(side);
    return root + dir * a + side * h;
}

float Effects::random() {
    static Rng rng(0xC0FFEE);
    return static_cast<float>(rng.next() & 0xFFFFFF) / 16777216.0f;
}

void Effects::spawn(const Spec& s) {
    if (live_.size() < 4000) live_.push_back({s, 0});
}

void Effects::update(float dt, const std::function<float(vec2)>& ground) {
    for (Live& p : live_) {
        p.age += dt;
        Spec& s = p.s;
        s.velocity.y -= s.gravity * dt;
        s.velocity *= std::max(0.0f, 1 - s.drag * dt);
        s.look.pos += s.velocity * dt;
        s.look.size = std::max(0.0f, s.look.size + s.grow * dt);
        s.look.rotation += s.spin * dt;
        if (!s.settle || s.gravity == 0) continue;
        const vec2 q(s.look.pos.x, s.look.pos.z);
        const float land = ground(q), floor = std::max(land, 0.0f) + 0.025f;
        if (s.look.pos.y >= floor) continue;
        s.look.pos.y = floor;
        const vec3 n = glm::normalize(vec3(land - ground(q + vec2(0.1f, 0)), 0.1f, land - ground(q + vec2(0, 0.1f))));
        const float into = -glm::dot(s.velocity, n);
        if (into > 0) s.velocity = (s.velocity + n * into) * 0.55f + n * (into * (land < 0 ? 0.0f : 0.3f));
        s.spin *= 0.6f;
        if (glm::dot(s.velocity, s.velocity) < 0.03f) s.velocity = vec3(0), s.gravity = s.spin = 0;
    }
    std::erase_if(live_, [](const Live& p) { return p.age >= p.s.life; });
}

void Effects::draw(std::vector<Particle>& out) const {
    for (const Live& p : live_) {
        Particle q = p.s.look;
        const float t = p.age / p.s.life;
        q.color.a *= std::min(1.0f, t * 12) * std::min(1.0f, (1 - t) * 2.5f);
        out.push_back(q);
    }
}

// --- the scene -------------------------------------------------------------------------------

struct Scene::Impl {
    std::vector<std::unique_ptr<Part>> parts;
    Effects fx;
    std::vector<uint8_t> wear;
    std::vector<float> wearExact;
    float time = 0;
    float snow = 0;

    Part* owner(Type t) {
        for (auto& p : parts)
            if (p->owns(t)) return p.get();
        return nullptr;
    }
};

Scene::Scene(const World&, const Models& m) : impl_(std::make_unique<Impl>()) {
    impl_->parts.push_back(makePeople(m));
    impl_->parts.push_back(makeBeasts());
    impl_->parts.push_back(makeNature());
    impl_->parts.push_back(makeLoose());
    impl_->parts.push_back(makeCamp());
    impl_->wear.assign(static_cast<size_t>(Map::N) * Map::N, 0);
    impl_->wearExact.assign(impl_->wear.size(), 0);
}
Scene::~Scene() = default;

const std::vector<uint8_t>& Scene::wear() const { return impl_->wear; }

void Scene::restoreWear(const std::vector<uint8_t>& wear) {
    if (wear.size() != impl_->wear.size()) return;
    impl_->wear = wear;
    impl_->wearExact.assign(wear.begin(), wear.end());
}

void Scene::onEvents(const World& w) {
    for (const Event& e : w.events())
        for (auto& p : impl_->parts) p->onEvent(w, e);
    // Feet write their own map: grass wears down where the tribe walks and slowly grows back.
    for (const Entity& e : w.entities())
        if (isHuman(e.type) && !(e.pos == e.prev)) {
            float& v = impl_->wearExact[static_cast<size_t>(Map::idx(tileOf(e.pos)))];
            v = std::min(v + 1.1f, 255.0f);
        }
    if (w.now() % 40 == 0)
        for (size_t i = 0; i < impl_->wear.size(); ++i) {
            impl_->wearExact[i] *= 0.9985f;
            impl_->wear[i] = static_cast<uint8_t>(impl_->wearExact[i]);
        }
}

float Scene::height(const World& w, vec2 p) const {
    const Map& m = w.map();
    const float x = glm::clamp(p.x, 0.0f, Map::N - 0.01f), y = glm::clamp(p.y, 0.0f, Map::N - 0.01f);
    const int xi = static_cast<int>(x), yi = static_cast<int>(y);
    const float fx = x - static_cast<float>(xi), fy = y - static_cast<float>(yi);
    auto v = [&](int a, int b) { return m.vertex(xi + a, yi + b).toFloat(); };
    return glm::mix(glm::mix(v(0, 0), v(1, 0), fx), glm::mix(v(0, 1), v(1, 1), fx), fy);
}

void Scene::build(const World& w, const Camera& cam, const ViewState& view, float alpha, float dt, DrawList& out) {
    Impl& s = *impl_;
    s.time += dt;
    for (auto& m : out.meshes) m.clear();
    out.people.clear();
    out.decals.clear();
    out.particles.clear();

    // --- light of the hour
    const float hour = (static_cast<float>(w.dayTick()) + alpha) / kDayTicks;       // 0 midnight, 0.5 noon
    const float sunUp = std::sin((hour - 0.22f) / 0.56f * glm::pi<float>());        // > 0 between dawn and dusk
    const float day = smooth01(sunUp * 3.0f + 0.35f);
    const float gold = smooth01(1 - std::abs(sunUp - 0.12f) * 3.2f);                // dawn and dusk glow
    s.snow += ((w.winter() ? 1.0f : 0.0f) - s.snow) * std::min(1.0f, dt * 0.05f);
    if (s.time < 1) s.snow = w.winter() ? 1.0f : 0.0f;

    FrameUniforms& f = out.frame;
    f = {};
    f.viewProj = cam.viewProj();
    // The light always falls from the upper left of the picture, as an illustrator would have it.
    const float low = glm::mix(0.42f, 0.86f, glm::clamp(sunUp, 0.0f, 1.0f));
    f.sunDir = vec4(glm::normalize(vec3(-0.25f, low, 0.75f)), s.time);
    const vec3 noon(1.06f, 0.96f, 0.82f), dusk(1.45f, 0.72f, 0.32f), moon(0.24f, 0.33f, 0.52f);
    const vec3 cold = glm::mix(vec3(1), vec3(0.90f, 0.97f, 1.08f), s.snow);
    f.sunColor = vec4(glm::mix(moon, glm::mix(noon, dusk, gold), day) * cold, 1 - day);
    f.ambient = vec4(glm::mix(vec3(0.10f, 0.13f, 0.21f), glm::mix(vec3(0.27f, 0.30f, 0.36f), vec3(0.27f, 0.26f, 0.35f), gold), day), s.snow);
    f.right = vec4(Camera::right(), cam.pixelsPerUnit());
    f.up = vec4(Camera::up(), std::floor(s.time * 5));
    f.screen = vec4(cam.screen, Map::N, 0);

    // --- shadow camera: a box around the visible ground, snapped to texels so shadows do not crawl
    const ViewState::Portrait& pose = view.portrait;
    const float r = pose.height > 0 ? pose.height * 1.15f + 0.6f : std::sqrt(std::pow(cam.height * cam.screen.x / cam.screen.y / 2, 2.0f) + cam.height * cam.height) + 4;
    vec3 focus = cam.focus();
    if (pose.height > 0) {
        const vec3 back(std::sin(pose.yaw) * std::cos(pose.pitch), std::sin(pose.pitch), std::cos(pose.yaw) * std::cos(pose.pitch));
        const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), back)), up = glm::cross(back, side);
        focus = vec3(cam.target.x, height(w, cam.target) + pose.lift, cam.target.y);
        const float half = pose.height / 2, wide = half * cam.screen.x / cam.screen.y;
        f.viewProj = glm::ortho(-wide, wide, -half, half, 38.2f, 158.2f)      // nothing in front of the sitter
                    * glm::lookAt(focus + back * 40.0f, focus, up);
        f.right = vec4(side, cam.screen.y / pose.height);
        f.up = vec4(up, f.up.w);
        f.sunDir = vec4(glm::normalize(-side * 0.80f + vec3(0, 0.62f, 0) + back * 0.42f), s.time);
    }
    const vec3 L(f.sunDir);
    mat4 lv = glm::lookAt(L * 60.0f, vec3(0), vec3(0, 1, 0));
    vec3 c = vec3(lv * vec4(focus, 1));
    const float texel = 2 * r / 2048;
    c.x = std::floor(c.x / texel) * texel;
    c.y = std::floor(c.y / texel) * texel;
    f.shadowProj = glm::ortho(c.x - r, c.x + r, c.y - r, c.y + r, -c.z - r * 1.6f, -c.z + r * 1.6f) * lv;

    Ctx ctx{w, cam, view, out, s.fx, alpha, dt, s.time, 1 - day, s.snow, s.wear, {}, {}, {}};
    ctx.ground = [&](vec2 p) { return height(w, p); };
    const vec2 half(cam.height / 2 * cam.screen.x / cam.screen.y, cam.height / 2);
    ctx.onScreen = [&, half](vec3 p, float rad) {
        const vec3 d = p - cam.focus();
        return std::abs(glm::dot(d, Camera::right())) < half.x + rad && std::abs(glm::dot(d, Camera::up())) < half.y + rad;
    };
    ctx.seen = [&](vec2 p) {
        const Tile t{static_cast<int>(p.x), static_cast<int>(p.y)};
        return view.revealAll || (Map::inside(t) && w.visible(view.player, t));
    };

    for (auto& p : s.parts) p->begin(ctx);
    for (const Entity& e : w.entities()) {
        if (e.type == Type::None || view.lineUp) continue;
        const vec2 p = glm::mix(vec2(e.prev.x.toFloat(), e.prev.y.toFloat()), vec2(e.pos.x.toFloat(), e.pos.y.toFloat()), alpha);
        const vec3 at(p.x, height(w, p), p.y);
        if (!ctx.onScreen(at, isBuilding(e.type) ? 5.0f : e.type == Type::Tree ? 3.0f + 3.6f * treeSize(e.seed) * treeTall(e.seed) : 3.0f)) continue;
        if (!view.revealAll) {
            const Tile t = tileOf(e.pos);
            const bool moves = isMobile(e.type) || e.type == Type::Carcass;
            if (!w.explored(view.player, t) || (moves && e.owner != view.player && !w.visible(view.player, t))) continue;
        }
        if (Part* part = s.owner(e.type)) part->draw(ctx, e, at, std::atan2(e.facing.x.toFloat(), e.facing.y.toFloat()));
    }

    // --- markers
    auto ring = [&](const Entity& e, vec4 color, float grow) {
        const vec2 p = glm::mix(vec2(e.prev.x.toFloat(), e.prev.y.toFloat()), vec2(e.pos.x.toFloat(), e.pos.y.toFloat()), alpha);
        const float size = isBuilding(e.type) ? static_cast<float>(def(e.type).footprint) * 0.68f : def(e.type).radius.toFloat() + 0.18f;
        out.decals.push_back({{p.x, std::max(height(w, p), 0.0f) + 0.05f, p.y}, size * grow, color, Ring, 0,
                              static_cast<float>(e.seed & 255) / 255.0f, 1});
    };
    for (Id id : view.selected)
        if (const Entity* e = w.find(id)) ring(*e, {0.97f, 0.90f, 0.74f, 0.95f}, 1);
    if (const Entity* e = w.find(view.hovered)) ring(*e, {0.97f, 0.90f, 0.74f, 0.4f}, 1.06f);
    if (view.orderAge < 0.6f) {
        const float t = view.orderAge / 0.6f;
        const vec4 color = view.orderHostile ? vec4(0.75f, 0.12f, 0.06f, 1 - t) : vec4(0.97f, 0.88f, 0.66f, 1 - t);
        out.decals.push_back({view.orderAt + vec3(0, 0.06f, 0), 0.75f - 0.5f * t, color, Ring, t * 2, 0.3f, 1});
    }
    s.fx.update(dt, ctx.ground);
    s.fx.draw(out.particles);
}

}  // namespace game
