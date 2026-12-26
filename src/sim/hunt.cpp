// People against beasts. A beast weighs up its chances first: wolves circle, a lion creeps, a bear rears up and warns.
// People stand together with the butts of their spears in the ground, back off, or strike from the side it does not watch.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr uint32_t kForever = ~0u;
constexpr uint32_t secs(int n) { return static_cast<uint32_t>(n * kTicksPerSecond); }

// What a planted spear does to whoever runs onto it: the heavier, the worse.
int spitted(Type t) { return t == Type::Wolf ? 22 : t == Type::Lion ? 45 : t == Type::Bear ? 70 : 90; }
bool preys(Type t) { return t == Type::Wolf || t == Type::Lion || t == Type::Bear; }

}  // namespace

// Is this beast after somebody of the tribe right now?
bool World::hunts(const Entity& b, uint8_t owner) const {
    if (!isAnimal(b.type) || (b.task != Task::Menace && b.task != Task::Attack)) return false;
    const Entity* t = find(b.target);
    return t && t->owner == owner;
}

// How a beast sees the people around a spot: each upright shape counts, a spear twice, and more when they stand and shout together.
int World::company(Vec2 at, uint8_t owner, Fixed radius) {
    int n = 0;
    nearby(at, radius, [&](const Entity& f) {
        if (f.owner == owner && isHuman(f.type) && !f.downed() && !f.within && !child(f) && !f.scared(now_) && distance(f.pos, at) < radius)
            n += (f.type == Type::Hunter ? 2 : 1) + (f.task == Task::Hold);
    });
    return n;
}

// Who comes when somebody cries out for beasts: whoever is near. A child in the light of a fire stays there, no beast comes so close.
bool World::answers(const Entity& e, Vec2 cry) const {
    return distance(e.pos, cry) < 6 && !(child(e) && firelit(e.pos));
}

// How many it takes to go for this one, counted as above. With fewer, people of sense only defend themselves.
int World::match(const Entity& b) {
    if (b.type == Type::Bear) return 6;
    if (b.type == Type::Mammoth) return 8;
    if (b.type == Type::Deer) return 0;
    int kin = 0;
    nearby(b.pos, 8, [&](const Entity& f) { kin += f.type == b.type && f.task != Task::Flee; });
    return std::max(1, kin) * (b.type == Type::Lion ? 4 : 2);
}

void World::slink(Entity& b, int rest, bool driven) {
    if (const Entity* t = get(b.target); driven && t && t->owner) emit({.kind = Event::DrivenOff, .player = t->owner, .at = b.pos, .who = b.id, .target = t->id, .type = b.type});
    idle(b);
    b.cooldown = rest * kTicksPerSecond;
    b.rushing = 0;
    b.task = Task::Flee;
    walkTo(b, b.home);
}

void World::lunge(Entity& b, Id at) {
    b.task = Task::Attack;
    b.target = at;
    b.work = Work::None;
    b.cooldown = 0;
    b.rushing = now_ + secs(4);
    halt(b);
}

// The beginning: it has picked somebody. `aggressive` says that the people know about it.
void World::stalk(Entity& b, Entity& t) {
    b.task = Task::Menace;
    b.target = t.id;
    b.work = Work::None;
    b.spell = now_ + secs(b.type == Type::Wolf ? 13 : b.type == Type::Bear ? 5 : 20);
    b.aggressive = false;
    halt(b);
    if (b.type != Type::Lion) alarm(b, t);
}

// Somebody has seen it, and those near by do what has kept people alive.
void World::alarm(Entity& b, Entity& t) {
    b.aggressive = true;
    emit({.kind = Event::Stalked, .player = t.owner, .at = b.pos, .who = b.id, .target = t.id, .type = b.type});
    rouse(t.owner, t.pos);
    std::vector<Entity*> band;
    int spears = 0;
    nearby(t.pos, 6, [&](Entity& f) {
        const Entity* site = f.task == Task::Build ? find(f.target) : nullptr;
        const bool free = f.task == Task::Idle || f.task == Task::Gather || (site && site->type != Type::Cave) || f.task == Task::Warm || f.task == Task::Supper || f.task == Task::Visit || f.task == Task::Meet || (f.task == Task::Return && !f.hasLoot());
        if (f.owner != t.owner || !isHuman(f.type) || f.downed() || f.within || f.scared(now_) || !free || !answers(f, t.pos)) return;
        band.push_back(&f);
        spears += f.type == Type::Hunter;
    });
    if (spears >= (b.type == Type::Wolf ? 2 : 3)) return;           // enough to settle it: the hunters go for it by themselves
    if (b.type == Type::Bear) {                                     // it only wants to be left alone: back away, facing it
        for (Entity* f : band) {
            const Vec2 away = normalize(f->pos - b.pos);
            Vec2 to = f->pos + away * 5;
            if (!Map::inside(tileOf(to)) || !walkable(tileOf(to)) || !reachable(f->pos, to, peopleOf(f->owner))) to = f->pos;
            huddle(*f, to, now_ + secs(9));
        }
    } else ring(band, t.pos, now_ + secs(4));
}

void World::huddle(Entity& e, Vec2 to, uint32_t until) {
    const Type habit = e.lastWork;
    const Vec2 home = e.home;
    const Type from = e.cargoFrom;
    const Id site = e.task == Task::Build || e.task == Task::Hold ? e.target : Id{};
    idle(e);
    e.cargoFrom = from;
    e.lastWork = habit;
    e.home = habit == Type::None ? e.pos : home;
    e.task = Task::Hold;
    e.target = site;                                                // to go on with afterwards
    e.spell = until;
    if (distance(e.pos, to) > 0.3_fx) walkTo(e, to);
}

// Back to back, spears outwards; children in the middle.
void World::ring(const std::vector<Entity*>& band, Vec2 mid, uint32_t until) {
    const int n = static_cast<int>(std::count_if(band.begin(), band.end(), [&](const Entity* e) { return !child(*e); }));
    const Fixed r = n < 2 ? 0_fx : 0.4_fx + Fixed::ratio(n, 9);
    int i = 0;
    for (Entity* e : band) {
        Vec2 to = mid;
        if (!child(*e)) {
            const Fixed a = Fixed::ratio(6283 * i++, 1000 * n);
            to = mid + Vec2{sin(a), cos(a)} * r;
        }
        if (!walkable(tileOf(to))) to = mid;
        huddle(*e, to, until);
    }
}

void World::hold(Entity& e) {
    if (e.step < e.path.size() && e.stuck < 30) { follow(e); return; }
    halt(e);
    const Entity* foe = nullptr;
    Fixed near = 9;
    nearby(e.pos, 9, [&](const Entity& f) {
        if (!hunts(f, e.owner) && !(menaces(f, e.owner) && e.wary > now_)) return;
        if (const Fixed d = distance(f.pos, e.pos); d < near) { near = d; foe = &f; }
    });
    if (foe && e.spell != kForever) e.spell = std::max(e.spell, now_ + secs(3));
    if (!foe && e.spell <= now_) {                                  // over: back to work
        const Type habit = e.lastWork;
        const Entity* site = find(e.target);
        const Id go = site && site->owner == e.owner && isBuilding(site->type) && (!site->built() || site->undone) ? site->id : Id{};
        idle(e);
        e.lastWork = habit;
        if (e.gift != Gift::None) e.task = Task::Visit;
        else if (meeting_.on && std::find(meeting_.guests.begin(), meeting_.guests.end(), e.id) != meeting_.guests.end()) e.task = Task::Meet;
        else if (go) { e.task = Task::Build; e.target = go; }
        else if (e.cargo) e.task = Task::Return;
        else if (habit != Type::None) e.task = Task::Gather;
        return;
    }
    if (e.work == Work::Brace) e.work = Work::None;
    if (!foe) return;
    Entity& f = *get(foe->id);
    if (e.work == Work::Throw) { hurl(e, f); return; }
    turnTo(e, f.pos);
    if (child(e)) return;
    const bool atMe = f.rushing > now_ && f.target == e.id;
    // As long as it only threatens nobody provokes it.
    if ((f.task == Task::Attack || isHuman(f.type)) && !atMe && !e.cooldown && near < def(e.type).range + 0.4_fx && (!isHuman(f.type) || e.darts) && clearThrow(e, f, 8)) {
        e.work = Work::Throw;
        e.workTick = 0;
        return;
    }
    if (isHuman(f.type) && !e.darts && near < 1.3_fx) { grapple(e, f); return; }
    e.work = Work::Brace;
}

// It has made its choice, but not up its mind.
void World::menace(Entity& e) {
    Entity* t = get(e.target);
    if (!t || !isHuman(t->type) || t->downed() || t->within || distance(e.pos, e.home) > 17 || firelit(t->pos) || firelit(e.pos)) { slink(e, 12, false); return; }
    const Fixed d = distance(e.pos, t->pos);
    const Vec2 to = normalize(t->pos - e.pos);
    const bool beat = (now_ + e.id.v) % 10 == 0;
    if (beat && !e.aggressive)
        for (uint16_t s : actors_)
            if (const Entity& f = ents_[s]; f.owner == t->owner && isHuman(f.type) && !f.downed() && distance(f.pos, e.pos) < notice(f, e)) { alarm(e, *t); e.spell = now_ + secs(4); break; }
    turnTo(e, t->pos);
    if (e.type == Type::Bear) {
        if (d > 5.5_fx) slink(e, 40, false);                        // that was all it asked for
        else if (d < 1.7_fx) lunge(e, t->id);
        else if (e.spell <= now_) {
            if (company(t->pos, t->owner) >= 6) slink(e, 40, true);
            else lunge(e, t->id);
        }
        return;
    }
    int kin = 0;
    nearby(e.pos, 8, [&](const Entity& f) { kin += f.type == e.type && f.task != Task::Flee; });
    if (e.type == Type::Lion) {
        if (!e.aggressive) {                                        // belly to the ground, step by step
            if (d < 3) lunge(e, t->id);
            else if (e.spell <= now_ || d > 11) slink(e, 25, false);
            else sidestep(e, to * 0.45_fx);
        } else if (beat && e.spell <= now_ + secs(2)) {
            if (company(t->pos, t->owner) >= kin * (dark() ? 4 : 3)) { if (e.spell <= now_) slink(e, 40, true); }
            else lunge(e, t->id);
        }
        return;
    }
    // Wolves go round and round, and look for the one who is alone, hurt or running.
    const Vec2 round = Vec2{to.y, -to.x} * (e.seed % 2 ? 1 : -1);
    sidestep(e, normalize(round + to * clamp(d - 3.2_fx, -1, 1)) * 0.6_fx);
    turnTo(e, e.pos + round + to * 0.5_fx);
    if (!beat || e.spell > now_ + secs(10)) return;
    const int guard = company(t->pos, t->owner);
    const bool easy = child(*t) || t->hp * 2 < def(t->type).hp || t->task == Task::Flee || t->task == Task::Move;
    if (d < 6 && kin * 2 + winter() + easy > guard) {
        const Id prey = t->id;
        nearby(e.pos, 8, [&](Entity& f) { if (f.type == Type::Wolf && f.task == Task::Menace) lunge(f, prey); });
    } else if (e.spell <= now_) slink(e, 40, true);
}

// The blow lands, or the beast has run onto a spear.
void World::pounce(Entity& b, Entity& t) {
    int harm = def(b.type).damage;
    const bool rush = b.rushing > now_, unseen = preys(b.type) && !b.aggressive && rush;
    b.rushing = 0;
    if (b.type == Type::Bear && rush && b.hp == def(b.type).hp && t.task != Task::Attack && rng_.range(0, 99) < 60) {   // most charges are meant to frighten
        slink(b, 40, true);
        return;
    }
    if (unseen) harm = harm * 7 / 4;
    else if (rush) harm = harm * 3 / 2;
    const bool ready = t.task == Task::Hold && t.path.empty() && !child(t);
    if (rush && !unseen && (ready || t.work == Work::Brace) && dot(t.facing, normalize(b.pos - t.pos)) > 0.3_fx) {
        const int others = std::max(0, company(t.pos, t.owner) - 2);
        const int luck = (ready ? 65 : 30) + std::min(others, 4) * 6 - (t.type == Type::Hunter ? 0 : 25);
        if (rng_.range(0, 99) < luck) {
            emit({.kind = Event::Impaled, .player = t.owner, .at = b.pos, .who = t.id, .target = b.id, .type = b.type});
            const Id beast = b.id;
            hurt(b, t.type == Type::Hunter ? spitted(b.type) : spitted(b.type) * 6 / 10, Cause::Spear, t.id);
            harm /= 3;
            if (const Entity* still = get(beast); !still || !isAnimal(still->type)) return;
        }
    } else if (ready) harm = harm * 2 / 3;
    hurt(t, harm, Cause::Claws, b.id);
}

// No beast wants to die for a meal. In its den it fights to the end.
bool World::quails(const Entity& b) const {
    if (!preys(b.type) || distance(b.pos, b.home) < 5) return false;
    return b.hp * (b.type == Type::Wolf ? 2 : b.type == Type::Lion ? 3 : 4) < def(b.type).hp;
}

}  // namespace sim
