#include "engine/hands.h"
#include "game/palette.h"
#include "game/parts.h"
#include "game/soil.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace game {
using namespace sim;
using glm::mat4, glm::vec2, glm::vec3, glm::vec4;

Models buildModels(Fine fine) {
    Models m;
    m.figures = sculptFigures(fine);
    sculptCamp(m);
    sculptWorks(m);
    sculptLandmarks(m);
    constexpr void (*sculptors[])(Models&) = {sculptGear, sculptNature, sculptProps};
    std::array<Models, std::size(sculptors)> made;
    engine::manyHands(made.size(), [&](size_t i) { sculptors[i](made[i]); });
    for (const Models& one : made) {
        const uint32_t moved = m.builder.append(one.builder);
        for (size_t i = 0; i < m.range.size(); ++i) if (one.range[i].count) m.range[i] = {one.range[i].first + moved, one.range[i].count};
    }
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
    float time = 0;
    float snow = 0, gloom = 0;
    palette::Year year{};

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
    impl_->parts.push_back(makeLandmarks());
}
Scene::~Scene() = default;

void Scene::onEvents(const World& w) {
    for (const Event& e : w.events())
        for (auto& p : impl_->parts) p->onEvent(w, e);
}

float Scene::height(const World& w, vec2 p) const { return landAt(w, p); }

float Scene::level(const World& w, vec2 p) const {
    float sum = 0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x) sum += std::max(height(w, p + vec2(x, y) * 1.5f), 0.0f);
    return std::max(sum / 25 - 1.5f, 0.0f);
}

void Scene::build(const World& w, const Camera& cam, const ViewState& view, float alpha, float dt, DrawList& out) {
    Impl& s = *impl_;
    s.time += dt;
    for (auto& m : out.meshes) m.clear();
    out.people.clear();
    out.decals.clear();
    out.particles.clear();
    out.stage = nullptr;

    // --- light of the hour
    const float hour = (static_cast<float>(w.dayTick()) + alpha) / kDayTicks;       // 0 midnight, 0.5 noon
    const palette::Sky sky = palette::sky(static_cast<float>(w.country().latitude), static_cast<float>(w.day() % 6) + hour, hour);
    const float day = smooth01((sky.up + 4) / 12);
    s.snow += ((w.winter() ? 1.0f : 0.0f) - s.snow) * std::min(1.0f, dt * 0.05f);
    if (s.time < 1) s.snow = w.winter() ? 1.0f : 0.0f;

    FrameUniforms& f = out.frame;
    f = {};
    f.viewProj = cam.viewProj();
    // The sun travels: up on the left at dawn, behind the left shoulder of the picture at noon, down behind the land at dusk,
    // so that evening shadows reach towards the eye. It never stands high: this is the north in an ice age, and in winter it
    // hardly clears the hills. By night the moon drifts back the same way, so the light never jumps.
    const vec3 across = Camera::right(), away = glm::normalize(vec3(Camera::forward().x, 0, Camera::forward().z));
    // Where it does not set it goes all the way round.
    const float moon = -1.225f - 0.725f * std::sin(hour * glm::two_pi<float>());
    const float sun = -1.225f + (sky.half < 0.499f ? 0.725f * glm::clamp((hour - 0.5f) / std::max(sky.half, 0.05f), -1.0f, 1.0f) : sky.turn);
    const float turn = glm::mix(moon, sun, smooth01((sky.up + 4) / 5));
    const float rise = glm::mix(0.46f, glm::mix(0.30f, glm::mix(0.62f, 0.42f, s.snow), glm::clamp(sky.up / 45, 0.0f, 1.0f)), day);
    f.sunDir = vec4((away * std::cos(turn) + across * std::sin(turn)) * std::sqrt(1 - rise * rise) + vec3(0, rise, 0), s.time);
    const float storm = w.storm({Fixed(static_cast<int>(cam.target.x)), Fixed(static_cast<int>(cam.target.y))}).toFloat();
    s.gloom += (storm - s.gloom) * (s.time < 1 ? 1.0f : std::min(1.0f, dt * 0.8f));     // no sun behind that
    palette::Year year = palette::kYear[static_cast<size_t>(w.season())];
    const float barren = static_cast<float>(w.north()) / kFarthest;
    year.fresh *= 1 - 0.38f * barren, year.fall = std::max(year.fall, 0.62f * barren);     // moss and lichen, rust and yellow all summer
    const float turned = s.time < 1 ? 1.0f : std::min(1.0f, dt * 0.05f);
    s.year.fresh += (year.fresh - s.year.fresh) * turned, s.year.fall += (year.fall - s.year.fall) * turned;
    palette::Mood mood = palette::weathered(palette::under(sky), day, s.snow, s.gloom);
    // Northern lights: from the last trees on they pass over the snow, green, and gone again.
    const float lights = smooth01((static_cast<float>(w.country().latitude) - 60) / 10) * (1 - day) * (1 - s.gloom) *
                         smooth01(0.5f + 0.9f * std::sin(s.time * 0.11f) + 0.4f * std::sin(s.time * 0.37f + 1));
    mood.sky += vec3(0.010f, 0.070f, 0.040f) * lights * (0.8f + 0.2f * std::sin(s.time * 1.7f));
    mood.sun = glm::mix(mood.sun, vec3(0.20f, 0.52f, 0.42f), 0.55f * lights);
    f.sunColor = vec4(mood.sun, 1 - day);
    f.ambient = vec4(mood.sky, s.snow);
    f.right = vec4(Camera::right(), cam.pixelsPerUnit());
    f.up = vec4(Camera::up(), std::floor(s.time * 5));
    f.screen = vec4(cam.screen, Map::N, 0);
    f.air = vec4(vec3(f.ambient) * glm::mix(vec3(0.85f, 0.95f, 1.1f), vec3(0.95f), day), std::max(cam.lift, 0.0f));
    f.focus = vec4(cam.focus(), mood.mist);
    f.lens = {0, s.gloom, s.year.fresh, s.year.fall};
    f.reel = {1, 0, 1, barren};
    f.low = vec4(mood.low, mood.cold);
    f.high = vec4(mood.high, mood.contrast);

    // --- shadow camera: a box around the visible ground, snapped to texels so shadows do not crawl
    const ViewState::Portrait& pose = view.portrait;
    const float r = pose.height > 0 ? pose.height * 1.15f + 0.6f : std::sqrt(std::pow(cam.height * cam.screen.x / cam.screen.y / 2, 2.0f) + cam.height * cam.height) + 4;
    vec3 focus = cam.focus();
    if (pose.height > 0) {
        const vec3 back(std::sin(pose.yaw) * std::cos(pose.pitch), std::sin(pose.pitch), std::cos(pose.yaw) * std::cos(pose.pitch));
        const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), back)), up = glm::cross(back, side);
        focus = vec3(cam.target.x, height(w, cam.target) + pose.lift, cam.target.y);
        const float half = pose.height / 2, wide = half * cam.screen.x / cam.screen.y;
        f.viewProj = glm::ortho(-wide, wide, -half, half, pose.height < 1.7f ? 38.2f : 35.0f, 158.2f)      // nothing in front of the sitter
                    * glm::lookAt(focus + back * 40.0f, focus, up);
        f.right = vec4(side, cam.screen.y / pose.height);
        f.up = vec4(up, f.up.w);
        f.focus = vec4(focus, -1.0f);       // no mist between the eye and a face
        f.sunDir = vec4(glm::normalize(-side * 0.80f + vec3(0, 0.62f, 0) + back * 0.42f), s.time);
    }
    const vec3 L(f.sunDir);
    mat4 lv = glm::lookAt(L * 60.0f, vec3(0), vec3(0, 1, 0));
    vec3 c = vec3(lv * vec4(focus, 1));
    const float texel = 2 * r / 2048;
    c.x = std::floor(c.x / texel) * texel;
    c.y = std::floor(c.y / texel) * texel;
    f.shadowProj = glm::ortho(c.x - r, c.x + r, c.y - r, c.y + r, -c.z - r * 1.6f - 30, -c.z + r * 1.6f) * lv;

    const vec2 blow(w.wind().x.toFloat(), w.wind().y.toFloat());
    s.fx.wind += (vec3(blow.x, 0, blow.y) * 0.9f - s.fx.wind) * std::min(1.0f, dt);
    s.fx.blown += s.fx.wind * dt;
    Ctx ctx{w, cam, view, out, s.fx, alpha, dt, s.time, 1 - day, s.snow, {}, {}, {}};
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
        if (e.type == Type::None || e.within || (e.bearer && w.find(e.bearer)) || view.lineUp || view.model >= 0 || (view.alone && e.id != view.alone)) continue;
        const vec2 p = glm::mix(vec2(e.prev.x.toFloat(), e.prev.y.toFloat()), vec2(e.pos.x.toFloat(), e.pos.y.toFloat()), alpha);
        const vec3 at(p.x, e.airborne ? std::max(height(w, p), e.high.toFloat()) : height(w, p), p.y);
        // trees reach far into the picture with their shadows
        if (!ctx.onScreen(at, isBuilding(e.type) ? 5.0f : e.type == Type::Tree ? 9.0f + 3.6f * treeSize(e.seed) * treeTall(e.seed) : 3.0f)) continue;
        if (!view.revealAll) {
            const Tile t = tileOf(e.pos);
            const bool moves = isMobile(e.type) || e.type == Type::Carcass;
            if (!w.explored(view.player, t) || (moves && e.owner != view.player && !w.visible(view.player, t))) continue;
        }
        if (Part* part = s.owner(e.type)) part->draw(ctx, e, at, std::atan2(e.facing.x.toFloat(), e.facing.y.toFloat()));
    }

    if (view.model >= 0) out.add(static_cast<M>(view.model), instance(glm::rotate(glm::translate(mat4(1), vec3(cam.target.x, height(w, cam.target), cam.target.y)), 0.7854f, vec3(0, 1, 0)), {0.62f, 0.25f, 0.12f, 1}));

    // --- markers
    auto ring = [&](const Entity& e, vec4 color, float grow) {
        const vec2 p = glm::mix(vec2(e.prev.x.toFloat(), e.prev.y.toFloat()), vec2(e.pos.x.toFloat(), e.pos.y.toFloat()), alpha);
        const float size = isBuilding(e.type) ? static_cast<float>(def(e.type).footprint) * 0.68f : def(e.type).radius.toFloat() + (isHuman(e.type) ? 0.18f * kBigness + 0.06f : 0.18f);
        out.decals.push_back({{p.x, std::max(height(w, p), 0.0f) + 0.05f, p.y}, size * grow, color, Ring, 0,
                              static_cast<float>(e.seed & 255) / 255.0f, 1});
    };
    for (Id id : view.selected)
        if (const Entity* e = w.find(id); e && isHuman(e->type) && !e->within) {        // they stand in a pool of light
            const vec2 p = glm::mix(vec2(e->prev.x.toFloat(), e->prev.y.toFloat()), vec2(e->pos.x.toFloat(), e->pos.y.toFloat()), alpha);
            out.decals.push_back({{p.x, std::max(height(w, p), 0.0f) + 0.045f, p.y}, 0.72f, {1.0f, 0.86f, 0.52f, 0.17f}, Shadow, 0, 0.5f, 1});
        }
    for (Id id : view.selected)
        if (const Entity* e = w.find(id)) ring(e->within && w.find(e->within) ? *w.find(e->within) : *e, {0.97f, 0.90f, 0.74f, 0.95f}, 1);
    if (const Entity* e = w.find(view.hovered)) ring(*e, {0.97f, 0.90f, 0.74f, 0.4f}, 1.06f);
    if (view.orderAge < 0.75f) {                // three points of arrows run together where the order goes
        const float t = view.orderAge / 0.75f, far = 0.36f + 0.90f * (1 - t) * (1 - t);
        const vec4 head = view.orderHostile ? vec4(0.92f, 0.16f, 0.07f, 1) : vec4(1.0f, 0.80f, 0.36f, 1);
        for (int i = 0; i < 3; ++i) {
            const float a = 0.7854f + static_cast<float>(i) * 2.0944f;
            out.decals.push_back({view.orderAt + vec3(-std::cos(a) * far, 0.17f, -std::sin(a) * far), 0.40f, {vec3(head), std::min((1 - t) * 4, 1.0f)}, Point, a, 0, 1});
        }
        const vec4 color = view.orderHostile ? vec4(0.75f, 0.12f, 0.06f, 1 - t) : vec4(0.97f, 0.88f, 0.66f, 1 - t);
        out.decals.push_back({view.orderAt + vec3(0, 0.06f, 0), 0.50f - 0.20f * t, color, Ring, t * 2, 0.3f, 1});
    }
    s.fx.update(dt, ctx.ground);
    s.fx.draw(out.particles);
}

}  // namespace game
