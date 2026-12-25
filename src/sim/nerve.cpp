// People against people: who sees the others coming, who stands, who runs, and where the spears are.
// Nobody here fights to the last. A band breaks long before that, and lives to come back.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr int kEar = 12;                                             // how far a shout carries
constexpr int kKnown = 30 * kTicksPerSecond;                         // an enemy once seen is not forgotten sooner

int weightOf(const Entity& e) { return e.type == Type::Hunter ? 2 : 1; }

}  // namespace

int World::quiver(const Entity& e) const {
    return e.type != Type::Hunter ? 1 : player(e.owner).has(Tech::Atlatl) ? 4 : 3;
}

// Armed, on their feet and here for no good.
bool World::menaces(const Entity& f, uint8_t owner) const {
    if (!f.owner || f.owner == owner || !isHuman(f.type) || f.downed() || f.within || f.scared(now_) || child(f)) return false;
    const Entity* prey = f.task == Task::Attack ? find(f.target) : nullptr;
    return f.aggressive || f.hasLoot() || (prey && prey->owner == owner);
}

// How near a stranger gets before this person looks up.
Fixed World::notice(const Entity& e, const Entity& f) const {
    if (e.task == Task::Rest || e.within) return 1.5_fx;
    Fixed r = 10;
    if (dark() && !firelit(f.pos)) r = 6;
    int trees = 0;
    const Tile c = tileOf(f.pos);
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
            if (const Entity* o = occupantOf({c.x + x, c.y + y}); o && o->type == Type::Tree && !o->felled()) ++trees;
    if (trees >= 3) r = r * 0.6_fx;
    if (e.work != Work::None) r = r * 0.65_fx;                      // eyes on their hands
    else if (e.type == Type::Hunter && e.task == Task::Idle) r = r * 1.25_fx;
    if (dot(e.facing, normalize(f.pos - e.pos)) < -0.3_fx) r = r * 0.7_fx;
    return r;
}

void World::brace(Entity& e) {
    if ((now_ + e.id.v) % 10 || e.downed() || child(e)) return;
    const int all = quiver(e);
    if (e.darts < all && (now_ + e.id.v) % 100 == 0 && players_[e.owner].wood > 20 && e.wary <= now_)
        for (uint16_t s : actors_)                                  // new shafts are cut at home
            if (const Entity& b = ents_[s]; b.owner == e.owner && (b.type == Type::Hearth || b.type == Type::Lodge) && b.built() && distance(b.pos, e.pos) < 8) {
                ++e.darts;
                --players_[e.owner].wood;
                break;
            }
    if (e.within) { e.nerve = std::min(100, e.nerve + 5); return; }

    const Entity* foe = nullptr;
    const Entity* seen = nullptr;
    Fixed near = 10;
    int mine = weightOf(e), theirs = 0, fallen = 0;
    nearby(e.pos, 12, [&](const Entity& f) {
        const Fixed d = distance(f.pos, e.pos);
        if (f.owner == e.owner && isHuman(f.type) && f.id != e.id && d < 7) {
            if (f.downed()) ++fallen;
            else if (!child(f) && !f.scared(now_)) mine += weightOf(f);
        }
        // Whoever comes as a raider counts every spear in the camp, raised or not.
        const bool stands = e.aggressive && f.owner && f.owner != e.owner && f.type == Type::Hunter && !f.downed() && !f.scared(now_);
        if (d < 12.5_fx && (stands || menaces(f, e.owner))) {
            if (!seen && d < notice(e, f)) seen = &f;
            if (d < 10) theirs += weightOf(f);
            if (d < near) { near = d; foe = &f; }
        }
    });
    const Entity* prey = e.task == Task::Attack ? find(e.target) : nullptr;
    if (e.aggressive || e.hasLoot() || (prey && isHuman(prey->type))) e.wary = std::max(e.wary, now_ + 10 * kTicksPerSecond);
    if (seen && e.wary <= now_) {                                   // a shout, and everybody knows
        emit({.kind = Event::Spotted, .player = e.owner, .at = seen->pos, .who = e.id, .target = seen->id});
        rouse(e.owner, e.pos);
        e.wary = now_ + kKnown;
    } else if (seen) e.wary = std::max(e.wary, now_ + 10 * kTicksPerSecond);

    if (!foe || e.wary <= now_) {
        e.nerve = std::min(100, e.nerve + 4);
    } else {
        const bool light = firelit(e.pos);
        const bool home = campOf(e.owner) && distance(e.pos, campOf(e.owner)->pos) < 14;
        const int hurt = def(e.type).hp - std::min(e.hp, def(e.type).hp);
        const int want = std::clamp(60 + (mine - theirs) * 9 + (light ? 12 : dark() ? -10 : 0) + (home ? 10 : 0) - hurt * 45 / def(e.type).hp - fallen * 12 - (e.darts ? 0 : 10) + spirit(e) +
                                    static_cast<int>(e.seed % 21) - 10, 0, 100);
        e.nerve += std::clamp(want - e.nerve, -6, 4);
        if (e.nerve < kBreaks && !e.scared(now_) && !e.hasLoot()) flee(e, *foe);
    }
    if (e.broke && e.broke <= now_) {
        if (e.nerve < kWavers + 5) { e.broke = now_ + 2 * kTicksPerSecond; return; }
        e.broke = 0;
        if (e.type == Type::Gatherer && e.task == Task::Idle && e.lastWork != Type::None) e.task = Task::Gather;
    }
}

void World::shock(Entity& e, int by) { e.nerve = std::max(0, e.nerve - by); }

// Enough: home, or if this is home, out of reach.
void World::flee(Entity& e, const Entity& from) {
    const Type habit = e.lastWork;
    idle(e);
    e.lastWork = habit;
    e.broke = now_ + 10 * kTicksPerSecond;
    e.task = Task::Flee;
    const Vec2 away = normalize(e.pos - from.pos);
    const Entity* fire = nullptr;
    for (uint16_t s : actors_) if (const Entity& b = ents_[s]; b.owner == e.owner && b.type == Type::Hearth) fire = &b;
    if (fire && distance(fire->pos, e.pos) > 9 && dot(normalize(fire->pos - e.pos), away) > -0.5_fx) walkTo(e, fire->pos + Vec2{0, 3});
    else
        for (const Vec2 d : {away, Vec2{away.x - away.y, away.y + away.x} * 0.7_fx, Vec2{away.x + away.y, away.y - away.x} * 0.7_fx, Vec2{-away.y, away.x}, Vec2{away.y, -away.x}})
            if (const Vec2 to = e.pos + d * 10; Map::inside(tileOf(to)) && walkable(tileOf(to)) && reachable(e.pos, to, peopleOf(e.owner))) { walkTo(e, to); break; }
    emit({.kind = Event::Broke, .player = e.owner, .at = e.pos, .who = from.id, .target = e.id});
    emit({.kind = Event::Broke, .player = from.owner, .at = e.pos, .who = from.id, .target = e.id, .value = 1});
}

// Off to pull a spear out of the ground, anybody's. False if there is none about.
bool World::fetch(Entity& e, Fixed radius) {
    if (e.darts >= quiver(e) || e.stuck > 40) return false;
    const Body* best = nullptr;
    for (const Body& b : physics_.bodies)
        if (b.kind == Body::Dart && b.kept && b.asleep)
            if (const Fixed d = distance(b.at.flat(), e.pos); d < radius && reachable(e.pos, b.at.flat(), peopleOf(e.owner))) { radius = d; best = &b; }
    if (!best) return false;
    const Vec2 at = best->at.flat();
    e.work = Work::None;
    if (distance(at, e.pos) < 0.8_fx) {
        ++e.darts;
        physics_.remove(best->serial);
        halt(e);
        return true;
    }
    if (e.step >= e.path.size() || distance(e.goal, at) > 0.4_fx) walkTo(e, at);
    follow(e);
    return true;
}

// Spears are gone, or there is no room to throw: shaft and club. Short, and bad for both.
void World::grapple(Entity& e, Entity& t) {
    if (e.work != Work::Swing) {
        if (!approach(e, t, 0.6_fx) || e.cooldown > 0) return;
        halt(e);
        e.work = Work::Swing;
        e.workTick = 0;
    }
    turnTo(e, t.pos);
    ++e.workTick;
    if (e.workTick == 15 && gap(e.pos, t) < 1.1_fx) {
        const bool lands = rng_.range(0, 99) < (e.sick || e.nerve < kWavers ? 40 : 60);
        emit({.kind = Event::Clash, .player = e.owner, .at = t.pos, .who = e.id, .target = t.id, .value = lands});
        if (lands) hurt(t, e.type == Type::Hunter ? 13 : 8, Cause::Spear, e.id);
    }
    if (e.workTick >= 30) { e.work = Work::None; e.workTick = 0; e.cooldown = 4; }
}

}  // namespace sim
