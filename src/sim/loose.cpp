// Loose things in the world: spears in the air, boulders on the slopes, trunks on their way down.
// physics.cpp moves them; here is what that means for whoever is in the way.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr Fixed kShoulder = 0.88_fx;                // where a spear leaves the hand

constexpr Fixed weight(Type t) {                    // a person is 1
    switch (t) {
        case Type::Wolf: return 0.6_fx;
        case Type::Lion: return 2;
        case Type::Bear: return 4;
        case Type::Mammoth: return 40;
        default: return 1;
    }
}
constexpr Fixed cube(Fixed v) { return v * v * v; }
Fixed cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

}  // namespace

Fixed World::tallness(const Entity& e) const {
    switch (e.type) {
        case Type::Gatherer: case Type::Hunter: return e.downed() || e.task == Task::Rest ? 0.3_fx : child(e) ? 0.75_fx : 1.1_fx;
        case Type::Wolf: return 0.65_fx;
        case Type::Deer: case Type::Lion: return 0.9_fx;
        case Type::Bear: return 1.1_fx;
        case Type::Mammoth: return 2.0_fx;
        case Type::Tree: return e.felled() ? 0.3_fx : trunkLength(e.seed);
        case Type::Hearth: case Type::Campfire: case Type::Stockpile: case Type::EarthHouse: return 0.5_fx;
        case Type::Fence: return 0.7_fx;
        case Type::Cave: return 2.4_fx;
        case Type::Boulder: return boulderRadius(e.seed) * 2;
        default: return isBuilding(e.type) ? 1.4_fx : 0.4_fx;
    }
}

// What a flying or rolling thing can meet.
struct Surroundings final : Scenery {
    const World& w;
    explicit Surroundings(const World& world) : w(world) {}
    Fixed height(Vec2 p) const override { return w.map_.height(p); }
    Fixed size() const override { return Map::N; }
    void around(const Body& b, Fixed reach, std::vector<Obstacle>& out) const override {
        const bool dart = b.kind == Body::Dart;
        const Entity* from = w.find({b.from});
        const Vec2 p = b.at.flat();
        const_cast<World&>(w).nearby(p, reach + 1, [&](const Entity& e) {
            if (dart && (e.id.v == b.from || (from && e.owner == from->owner))) return;     // one throws past one's friends
            const Fixed ground = w.map_.height(e.pos);
            out.push_back({e.id.v, e.pos, (e.pos - e.prev) * kTicksPerSecond, def(e.type).radius, ground, ground + w.tallness(e), weight(e.type)});
        });
        const int r = reach.floor() + 1;
        const Tile c = tileOf(p);
        for (int y = c.y - r; y <= c.y + r; ++y)
            for (int x = c.x - r; x <= c.x + r; ++x) {
                const Entity* o = w.occupantOf({x, y});
                if (!o || o->felled() || o->type == Type::BerryBush || liesLow(o->type) || (isBarrier(o->type) && !o->built())) continue;
                const bool house = isBuilding(o->type);
                if (dart && house && from && o->owner == from->owner) continue;
                if (std::any_of(out.begin(), out.end(), [&](const Obstacle& k) { return k.tag == o->id.v; })) continue;
                const Fixed ground = w.map_.height(o->pos);
                const Fixed wide = house ? Fixed::ratio(def(o->type).footprint, 2) * 0.92_fx : o->type == Type::Tree ? 0.13_fx * treeGirth(o->seed) : 0.38_fx;
                out.push_back({o->id.v, o->pos, {}, wide, ground - 1, ground + w.tallness(*o), 0});
            }
        if (dart)
            for (const Body& o : w.physics_.bodies)
                if (o.kind == Body::Ball && distance(o.at.flat(), p) < reach + o.radius) out.push_back({o.tag, o.at.flat(), {}, o.radius, o.at.z - o.radius, o.at.z + o.radius, 0});
    }
};

void World::sidestep(Entity& e, Vec2 way) {
    const Vec2 to = e.pos + way * (def(e.type).speed / kTicksPerSecond);
    if (walkable(tileOf(to))) e.pos = to;
}

// Who sees it coming? The healthy do. The sick, the fallen, those locked in a fight and a bear asleep do not.
static bool alert(const Entity& e) {
    return !e.downed() && !e.sick && e.task != Task::Attack && e.task != Task::Rest && e.type != Type::Bear;
}

// --- Spears -----------------------------------------------------------------------------------------

Body World::spear(const Entity& e, const Entity& t, Fixed pace, Vec2 error) const {
    const Vec2 stride = isMobile(t.type) ? (t.pos - t.prev) * kTicksPerSecond : Vec2{};
    const Vec2 at = t.pos + stride * (distance(e.pos, t.pos) / pace) + error;       // where it will be
    Body b;
    b.kind = Body::Dart;
    b.at = {e.pos + normalize(t.pos - e.pos) * 0.2_fx, map_.height(e.pos) + (child(e) ? 0.6_fx : kShoulder)};
    b.speed = aim(b.at, {at, map_.height(at) + tallness(t) * 0.5_fx}, pace);
    b.from = e.id.v;
    b.target = t.id.v;
    return b;
}

void World::throwSpear(Entity& e, const Entity& t, int damage, Fixed pace) {
    const Fixed skill = (e.type == Type::Hunter ? 0.04_fx : 0.07_fx) * (e.sick || e.warmth < 300 ? 2 : 1) * distance(e.pos, t.pos) * (isHuman(t.type) && t.wary <= now_ ? 0.5_fx : 1_fx);
    const Fixed ex = rng_.between(-skill, skill), ey = rng_.between(-skill, skill);
    Body b = spear(e, t, pace, {ex, ey});
    b.damage = damage;
    b.kept = isHuman(t.type);                                       // hunters look after their spears by themselves
    if (b.kept) --e.darts;
    physics_.add(b);
    emit({.kind = Event::Launch, .player = e.owner, .at = e.pos, .who = e.id, .target = t.id});
}

// They see the throw before they make it: is there a trunk, a rock or a rise in between?
bool World::clearThrow(const Entity& e, const Entity& t, Fixed pace) const {
    Physics mind;
    mind.add(spear(e, t, pace, {}));
    std::vector<Knock> knocks;
    const Surroundings scene(*this);
    for (int i = 0; i < 40 && knocks.empty(); ++i) mind.tick(scene, knocks);
    if (knocks.empty()) return false;
    const Entity* o = find({knocks[0].tag});
    return o ? o->id == t.id || isMobile(o->type) : distance(knocks[0].at, t.pos) < def(t.type).radius + 0.7_fx;
}

// --- Falling trunks ---------------------------------------------------------------------------------

void World::swingDown(Entity& tree) {
    const Fixed length = trunkLength(tree.seed), girth = treeGirth(tree.seed);
    const Hinge before = tree.hinge;
    topple(tree.hinge, length);
    const Hinge& h = tree.hinge;
    const Vec2 dir = tree.fallDir, foot = tree.pos + dir * 0.24_fx;
    const Fixed base = map_.height(foot), s0 = sin(before.lean), c0 = cos(before.lean), s1 = sin(h.lean), c1 = cos(h.lean);
    nearby(foot + dir * (length / 2), length / 2 + 1, [&](Entity& e) {
        const Vec2 q = e.pos - foot;
        const Fixed along = dot(q, dir), across = cross(q, dir), wide = def(e.type).radius + 0.15_fx * girth;
        if (along < 0.15_fx || along > length + 0.4_fx || abs(across) > wide + 0.35_fx) return;
        // A long creak gives warning; big beasts are slow to take it.
        if (alert(e) && h.lean > (e.type == Type::Mammoth ? 0.55_fx : 0.16_fx)) sidestep(e, Vec2{dir.y, -dir.x} * (across > 0 ? 1 : -1));
        if (abs(across) > wide || s1 <= 0 || along > length * s1) return;
        const Fixed top = map_.height(e.pos) + tallness(e) - base;
        const bool over = s0 <= 0 || along > length * s0 || along * c0 / s0 >= top;
        if (!over || along * c1 / s1 >= top) return;
        const Fixed speed = h.swing * along / s1;
        const int harm = (speed * speed * girth * girth * 1.5_fx).floor();
        if (harm > 0) hurt(e, harm, Cause::Trunk);
    });
    bool down = h.lean > 2;
    for (int k = 1; k <= 6 && !down; ++k) {
        const Fixed s = length * k / 6;
        down = base + s * c1 <= map_.height(foot + dir * (s * s1)) + 0.12_fx * girth;
    }
    if (!down) return;
    tree.landedAt = now_;
    emit({.kind = Event::TreeLands, .at = tree.workPos(), .target = tree.id});
    std::vector<Id> met;
    for (Fixed s = 1.2_fx; s <= length; s += 0.4_fx) {
        const Entity* o = occupantOf(tileOf(foot + dir * s));
        if (!o || o->id == tree.id || std::find(met.begin(), met.end(), o->id) != met.end()) continue;
        met.push_back(o->id);
        const Fixed force = h.swing * s * girth;
        if (isBuilding(o->type) && o->type != Type::Cave) hurt(*get(o->id), (force * force * 1.6_fx).floor(), Cause::Trunk);
        // An old giant takes lesser trees down with it.
        else if (o->type == Type::Tree && !o->felled() && force * force > treeGirth(o->seed) * treeGirth(o->seed) * 95) {
            fell(*get(o->id), dir, o->pos - dir, 0);
            emit({.kind = Event::TreeCracks, .at = o->pos, .target = o->id});
        }
    }
}

// --- Boulders --------------------------------------------------------------------------------------

Id World::spawnBoulder(Vec2 at, uint32_t seed) {
    const Id id = spawn(Type::Boulder, 0, at);
    get(id)->seed = seed;
    Body b;
    b.tag = id.v;
    b.radius = boulderRadius(seed);
    b.mass = 12 * cube(b.radius * 2);
    b.at = {at, map_.height(at) + b.radius};
    b.asleep = true;
    physics_.add(b);
    return id;
}

// How far down it goes from here that way. Nobody rolls a boulder uphill first.
Fixed World::dropFrom(Vec2 p, Vec2 d) const {
    const Fixed here = map_.height(p);
    const Fixed lip = max(0, max(map_.height(p + d * 0.5_fx), map_.height(p + d)) - here);
    return here - min(map_.height(p + d * 1.4_fx), min(map_.height(p + d * 2.6_fx), map_.height(p + d * 3.8_fx))) - lip * 6;
}

// Which way would it go best? Over the steepest edge if there is one, else straight ahead.
std::optional<Vec2> World::pushWay(const Entity& boulder, const Entity& pusher) const {
    const Vec2 p = boulder.pos, ahead = normalize(p - pusher.pos);
    std::optional<Vec2> best;
    Fixed most = -100;
    for (const Vec2 d : kCompass) {
        const Vec2 stand = p - d * (boulderRadius(boulder.seed) + 0.45_fx);
        if (!walkable(tileOf(stand)) || !connected(pusher.pos, center(tileOf(stand)), 0, 0, peopleOf(pusher.owner))) continue;
        const Fixed good = dropFrom(p, d) + dot(d, ahead) * 0.3_fx;
        if (good > most) { most = good; best = d; }
    }
    return best;
}

void World::heave(Entity& e) {
    Entity* b = get(e.target);
    Body* body = nullptr;
    if (b) for (Body& k : physics_.bodies) if (k.tag == b->id.v) body = &k;
    if (!body || !body->asleep) { idle(e); e.lastWork = Type::None; return; }
    const Vec2 stand = b->pos - b->fallDir * (body->radius + 0.42_fx);
    if (distance(e.pos, stand) > (e.work == Work::Swing || e.stuck > 12 ? 0.8_fx : 0.25_fx)) {
        e.work = Work::None;
        if (e.step >= e.path.size() || distance(e.goal, stand) > 0.3_fx) walkTo(e, stand);
        follow(e);
        return;
    }
    halt(e);
    e.stuck = 0;
    e.work = Work::Swing;
    ++e.workTick;
    turnTo(e, b->pos);
    if (++b->progress < kHeave) return;                             // many hands make it quicker
    b->progress = 0;
    physics_.wake(*body);
    const Vec2 go = b->fallDir * 1.9_fx;
    body->speed = {go, 0.3_fx};
    body->from = e.id.v;
    body->struck = 0;
    emit({.kind = Event::Heaved, .player = e.owner, .at = b->pos, .who = e.id, .target = b->id});
    const Id rock = b->id;
    for (uint16_t s : actors_)
        if (Entity& h = ents_[s]; h.task == Task::Push && h.target == rock) { idle(h); h.lastWork = Type::None; }
}

// Frost has worked in the cracks all winter.
void World::rockfall(const Entity* below) {
    if (std::count_if(physics_.bodies.begin(), physics_.bodies.end(), [](const Body& b) { return b.kind == Body::Ball; }) > 40) return;
    for (int tries = 0; tries < (below ? 3000 : 200); ++tries) {
        const int x = rng_.range(6, Map::N - 7), y = rng_.range(6, Map::N - 7);
        const Tile t{x, y};
        if (below && (distance(center(t), below->pos) > 9 || map_.height(t) < map_.height(below->pos) + 2.5_fx)) continue;
        if (map_.passableGround(t) || map_.height(t) < 2.5_fx) continue;
        const Vec2 p = center(t);
        const Vec3 n = normalAt(Surroundings(*this), p);
        if (n.z > 0.75_fx) continue;                                // steep enough to go by itself
        const Id id = spawnBoulder(p, rng_.next());
        Body& b = physics_.bodies.back();
        physics_.wake(b);
        b.speed = {n.flat() * 1.5_fx, 0};
        for (uint8_t o = 1; o < kPlayers; ++o) if (visible(o, t)) emit({.kind = Event::Rockfall, .player = o, .at = p, .target = id});
        return;
    }
}

// --- All of them, every tick -------------------------------------------------------------------------

void World::moveBodies() {
    // Those in the path of a rolling stone jump aside, if they are quick.
    for (const Body& b : physics_.bodies) {
        if (b.kind != Body::Ball) continue;
        const Vec2 v = b.speed.flat(), p = b.at.flat();
        const Fixed pace = b.asleep ? 0_fx : length(v);
        if (pace < 0.8_fx) {
            nearby(p, b.radius + 1, [&](Entity& e) {                // at rest it is simply in the way
                const Vec2 d = e.pos - p;
                const Fixed want = b.radius + def(e.type).radius * 0.8_fx, is = length(d);
                if (is >= want || e.type == Type::Mammoth) return;
                const Vec2 out = is.raw ? normalize(d) : Vec2{1, 0}, to = e.pos + (out * 0.7_fx + Vec2{-out.y, out.x} * 0.4_fx) * min(want - is, 0.1_fx);
                if (walkable(tileOf(to))) e.pos = to;
            });
            continue;
        }
        const Vec2 dir = v * (Fixed(1) / pace);
        nearby(p + dir * pace * 0.5_fx, pace * 0.5_fx + 1.5_fx, [&](Entity& e) {
            const Vec2 q = e.pos - p;
            const Fixed along = dot(q, dir), across = cross(q, dir);
            if (along < 0 || along > pace * (e.aggressive || isAnimal(e.type) ? 0.45_fx : 0.95_fx) || abs(across) > b.radius + def(e.type).radius + 0.15_fx || !alert(e)) return;
            sidestep(e, Vec2{dir.y, -dir.x} * (across > 0 ? 1 : -1));
        });
    }
    knocks_.clear();
    physics_.tick(Surroundings(*this), knocks_);
    const std::vector<Knock> knocks = knocks_;
    for (const Knock& k : knocks) bump(k);
    for (Body& b : physics_.bodies)
        if (b.kind == Body::Ball) { if (Entity* e = get({b.tag})) { e->prev = e->pos; e->pos = b.at.flat(); } }
        else if (b.asleep) ++b.still;
    // A spear in the ground is pulled out again after a while; one that struck home is gone at once.
    std::erase_if(physics_.bodies, [&](const Body& b) {
        if (b.kind != Body::Dart || !b.asleep) return false;
        const Entity* o = find({b.struck});
        return b.still > (b.kept ? 150 : 15) * kTicksPerSecond || (b.struck && (!o || (o->type != Type::Tree && !isBuilding(o->type))));
    });
}

void World::bump(const Knock& k) {
    Body* b = physics_.find(k.serial);
    Entity* o = get({k.tag});
    if (!b) return;
    const Entity* from = get({b->from});
    const uint8_t side = from ? from->owner : 0;
    if (b->kind == Body::Dart) {
        const bool counts = o && o->type != Type::Carcass && (isMobile(o->type) || isBuilding(o->type));
        if (!counts) { emit({.kind = Event::Missed, .player = side, .at = k.at, .who = {b->from}, .type = o ? o->type : Type::None}); return; }
        // Down from a height it strikes harder.
        const int harm = (Fixed(b->damage) * clamp(k.speed / 8.3_fx, 0.8_fx, 1.4_fx) + 0.5_fx).floor();
        const Vec2 way = normalize(k.way.flat()), beside = o->pos + way * 0.4_fx;
        const bool mobile = isMobile(o->type);
        if (mobile) b->kept = b->kept && rng_.range(0, 2) > 0;      // one in three breaks
        hurt(*o, harm, Cause::Spear, {b->from});
        if (mobile && b->kept) {                                    // it falls out, and lies there for whoever wants it
            b->struck = 0;
            b->at = b->was = {beside, map_.height(beside) + 0.03_fx};
            b->speed = {way, -0.2_fx};
        }
        return;
    }
    if (k.speed > 1.2_fx) emit({.kind = Event::Bump, .player = side, .at = k.at, .who = {b->tag}, .target = {k.tag}, .type = o ? o->type : Type::None, .value = (k.speed * 10).floor()});
    if (!o || o->type == Type::Carcass) return;
    const Fixed force = b->mass * k.speed * k.speed;
    if (o->type == Type::Tree) {
        if (o->felled() || force < 130 * treeGirth(o->seed) * treeGirth(o->seed)) return;
        fell(*o, normalize(k.way.flat()), o->pos - normalize(k.way.flat()), side);
        emit({.kind = Event::TreeCracks, .at = o->pos, .target = o->id});
        b->speed = k.way * 0.55_fx;                                 // and on it goes
        return;
    }
    if (!isMobile(o->type) && !isBuilding(o->type)) return;
    if (o->type == Type::Cave || k.speed < 1) return;
    if (isMobile(o->type)) {
        const Vec2 to = o->pos + normalize(k.way.flat()) * 0.35_fx;
        if (weight(o->type) < 3 && walkable(tileOf(to))) o->pos = to;
    }
    const int harm = std::min((force * (isMobile(o->type) ? 0.35_fx : 0.15_fx)).floor(), 200);
    if (harm > 0) hurt(*o, harm, Cause::Rock, from && from->owner != o->owner ? Id{b->from} : Id{});
}

}  // namespace sim
