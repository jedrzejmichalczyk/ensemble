#include "game/likeness.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include "engine/host.h"
#include "engine/ui.h"
#include "game/creature.h"
#include "game/parts.h"
#include "game/poses.h"

namespace game {
using namespace sim;
using engine::Ui, engine::hash01;
using glm::mat4, glm::vec2, glm::vec3, glm::vec4;

namespace {
constexpr float kTau = glm::two_pi<float>(), kPi = glm::pi<float>();

struct Box {
    vec3 low{1e9f}, high{-1e9f};
    void take(vec3 p) { low = glm::min(low, p), high = glm::max(high, p); }
    bool empty() const { return low.x > high.x; }
};

// Where a spot of the resting body has gone to.
struct Shot { vec3 at{0}; float height = 1, turn = 0, pitch = 0, sharp = 0; };      // what the picture is centred on, how much of it is seen, from where
}  // namespace

struct Likeness::Impl {
    const Models& models;
    const std::function<void(Entity&)>& disguise;
    const float& turned;
    std::vector<std::unique_ptr<Part>> parts;
    std::array<Box, static_cast<size_t>(M::Count)> boxes{};     // of the shapes, once they are needed
    std::array<bool, static_cast<size_t>(M::Count)> known{};
    Effects fx;                     // breath and smoke before the large one
    float time = 0;
    Id sitter;
    float since = 0;                // ... seconds since they sat down
    // Whoever sits, sits still, wherever the valley takes them meanwhile: this is where they were when they sat down. (Painted where they were just then,
    // they moved with every tick, and the picture had to run after them.)
    struct Seat { vec3 at{0}; bool taken = false; float fire = -1, seen = 0; };     // ... how near a fire is, and when that was last looked at
    Seat seat;
    vec3 eye{0};                    // where the picture is centred: it follows them slowly
    std::vector<Sitting> out;
    // The small ones have a clock each, and it only runs while somebody comes to life: a look, a smile, a hand to the hair, and still again. So there is
    // no need to paint thirty faces in every frame, and nothing jerks because it was painted too seldom.
    struct Face {
        Id who;
        uint32_t looked = 0, painted = 0;
        bool there = false, lively = false;
        float clock = 0, pace = 0, owed = 0, woke = -1e6f;      // seconds; how fast the clock runs, 0..1; time not painted yet; when they last came to life
        Seat seat;
    };
    std::unique_ptr<Part> little;   // draws them: what it remembers of a body must not get mixed up with the large picture of the same person
    std::vector<Face> faces = std::vector<Face>(static_cast<size_t>(Ui::kFaces * Ui::kFaces));
    uint32_t frame = 0;

    Impl(const Models& m, const std::function<void(Entity&)>& d, const float& t) : models(m), disguise(d), turned(t) {
        parts.push_back(makePeople(m)), parts.push_back(makeBeasts()), parts.push_back(makeNature()), parts.push_back(makeCamp()), parts.push_back(makeLandmarks());
        little = makePeople(m);
        fx.forward = 0;
    }

    const Box& boxOf(size_t m) {
        if (!known[m]) {
            for (uint32_t i = 0; i < models.range[m].count; ++i) boxes[m].take(models.builder.vertices()[models.range[m].first + i].pos);
            known[m] = true;
        }
        return boxes[m];
    }
    Box around(const DrawList& l) {
        Box all;
        for (size_t m = 0; m < l.meshes.size(); ++m)
            for (const Instance& i : l.meshes[m]) {
                const Box& b = boxOf(m);
                if (b.empty()) continue;
                for (int k = 0; k < 8; ++k) {
                    const vec4 p(k & 1 ? b.high.x : b.low.x, k & 2 ? b.high.y : b.low.y, k & 4 ? b.high.z : b.low.z, 1);
                    all.take({glm::dot(i.row0, p), glm::dot(i.row1, p), glm::dot(i.row2, p)});
                }
            }
        return all;
    }

    void sit(const World& w, const Scene& scene, const DrawList& valley, const ViewState& view, const Entity& who, glm::ivec2 size, int cell, float alpha, float dt, Seat& where, float clock, float awake) {
        Sitting& s = out.emplace_back();
        s.size = size, s.cell = cell, s.dug = isDug(who.type);
        DrawList& l = s.picture;
        const bool large = cell < 0;
        const FrameUniforms& day = valley.frame;
        const float night = day.sunColor.w, snow = day.ambient.w;

        // whoever sits does nothing else
        Entity e = who;
        if (disguise && large) disguise(e);
        const bool human = isHuman(e.type), beast = isAnimal(e.type) && e.type != Type::Carcass;
        e.prev = e.pos;
        if (human) e.airborne = false;
        if (beast) e.work = Work::None, e.task = Task::Idle, e.target = {};
        const vec2 spot(e.pos.x.toFloat(), e.pos.y.toFloat());
        const float ground = scene.height(w, spot), stands = std::max(ground, 0.0f);
        if (!where.taken || !(human || beast)) where.at = {spot.x, isBuilding(e.type) || beast || human ? stands : ground, spot.y}, where.taken = true;
        const vec3 at = where.at;

        ViewState own = view;
        own.selected.clear(), own.revealAll = true, own.lineUp = 0, own.model = -1, own.alone = {}, own.portrait = {}, own.strip = -1;
        own.sat = large ? since : 99.0f;
        own.awake = awake;
        if (!large) own.orderAge = 99, own.words = {};
        Camera cam;
        cam.target = spot, cam.height = 9, cam.screen = vec2(size);

        // --- light. A key from the upper left whatever the hour, in the colour of the sun, the moon or the storm
        FrameUniforms& f = l.frame;
        f = day;
        f.focus = {at, -1};
        f.screen = vec4(vec2(size), Map::N, 0);
        // the lens has to be known before anything is drawn: how fine depends on it
        const float facing = human ? 0.0f : 0.785398f;          // buildings look where the camera of the game stands
        Shot shot;
        if (human) shot = {at + vec3(0, 1.4f, 0), (large ? w.child(e) ? 0.47f : 0.60f : 0.37f), kQuarter, 0.035f, 0};
        else if (beast) shot = {at + vec3(0, 1, 0), 1, 0.72f, 0.05f, 0.1f};
        else shot = {at + vec3(0, 1, 0), 2, facing - 0.34f, s.dug ? 0.62f : e.type == Type::Shoal || e.type == Type::Stockpile ? 0.30f : 0.11f, 0.55f};
        f.right.w = static_cast<float>(size.y) / shot.height;

        Effects still;                                          // nothing that flies about in a small one
        Effects& bits = large ? fx : still;
        bits.wind = vec3(0.10f, 0, 0.05f);
        Ctx c{w, cam, own, l, bits, alpha, dt, clock, night, snow, {}, {}, {}};
        c.ground = [&](vec2 p) { return scene.height(w, p); };
        c.onScreen = [](vec3, float) { return true; };
        c.seen = [](vec2) { return true; };
        if (human && !large) little->strike(c, e, at, facing, Act::Portray, 0);
        else for (auto& part : parts)
            if (part->owns(e.type)) {
                if (human) part->strike(c, e, at, facing, Act::Portray, 0);
                else part->draw(c, e, at, facing);
                break;
            }

        // --- how close
        if (human && !l.people.empty()) {
            Person& p = l.people.front();
            constexpr auto bit = [](Wear a) { return 1ull << static_cast<int>(a); };
            for (int k = static_cast<int>(Wear::ManShoes); k <= static_cast<int>(Wear::ChildLegs); ++k) p.wears &= ~(1ull << k);       // out of the picture
            const vec3 chin = moved(p, Head, {0, 0.932f, 0.022f});
            float higher = w.child(e) ? 0.055f : 0.052f;
            if (p.wears & (bit(Wear::WolfHood) | bit(Wear::Topknot) | bit(Wear::Hood) | bit(Wear::Feathers))) higher += 0.022f;
            if (!large) higher += 0.022f;           // nothing but the face, or nobody could tell them apart
            shot.at = chin + vec3(0, higher * kBigness, 0);
        } else if (beast && !l.people.empty()) {
            const Beast kind = e.type == Type::Wolf ? Beast::Wolf : e.type == Type::Lion ? Beast::Lion : e.type == Type::Bear ? Beast::Bear : e.type == Type::Mammoth ? Beast::Mammoth : e.type == Type::Seal ? Beast::Seal : Beast::Deer;
            const Anatomy& a = anatomyOf(kind);
            const vec3 poll = moved(l.people.front(), joint::Crown, a.poll), nose = moved(l.people.front(), joint::Crown, a.muzzle), nape = moved(l.people.front(), joint::Throat, a.nape);
            const float head = glm::distance(poll, nose);
            shot.at = glm::mix(glm::mix(poll, nose, 0.45f), nape, 0.18f);
            shot.height = head * (kind == Beast::Mammoth ? 2.6f : kind == Beast::Deer ? 2.9f : 2.5f);
            if (kind == Beast::Deer) shot.at.y += head * 0.35f;
            if (kind == Beast::Mammoth) shot.at.y -= head * 0.25f;
        } else {
            const Box b = around(l);
            const float tall = b.empty() ? 1.0f : std::max(b.high.y - std::max(b.low.y, ground - 0.1f), 0.3f), wide = b.empty() ? 1.0f : glm::length(vec2(b.high.x - b.low.x, b.high.z - b.low.z)) * 0.80f;
            shot.height = std::max(tall, wide * static_cast<float>(size.y) / static_cast<float>(size.x)) * 1.12f;
            shot.at = b.empty() ? at + vec3(0, 0.6f, 0) : vec3((b.low.x + b.high.x) / 2, std::max(b.low.y, ground) + tall * 0.47f, (b.low.z + b.high.z) / 2);
            if (s.dug && !e.built()) shot.at = at, shot.height = static_cast<float>(def(e.type).footprint) * 2.1f;          // so far there is a hole and a few pegs
            const vec3 turf = glm::pow(glm::mix(glm::mix(vec3(0.235f, 0.185f, 0.085f), vec3(0.120f, 0.150f, 0.045f), day.lens.z * 0.8f), vec3(0.255f, 0.115f, 0.040f), day.lens.w * 0.5f), vec3(1 / 1.55f));      // as in canvas.frag
            if (e.type != Type::Shoal && snow < 0.5f)     // something has to grow round it
                for (int i = 0; i < 26; ++i) {
                    const auto h = e.seed * 7u + static_cast<uint32_t>(i) * 131u;
                    const float a = hash01(h) * kTau, far = std::max(wide * 0.5f, 0.5f) * (0.95f + 0.7f * hash01(h + 1));
                    const vec2 q = spot + vec2(std::cos(a), std::sin(a)) * far;
                    const bool stones = i % 5 == 0, straw = i % 2 == 0;
                    l.add(stones ? M::Pebbles : straw ? M::GrassB : M::GrassA, instance(place({q.x, s.dug ? c.ground(q) : stands, q.y}, hash01(h + 2) * kTau, 0.8f + 0.5f * hash01(h + 3)), vec4(stones ? vec3(0.75f) : turf * (0.85f + 0.4f * hash01(h + 5)) * (straw ? vec3(0.98f, 0.86f, 0.66f) : vec3(0.9f)), 1), {hash01(h + 4) * kTau, 0, 1e6f, 1}));
                }
        }
        if (large) {        // whoever holds the frame follows them, a little late
            const bool fresh = since <= dt || glm::distance(eye, shot.at) > 1.5f;
            eye = fresh ? shot.at : glm::mix(eye, shot.at, 1 - std::exp(-dt * 2.2f));
            shot.at = eye + (shot.at - eye) * 0.25f;
            const float slow = clock * 0.31f;
            shot.turn += 0.035f * std::sin(slow), shot.pitch += 0.012f * std::sin(slow * 1.7f + 1);
            if (human) shot.height *= 1 + 0.05f * std::exp(-since * 3.0f);          // and leans in as they sit down
        }

        // --- the eye
        const float half = human ? 0.135f : 0.17f, far = shot.height / 2 / half, aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
        const float turn = facing + shot.turn + turned;
        const vec3 back(std::sin(turn) * std::cos(shot.pitch), std::sin(shot.pitch), std::cos(turn) * std::cos(shot.pitch));
        const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), back)), up = glm::cross(back, side);
        f.viewProj = glm::perspective(2 * std::atan(half), aspect, far * 0.25f, far * 12) * glm::lookAt(shot.at + back * far, shot.at, up);
        f.right = vec4(side, static_cast<float>(size.y) / shot.height);
        f.up = vec4(up, std::floor(clock * 5));
        f.focus = vec4(shot.at, -1);
        f.lens = {half, far, 0, 0};
        f.reel = {1, 0, 1, -1e6f};

        const bool within = human && e.within;
        const Entity* hearth = nullptr;                         // is there a fire to sit by?
        float warmest = 1e9f;
        for (const Entity& b : w.entities())
            if ((b.type == Type::Hearth || b.type == Type::Campfire) && b.lit())
                if (const float d = distance(b.pos, e.pos).toFloat(); d < warmest) warmest = d, hearth = &b;
        const float near = human ? std::max((hearth ? glm::smoothstep(16.0f, 3.0f, warmest) : 0.0f) * glm::mix(0.35f, 1.0f, night), within ? 0.9f : 0.0f) : 0.0f;
        where.fire = where.fire < 0 ? near : where.fire + (near - where.fire) * (1 - std::exp((where.seen - time) * 1.6f));      // they walk to it and away from it, and the light on them does not leap
        where.seen = time;
        const float fire = where.fire;
        const vec3 key = glm::normalize(-side * 0.72f + up * 0.62f + back * 0.50f);
        f.sunDir = vec4(key, clock);
        const vec3 sun = vec3(day.sunColor) * (s.dug ? 0.62f : 1.0f);          // bare earth is paler than a face
        f.sunColor = vec4(glm::mix(vec3(glm::dot(sun, vec3(0.3f, 0.59f, 0.11f))) * vec3(1.06f, 1.0f, 0.90f), sun, 0.30f) * glm::mix(0.66f, 1.9f, night) * (within ? 0.45f : 1.0f), night);       // less of a morning's orange, or skin turns to brick
        f.ambient = vec4(vec3(day.ambient) * glm::mix(0.92f, 1.55f, night), snow);
        const float reach = shot.height, flick = 0.86f + 0.14f * std::sin(clock * 9) * std::sin(clock * 5.3f + 1);
        // from behind the right shoulder: the sky, or the fire
        c.light(shot.at + side * reach * 0.85f + up * reach * 0.45f - back * reach * 0.75f, reach * 2.6f, glm::mix(vec3(day.ambient) * 2.6f + vec3(day.sunColor) * 0.35f, vec3(2.3f, 0.95f, 0.30f) * flick, fire));
        if (!s.dug) c.light(shot.at + back * reach * 1.7f + up * reach * 0.5f + side * reach * 0.25f, reach * 3.6f, vec3(day.ambient) * glm::mix(1.7f, 2.3f, night) + vec3(day.sunColor) * 0.22f);         // and what a pale hide held up before them would throw back
        if (fire > 0.02f) c.light(shot.at + side * reach * 0.75f - up * reach * 0.70f + back * reach * 0.60f, reach * 2.4f, vec3(1.35f, 0.56f, 0.20f) * flick * fire * glm::mix(0.6f, 1.0f, night));

        const mat4 lv = glm::lookAt(shot.at + key * 20.0f, shot.at, std::abs(key.y) > 0.95f ? vec3(1, 0, 0) : vec3(0, 1, 0));
        const float r = shot.height * 1.1f;
        f.shadowProj = glm::ortho(-r, r, -r, r, 20 - r * 3.0f, 20 + r * 3.0f) * lv;

        s.canvas.year = {day.lens.z, day.lens.w, day.lens.y, fire};
        s.canvas.tribe = vec4(e.owner ? tribeColor(e.owner) : vec3(0.18f, 0.16f, 0.13f), within ? 1 : e.type == Type::Shoal ? 2 : 0);
        s.canvas.land = {human ? stands - 0.2f : stands, hash01(e.seed + 5) * 9, human ? 0.0f : shot.sharp, large ? 0 : 1};

        if (!large) return;
        // --- the air between
        const auto drift = [&](int n, float fall, float wide, vec4 color, float size_, Shape shape, uint32_t salt) {
            for (int i = 0; i < n; ++i) {
                const auto h = static_cast<uint32_t>(i) * 2654435761u + salt;
                const float deep = (hash01(h) - 0.35f) * 1.6f * reach, span = reach * wide;
                const float x = glm::mod(hash01(h + 1) * span * 2 + time * fall * (0.35f + 1.6f * day.lens.y) + 0.10f * reach * std::sin(time * 0.9f + hash01(h + 4) * 6), span * 2) - span;
                const float y = span * 0.75f - glm::mod(hash01(h + 3) * span * 1.5f + time * std::abs(fall) * (0.7f + 0.6f * hash01(h + 2)), span * 1.5f);
                vec4 k = color;
                if (shape == Spark) k.a *= std::pow(0.5f + 0.5f * std::sin(time * 6 + hash01(h + 5) * 9), 1.5f);
                l.particles.push_back({shot.at + side * x + up * (fall > 0 ? y : -y) + back * deep, size_ * reach * (0.6f + 0.8f * hash01(h + 6)), k, static_cast<float>(shape), 0, hash01(h + 7), 0});
            }
        };
        if (!within && (snow > 0.4f || day.lens.y > 0.1f)) drift(26 + static_cast<int>(70 * day.lens.y), 0.13f * reach / 0.6f, 0.85f, {1.0f, 1.03f, 1.1f, 0.8f}, 0.011f, Snow, 1);
        if (fire > 0.1f) drift(static_cast<int>(12 * fire), -0.10f * reach / 0.6f, 0.75f, {1.0f, 0.50f, 0.14f, 0.9f * fire}, 0.010f, Spark, 77);
        fx.update(dt, c.ground);
        fx.draw(l.particles);
    }
};

Likeness::Likeness(const Models& m) : impl_(std::make_unique<Impl>(m, disguise, turned)) {}
Likeness::~Likeness() = default;
std::span<const Sitting> Likeness::sittings() const { return impl_->out; }

int Likeness::faceOf(Id who) const {
    for (size_t i = 0; i < impl_->faces.size(); ++i)
        if (impl_->faces[i].there && impl_->faces[i].who == who) return static_cast<int>(i);
    return -1;
}

void Likeness::paint(const World& w, const Scene& scene, const DrawList& valley, const ViewState& view, Id who, glm::ivec2 size, std::span<const Id> shown, float alpha, float dt) {
    Impl& s = *impl_;
    s.out.clear();
    s.time += dt;
    ++s.frame;
    if (valley.stage) return;           // no portraits while a tableau is on
    if (!(who == s.sitter)) s.sitter = who, s.since = 0, s.seat = {}, s.fx = {}, s.fx.forward = 0;
    else s.since += dt;
    if (const Entity* e = who ? w.find(who) : nullptr; e && size.x > 8 && size.y > 8) s.sit(w, scene, valley, view, *e, glm::min(size, glm::ivec2(Ui::kSheet)), -1, alpha, dt, s.seat, s.time, 1);

    // The small ones.
    for (Id id : shown) {
        auto has = std::find_if(s.faces.begin(), s.faces.end(), [&](const Impl::Face& f) { return f.who == id && f.looked; });
        if (has == s.faces.end()) {     // on the place of whoever has not been looked at for the longest time
            has = std::min_element(s.faces.begin(), s.faces.end(), [](const Impl::Face& a, const Impl::Face& b) { return a.looked < b.looked; });
            if (has->looked == s.frame) break;
            *has = {.who = id};
            if (const Entity* e = w.find(id)) has->clock = std::fmod(2 * kBeat + kCalm - std::fmod(static_cast<float>(e->seed % 97) + beatOf(e->seed), kBeat), kBeat);        // as they look between two thoughts
        }
        has->looked = s.frame;
    }
    const auto paint = [&](Impl::Face& f, float by) {
        f.painted = s.frame;
        if (const Entity* e = w.find(f.who)) s.sit(w, scene, valley, view, *e, glm::ivec2(Ui::kFace), static_cast<int>(&f - s.faces.data()), alpha, by, f.seat, f.clock, f.pace), f.there = true;
    };
    // Now one comes to life, now another, for as long as one thought takes.
    constexpr int kAtOnce = engine::kBrowser ? 1 : 2;
    int lively = 0;
    float last = -1e6f;
    Impl::Face* next = nullptr;
    for (Impl::Face& f : s.faces) {
        if (f.looked != s.frame) { f.lively = false, f.pace = 0; continue; }
        lively += f.lively, last = std::max(last, f.woke);
        if (!f.lively && f.there && (!next || f.woke < next->woke)) next = &f;
    }
    if (next && lively < kAtOnce && s.time - last > kBeat / kAtOnce) next->lively = true, next->woke = s.time, next->owed = 0;
    for (Impl::Face& f : s.faces) {
        if (!f.lively) continue;
        const Entity* e = w.find(f.who);
        const float at = e ? std::fmod(f.clock + static_cast<float>(e->seed % 97) + beatOf(e->seed), kBeat) : kCalm;
        const bool enough = s.time - f.woke > kBeat / 2 && at >= kCalm;
        f.pace = std::clamp(f.pace + (enough ? -dt : dt) / 0.45f, 0.0f, 1.0f);
        f.clock += dt * f.pace, f.owed += dt * f.pace;
        if (enough && f.pace <= 0) f.lively = false;
        else if (dt <= 0 || f.owed > 1 / 75.0f || f.pace < 1) paint(f, f.owed), f.owed = 0;         // sixty times a second are enough, however fast the screen is
    }
    // The others only have to keep up with the hour and with how they are: whoever has no picture yet, then the one that has waited longest.
    for (int i = 0; i <= haste; ++i) {
        Impl::Face* f = nullptr;
        for (Impl::Face& o : s.faces)
            if (o.looked == s.frame && o.painted != s.frame && !o.lively && (!f || o.painted < f->painted)) f = &o;
        if (!f || (f->there && haste == 1 && (i || s.frame % 3))) break;
        paint(*f, 0);
    }
}

}  // namespace game
