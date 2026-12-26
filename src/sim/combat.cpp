// Fighting, plundering, and what it means to be hurt.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

// Every tribe hides enough for one evening and a night's fire. The rest is there for the taking.
int World::open(uint8_t owner, Res r) const {
    const Player& pl = player(owner);
    return std::max(0, r == Res::Food ? pl.eats() + pl.raw - cold(owner) - mealFor(owner) : r == Res::Wood ? pl.wood - 40 : pl.stone);
}

// What a thief would take from this store: food if there is plenty, but one in three has an eye for flint.
std::optional<Res> World::prize(const Entity& thief, const Entity& store) const {
    if (!store.owner || store.owner == thief.owner || !store.built()) return {};
    constexpr Res wish[2][3] = {{Res::Food, Res::Stone, Res::Wood}, {Res::Stone, Res::Food, Res::Wood}};
    for (const int enough : {kLoot, 10})  // rather full arms of something else than half a load
        for (Res r : wish[thief.seed % 3 == 0])
            if (accepts(store.type, r) && open(store.owner, r) + (r == Res::Food ? store.amount : 0) >= enough) return r;
    return {};
}

void World::plunder(Entity& e, Entity& store) {
    auto away = [&] {
        idle(e);
        e.lastWork = Type::None;
        e.task = Task::Return;
    };
    if (!e.hasLoot()) e.cargo = 0;
    if (e.cargo >= kLoot) { away(); return; }
    if (!approach(e, store, kBuildReach)) return;
    if (!e.cargo) {
        e.cargoRes = *prize(e, store);
        e.cargoFrom = Type::Hearth;
        // Hides and furs over the shoulder, bones in the belt.
        Parts& have = players_[store.owner].parts;
        const Parts grab{std::min(have.hide, 5), std::min(have.fur, 4), std::min(have.bone, 4), std::min(have.ivory, 2)};
        have.add(grab, -1);
        e.parts.add(grab);
    }
    e.work = Work::Swing;
    turnTo(e, store.pos);
    e.workTick = (e.workTick + 1) % 30;
    if (e.workTick % 10) return;
    const int n = accepts(store.type, e.cargoRes) ? std::min({6, open(store.owner, e.cargoRes) + (e.cargoRes == Res::Food ? store.amount : 0), kLoot - e.cargo}) : 0;
    if (!n) { away(); return; }
    if (!e.cargo) rouse(store.owner, store.pos);
    if (!e.cargo) esteem(store.owner, -15);
    if (!e.cargo) emit({.kind = Event::Robbed, .player = store.owner, .at = store.pos, .who = e.id, .target = store.id, .type = signOf(e.cargoRes)});
    // First the winter store, then the meat still waiting for the fire, then what is in daily use.
    Player& robbed = players_[store.owner];
    const int smoked = e.cargoRes == Res::Food ? std::min(n, store.amount) : 0;
    const int uncooked = e.cargoRes == Res::Food ? std::min(n - smoked, robbed.raw) : 0;
    store.amount -= smoked;
    robbed.raw -= uncooked;
    if (e.cargoRes == Res::Food) robbed.eat(n - smoked - uncooked);
    else (e.cargoRes == Res::Wood ? robbed.wood : robbed.stone) -= n;
    e.cargo += n;
}

void World::fight(Entity& e) {
    Entity* t = get(e.target);
    if (e.aggressive && e.type == Type::Hunter && e.hp * 5 < def(e.type).hp * 2) {  // a raider this badly hurt runs for home, loot or no loot
        for (uint16_t slot : actors_)
            if (const Entity& b = ents_[slot]; b.owner == e.owner && b.type == Type::Hearth && distance(b.pos, e.pos) > 20) {
                if (t && isHuman(t->type) && !e.hasLoot() && !e.scared(now_)) { flee(e, *t); return; }
                const Vec2 at = b.pos + Vec2{0, 3};
                if (e.hasLoot()) { idle(e); e.lastWork = Type::None; e.task = Task::Return; }
                else { idle(e); e.lastWork = Type::None; e.pushed = true; e.task = Task::Move; walkTo(e, at); }
                return;
            }
    }
    if (t && t->type == Type::Carcass && (e.type == Type::Gatherer || e.lastWork == Type::Carcass || e.lastWork == Type::Seal)) {
        e.work = Work::None;
        e.lastWork = t->was == Type::Seal ? Type::Seal : Type::Carcass;
        e.home = t->pos;
        e.task = Task::Gather;
        return;
    }
    if (!t || t->type == Type::Carcass || t->downed() || t->within) {
        const bool march = e.aggressive;
        const Type habit = e.lastWork;
        const Vec2 to = e.home;
        idle(e);
        if (march) { e.task = Task::Move; e.aggressive = true; walkTo(e, to); }
        else if (habit != Type::None) e.task = Task::Gather;
        return;
    }
    // A chase has to end somewhere, unless it was ordered as a march. Nobody lets go of bleeding prey so soon.
    const bool bleeding = t->type == Type::Deer && t->hp * 2 < def(t->type).hp;
    if (!e.aggressive && isMobile(t->type) && distance(t->pos, e.home) > (bleeding ? 26 : 17)) {
        const Type habit = e.lastWork;
        const Vec2 post = e.home;
        idle(e);
        e.lastWork = habit;
        if (habit != Type::None) e.task = Task::Gather;
        else { e.task = Task::Move; walkTo(e, post); }
        return;
    }
    if (e.aggressive && !isBarrier(t->type) && (now_ + e.id.v) % 20 == 0 && e.work == Work::None && !reachable(e.pos, *t, peopleOf(e.owner)))
        if (Entity* wall = breach(e, t->pos)) { begin(e, Task::Attack, wall->id); return; }
    // On a march the stores are for plundering. Only a direct order tears them down.
    if (e.aggressive && e.type == Type::Hunter && isBuilding(t->type) && (e.hasLoot() || prize(e, *t))) { plunder(e, *t); return; }
    if (isHuman(t->type) && e.work != Work::Throw) {
        const Fixed off = gap(e.pos, *t);
        if (!e.aggressive && t->scared(now_) && distance(t->pos, e.home) > 9) { idle(e); return; }     // they have had enough
        if (!e.darts && off > 2.5_fx && e.work == Work::None && fetch(e, 8)) return;
        if (!e.darts || off < 0.9_fx || e.work == Work::Swing) { grapple(e, *t); return; }
        if (e.cooldown > 0 && e.wavers(now_) && off < 4 && now_ % 2) {  // still throwing, but giving ground
            halt(e);
            sidestep(e, normalize(e.pos - t->pos));
            return;
        }
    }
    if (e.work == Work::Brace) e.work = Work::None;
    if (isAnimal(t->type) && t->type != Type::Deer && e.work == Work::None && t->task == Task::Attack) {
        if (e.type == Type::Hunter && t->target == e.id && t->rushing > now_) {   // it comes: butt in the ground, point up
            halt(e);
            turnTo(e, t->pos);
            e.work = Work::Brace;
            return;
        }
        const Vec2 from = normalize(e.pos - t->pos);
        if (e.cooldown > 4 && t->target != e.id && dot(t->facing, from) > -0.3_fx && distance(e.pos, t->pos) < 6) {   // it is busy with somebody else: round to its flank
            halt(e);
            sidestep(e, normalize(Vec2{from.y, -from.x} * (t->facing.x * from.y > t->facing.y * from.x ? -1 : 1) + from * (distance(e.pos, t->pos) < 3 ? 0.5_fx : 0_fx)));
            turnTo(e, t->pos);
            return;
        }
    }
    const Def& d = def(e.type);
    const Player& pl = player(e.owner);
    const bool atlatl = e.type == Type::Hunter && pl.has(Tech::Atlatl);
    const Fixed pace = atlatl ? 10 : 8;
    if (e.work != Work::Throw) {
        // From above a spear carries further.
        const Fixed rise = clamp((map_.height(e.pos) - map_.height(t->pos)) * 0.5_fx, -0.8_fx, 1.6_fx);
        Fixed far = d.range + (atlatl ? 2 : 0) + rise;
        if (const Fixed g = gap(e.pos, *t); !e.cooldown && g <= far + 0.5_fx && g > 0.7_fx && !clearThrow(e, *t, pace)) {
            far = g * 0.6_fx;                                       // something in the way: closer
            if (e.stuck > 100) {                                    // no way closer either: let it go
                const Type habit = e.lastWork;
                idle(e);
                if (habit != Type::None) e.task = Task::Gather;
                return;
            }
        }
        if (!approach(e, *t, far) || e.cooldown > 0) return;
        e.work = Work::Throw;
        e.workTick = 0;
    }
    hurl(e, *t);
}

// 18 ticks from cocking the arm to standing ready again.
void World::hurl(Entity& e, Entity& t) {
    const Def& d = def(e.type);
    const Player& pl = player(e.owner);
    const bool atlatl = e.type == Type::Hunter && pl.has(Tech::Atlatl);
    turnTo(e, t.pos);
    ++e.workTick;
    if (e.workTick == 9) {
        int dmg = d.damage + (atlatl ? 3 : 0);
        if (isBuilding(t.type)) dmg = std::max(1, dmg / 3);
        if (pl.owed) dmg = std::max(1, dmg * 3 / 4);
        if (!isHuman(t.type) || e.darts) throwSpear(e, t, dmg, atlatl ? 10 : 8);
        e.cooldown = d.reload;
    }
    if (e.workTick >= 18) { e.work = Work::None; e.workTick = 0; }
}

void World::hurt(Entity& v, int damage, Cause cause, Id by) {
    if (v.downed()) return;
    if (v.type == Type::Bear && winter() && v.task == Task::Idle) damage *= 3;  // speared in its sleep
    if (v.type == Type::Seal && v.task != Task::Flee) damage *= 2;  // it had not seen a thing
    if (v.type == Type::Hunter && damage > 2 && players_[v.owner].has(Tech::Shields)) damage = damage * 3 / 4;
    const Entity* a = get(by);
    if (a && isHuman(a->type) && isAnimal(v.type) && v.type != Type::Deer && cause == Cause::Spear && dot(v.facing, normalize(a->pos - v.pos)) < 0) damage = damage * 3 / 2;   // behind the ribs
    if (a && isHuman(a->type) && isHuman(v.type) && a->owner != v.owner) {
        if (v.wary <= now_ && !child(v)) {                          // out of nowhere
            damage *= 2;
            shock(v, 25);
            emit({.kind = Event::Ambushed, .player = v.owner, .at = v.pos, .who = by, .target = v.id});
        }
        shock(v, damage);
    }
    if (a && a->owner && isHuman(v.type) && a->owner != v.owner && !v.aggressive && !v.hasLoot()) esteem(v.owner, v.hp <= damage ? -20 : -5);
    v.hp -= damage;
    if (a) emit({.kind = Event::Hit, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type, .value = damage, .cause = cause});
    if (v.owner && a && a->owner != v.owner)
        emit({.kind = Event::UnderAttack, .player = v.owner, .at = v.pos, .target = v.id});
    if (a && a->owner && v.owner && a->owner != v.owner) rouse(v.owner, v.pos);
    if (!a && v.owner && v.hp > 0 && isBuilding(v.type) && (cause == Cause::Trunk || cause == Cause::Rock)) emit({.kind = Event::Crushed, .player = v.owner, .at = v.pos, .target = v.id, .type = v.type, .value = damage, .cause = cause});
    if (v.hp <= 0) {
        if (isHuman(v.type)) collapse(v, cause, by);
        else perish(v, cause, by);
    } else if (a) {
        if (isHuman(v.type)) stand(v, *a, damage);
        else if (isAnimal(v.type)) stampede(v, *a);
    }
}

// A person at the end of their strength is not dead yet.
void World::collapse(Entity& v, Cause cause, Id by) {
    const Entity* a = get(by);
    idle(v);
    v.hp = 0;
    v.task = Task::Down;
    v.downedAt = now_;
    v.tended = 0;
    v.bearer = {};
    v.trapped = 0;
    v.harm = cause;
    if (v.falls < 100) ++v.falls;
    if (v.hasLoot() && a && a->owner && a->owner != v.owner) {  // the thief is caught: everything goes back
        put(a->owner, v.cargoRes, v.cargo);
        players_[a->owner].parts.add(v.parts);
        emit({.kind = Event::Recovered, .player = a->owner, .at = v.pos, .who = by, .target = v.id, .type = signOf(v.cargoRes), .value = v.cargo});
    }
    v.cargo = 0;
    v.gift = Gift::None;
    v.parts = {};
    if (a && a->owner && a->owner != v.owner)
        nearby(v.pos, 8, [&](Entity& f) { if (f.owner == v.owner && f.id != v.id && isHuman(f.type)) shock(f, 18); });
    emit({.kind = Event::Downed, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type, .value = cause == Cause::Hunger, .cause = cause});
}

// The end of a beast or a building.
void World::perish(Entity& v, Cause cause, Id by) {
    const Entity* a = get(by);
    emit({.kind = Event::Death, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type, .cause = cause});
    if (v.built() && a && a->owner && a->owner != v.owner)  // a store in ruins hides nothing: everybody near fills their arms at once
        for (uint16_t slot : actors_) {
            Entity& h = ents_[slot];
            if (h.owner != a->owner || h.type != Type::Hunter || h.downed() || gap(h.pos, v) > 7) continue;
            const Res order[3] = {Res::Food, Res::Stone, Res::Wood};
            for (Res r : order) {
                Player& theirs = players_[v.owner];
                const int have = r == Res::Food ? theirs.eats() : r == Res::Wood ? theirs.wood : theirs.stone;
                if (!accepts(v.type, r) || have < 10) continue;
                idle(h);
                h.lastWork = Type::None;
                h.cargo = std::min(have, kLoot);
                h.cargoRes = r;
                h.cargoFrom = Type::Hearth;
                h.task = Task::Return;
                if (r == Res::Food) theirs.eat(h.cargo);
                else (r == Res::Wood ? theirs.wood : theirs.stone) -= h.cargo;
                break;
            }
        }
    if (v.type == Type::Cave) { v.owner = 0; v.hp = def(v.type).hp; return; }  // rock does not fall; its people are driven out
    if (isBarrier(v.type)) emit({.kind = Event::Breached, .player = v.owner, .at = v.pos, .who = by, .type = v.type});
    if (!isAnimal(v.type)) { remove(v); return; }
    if (v.type == Type::Seal) seals_ = std::max(0, seals_ - 1);
    if (v.type == Type::Wolf)                                       // one of them dead is one too many
        nearby(v.pos, 9, [&](Entity& w) { if (w.type == Type::Wolf && w.id != v.id && distance(w.pos, w.home) > 5) slink(w, 60, true); });
    if (a && a->owner && !connected(a->pos, v.pos, 0, 0.6_fx, peopleOf(a->owner)))      // it staggers its last few steps, not into a thicket
        if (const auto open = nearestConnected(a->pos, v.pos, peopleOf(a->owner)); open && distance(center(*open), v.pos) < 4) v.pos = center(*open);
    v.was = v.type;
    v.amount = def(v.type).amount * (winter() && v.type != Type::Bear ? 2 : 3) / 3;  // winter game is lean; a sleeping bear is not
    v.parts = def(v.type).parts;
    constexpr int fatness[] = {25, 60, 100, 40};                    // percent: thin in spring, sleek in autumn
    if (v.type != Type::Bear && v.type != Type::Seal) v.parts.fat = v.parts.fat * fatness[static_cast<int>(season())] / 100;
    v.hp = 0;
    v.trapped = 0;
    idle(v);
    v.type = Type::Carcass;
    v.born = now_;
}

// Somebody was struck: run, hold on to the loot, or stand together.
void World::stand(Entity& v, const Entity& a, int damage) {
    const Id by = a.id;
    if (rng_.range(0, 99) < damage) sicken(v);  // deep wounds turn bad
    const bool raider = a.type == Type::Hunter && a.owner != v.owner && a.aggressive;
    if (child(v) || (raider && v.type == Type::Gatherer && v.task != Task::Attack)) {  // no match for spears: run for the fire
        if (const Entity* home = nearestShelter(v, true)) {
            idle(v);
            v.task = Task::Move;
            walkTo(v, home->pos + normalize(v.pos - home->pos) * 2);
        }
        return;
    }
    if (isAnimal(a.type) && company(v.pos, v.owner, 6) < match(a)) {   // too few to go for it: close ranks, and call for the hunters
        std::vector<Entity*> band;
        nearby(v.pos, 6, [&](Entity& f) {
            const bool free = f.task == Task::Idle || f.task == Task::Gather || f.task == Task::Warm || f.task == Task::Supper || f.id == v.id;
            if (f.owner == v.owner && isHuman(f.type) && answers(f, v.pos) && !f.downed() && !f.within && free && f.task != Task::Hold && f.task != Task::Tend && !(f.id == v.id && f.pushed && f.task != Task::Idle && f.task != Task::Gather)) band.push_back(&f);
        });
        ring(band, v.pos, now_ + 5 * kTicksPerSecond);
        for (uint16_t slot : actors_)
            if (Entity& f = ents_[slot]; f.owner == v.owner && f.type == Type::Hunter && f.task == Task::Idle && !f.sick && !f.scared(now_) && distance(f.pos, v.pos) < 14) { f.home = f.pos; begin(f, Task::Attack, by); }
        return;
    }
    if (a.owner != v.owner) {  // the band stands together
        for (uint16_t slot : actors_) {
            Entity& f = ents_[slot];
            if (f.id == v.id || f.owner != v.owner || !isHuman(f.type) || f.downed() || child(f) || f.sick || f.scared(now_) || (raider && f.type == Type::Gatherer)) continue;
            const bool busy = f.task == Task::Attack || f.task == Task::Move || f.task == Task::Tend || f.task == Task::Rest || f.task == Task::Hold || f.hasLoot();
            if (busy || distance(f.pos, v.pos) > (f.type == Type::Hunter ? 13 : 7)) continue;
            f.home = f.lastWork == Type::None ? f.pos : f.home;
            begin(f, Task::Attack, by);
        }
    }
    if (v.task == Task::Tend || v.task == Task::Learn || v.scared(now_)) return;
    if (const Entity* store = get(v.target); v.task == Task::Attack && isHuman(a.type) && store && isBuilding(store->type)) {
        v.work = Work::None;            // caught at it: run with what there is, or turn and fight
        halt(v);
        if (v.hasLoot()) v.task = Task::Return, v.lastWork = Type::None, v.aggressive = false;
        else v.target = by;
        return;
    }
    const bool free = v.task == Task::Idle || ((v.type == Type::Gatherer || v.lastWork == Type::Tree) && v.task != Task::Move && v.task != Task::Attack);
    if (free) {
        if (v.lastWork == Type::None) v.home = v.pos;
        begin(v, Task::Attack, by);
    }
}

// A beast was struck: turn on the hunter, or run, and the herd with it.
void World::stampede(Entity& v, const Entity& a) {
    const Id by = a.id;
    const Vec2 from = a.pos;
    if (quails(v)) {
        if (v.task != Task::Flee) slink(v, 30, true);
        return;
    }
    // Cornered by several, a beast does not stay with the first one.
    if (v.task == Task::Attack && v.type != Type::Deer && v.target != by && distance(from, v.pos) < 6 && rng_.range(0, 99) < 35) {
        v.target = by;
        halt(v);
    }
    for (uint16_t slot : actors_) {  // the herd reacts as one
        Entity& h = ents_[slot];
        if (h.type != v.type || distance(h.pos, v.pos) > 5) continue;
        if (h.task == Task::Attack || (h.task == Task::Flee && quails(h))) continue;
        h.work = Work::None;
        if (h.type == Type::Deer) {
            h.task = Task::Flee;
            if (overTheEdge(h, normalize(h.pos - from))) continue;
            walkTo(h, bolt(h, normalize(h.pos - from), rng_.between(4, 7)));
        } else {
            h.aggressive = true;                                    // everybody knows by now
            lunge(h, by);
        }
    }
}

}  // namespace sim
