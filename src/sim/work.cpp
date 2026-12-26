// Gathering, building, keeping fires, and what buildings and resources do by themselves.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

namespace {

constexpr Fixed reachFor(Type t) {
    switch (t) {
        case Type::Shoal: return 0.95_fx;
        case Type::Tree: return 0.6_fx;
        case Type::Reeds: return 0.5_fx;
        case Type::Carcass: return 0.3_fx;
        default: return 0.42_fx;
    }
}

}  // namespace

void World::gather(Entity& e) {
    if (e.lastWork == Type::Snare) { trap(e); return; }
    Entity* r = get(e.target);
    if (e.lastWork == Type::Seal && (!r || r->type != Type::Carcass || r->amount <= 0)) { waitForSeal(e); return; }
    if (e.stuck > 80 && r) { r = nullptr; e.stuck = 0; }  // cannot get at this one, try a neighbour
    if (!r || !isResource(r->type) || r->amount <= 0 || !ripe(r->type)) {
        e.work = Work::None;
        r = e.cargo >= carryLimit(e) ? nullptr : nearestResource(e, e.lastWork, e.home, e.rounds ? 3 : 13);
        if (!r && !e.cargo && e.rounds) { e.rounds = false; e.lastWork = Type::Snare; e.target = {}; return; }
        if (!r && !e.cargo && isPlant(e.lastWork))              // whoever gathers plants knows what else is in season
            for (const Type t : {Type::BerryBush, Type::Hazel, Type::Reeds})
                if (!r && (r = nearestResource(e, t, e.home, 20))) e.lastWork = t;
        if (!r) {
            if (e.cargo) { e.task = Task::Return; e.target = {}; halt(e); }
            else {
                emit({.kind = Event::NoWork, .player = e.owner, .at = e.pos, .target = e.id, .type = e.lastWork});
                idle(e);
                e.lastWork = Type::None;
            }
            return;
        }
        e.target = r->id;
        halt(e);
        e.home = r->pos;
        if (isAnimal(r->type)) { e.task = Task::Attack; return; }
    }
    if (!approach(e, *r, reachFor(r->type))) {
        e.work = Work::None;
        e.workTick = 0;
        return;
    }
    if (r->falling()) {  // stand back and watch it come down
        e.work = Work::None;
        e.workTick = 0;
        return;
    }
    const Player& pl = player(e.owner);
    const Stroke stroke = strokeFor(r->type);
    int speed = 1;
    if (r->type == Type::Tree && pl.has(Tech::HaftedAxe) && now_ % 3 == 0) ++speed;
    if (r->type == Type::Flint && pl.has(Tech::BonePicks) && now_ % 3 == 0) ++speed;
    if (pl.has(Tech::ToolAge) && now_ % 5 == 0) ++speed;
    if ((pl.owed || pl.lean > 1) && now_ % 3 == 0) --speed;
    if (e.missing > now_ ? now_ % 2 == 0 : pl.grief && now_ % 4 == 0) --speed;    // hard to swing an axe with a heavy heart, and harder if it was one's own
    if ((e.sick || child(e) || (e.type == Type::Hunter && r->type == Type::Tree)) && now_ % 2 == 0) --speed;  // a spear is no axe
    speed = std::max(speed, 0);
    e.work = Work::Swing;
    const int before = e.workTick;
    e.workTick += speed;
    if (before < stroke.strike && e.workTick >= stroke.strike) {
        const Def& rd = def(r->type);
        if (e.cargo && (e.cargoRes != rd.res)) e.cargo = 0;
        e.cargoRes = rd.res;
        e.cargoFrom = r->type;
        emit({.kind = Event::Strike, .player = e.owner, .at = r->workPos(), .who = e.id, .target = r->id, .type = r->type});
        if (r->type == Type::Tree && !r->felled()) {
            e.lastStrikeHit = true;
            if (++r->fell >= kFellStrokes) {
                fell(*r, normalize(r->pos - e.pos), e.pos, e.owner);
                emit({.kind = Event::TreeCracks, .at = r->pos, .target = r->id});
            }
        } else {
            const bool fishing = r->type == Type::Shoal;
            e.lastStrikeHit = !fishing || rng_.range(0, 99) < (pl.has(Tech::BoneHooks) ? 90 : 62) / (winter() ? 2 : 1);  // through a hole in the ice
            if (e.lastStrikeHit) {
                const int got = std::min({stroke.yield + (fishing && pl.has(Tech::Harpoons) ? 3 : 0) + (fishing && season() == Season::Spring ? 4 : 0), r->amount, carryLimit(e) - e.cargo});
                e.cargo += got;
                r->amount -= got;
                auto take = [&](int Parts::*what) {
                    if (r->parts.*what <= 0) return false;
                    --(r->parts.*what);
                    ++(e.parts.*what);
                    return true;
                };
                if (got && r->type == Type::Carcass && !take(&Parts::hide) && !take(&Parts::fur) && !take(&Parts::bone) && !take(&Parts::ivory)) take(&Parts::fat);
            }
            if (fishing) emit({.kind = e.lastStrikeHit ? Event::FishCaught : Event::FishMissed, .at = r->pos, .who = e.id});
        }
    }
    if (e.workTick >= stroke.cycle) {
        e.workTick = 0;
        if (e.cargo >= carryLimit(e)) {
            e.work = Work::None;
            e.task = Task::Return;
            halt(e);
        }
    }
}

// Trees come down away from the axe, but a good cutter steers them clear of huts, people and other trees.
void World::fell(Entity& tree, Vec2 away, Vec2 from, uint8_t owner) {
    tree.fellAt = now_;
    tree.hinge = {0.05_fx, 0.10_fx};
    const Vec2 side{away.y, -away.x};
    const Vec2 tries[] = {away * 2 + side, away * 2 - side, away + side * 2, away - side * 2, side * 2 - away, side * -2 - away};
    tree.fallDir = normalize(tries[0]);
    tree.log = tree.pos;
    const Fixed length = trunkLength(tree.seed);
    int least = 1000;
    for (const Vec2 t : tries) {
        const Vec2 dir = normalize(t), at = tree.pos + dir * 1.15_fx;
        if (!walkable(tileOf(at)) || !clearLine(at, at + dir * 0.4_fx, peopleOf(owner))) continue;
        if (!connected(from, center(tileOf(at)), 0, 0, peopleOf(owner))) continue;  // not into a thicket where nobody can get at it
        int harm = 0;
        for (Fixed s = 1.5_fx; s < length; s += 0.6_fx)
            if (const Entity* o = occupantOf(tileOf(tree.pos + dir * s))) harm += isBuilding(o->type) ? (o->owner == owner ? 12 : 0) : 1;
        nearby(tree.pos + dir * (length / 2), length / 2, [&](const Entity& e) {
            const Vec2 d = e.pos - tree.pos;
            if (e.owner == owner && dot(d, dir) > 0 && abs(d.x * dir.y - d.y * dir.x) < 0.8_fx) harm += 4;
        });
        if (harm >= least) continue;
        least = harm;
        tree.fallDir = dir;
        tree.log = at;
    }
}

void World::bringHome(Entity& e) {
    e.work = Work::None;
    if (player(e.owner).marching && !e.hasLoot()) { stow(e); return; }
    Entity* d = nearestDropoff(e, e.cargoRes);
    if (!d) { idle(e); return; }
    if (!approach(e, *d, kBuildReach)) return;
    if (e.hasLoot()) {
        players_[e.owner].parts.add(e.parts);
        put(e.owner, e.cargoRes, e.cargo);
        emit({.kind = Event::Looted, .player = e.owner, .at = d->pos, .who = e.id, .target = d->id, .type = signOf(e.cargoRes), .value = e.cargo, .parts = e.parts});
        emit({.kind = Event::Stolen, .player = static_cast<uint8_t>(3 - e.owner), .at = d->pos, .who = e.id, .type = signOf(e.cargoRes), .value = e.cargo, .parts = e.parts});
        e.parts = {};
        e.cargo = 0;
        idle(e);
        return;
    }
    Player& pl = players_[e.owner];
    const int n = e.cargo;
    pl.parts.add(e.parts);
    e.parts = {};
    pl.gathered[static_cast<int>(e.cargoRes)] += n;
    emit({.kind = Event::Deposit, .player = e.owner, .at = d->pos, .who = e.id, .target = d->id, .type = e.cargoFrom, .value = n});
    shelve(pl, e.cargoFrom, n);
    e.cargo = 0;
    e.task = e.lastWork == Type::None ? Task::Idle : Task::Gather;
}

void World::put(uint8_t owner, Res r, int n) {
    shelve(players_[owner], r == Res::Food ? Type::None : signOf(r), n);
}

void World::construct(Entity& e) {
    Entity* b = get(e.target);
    if (!b || !isBuilding(b->type)) { moveOn(e, Type::None, e.pos); return; }
    if (b->type == Type::Cave && b->owner != e.owner) {
        if (b->owner) { idle(e); return; }
        if (!approach(e, *b, kBuildReach)) return;
        if (denned(*b)) {
            emit({.kind = Event::Denied, .player = e.owner, .at = b->pos, .value = static_cast<int>(Deny::Den)});
            idle(e);
            return;
        }
        e.work = Work::Swing;
        turnTo(e, b->pos);
        if (++e.workTick < 5 * kTicksPerSecond) return;
        b->owner = e.owner;
        b->hp = def(Type::Cave).hp;
        emit({.kind = Event::Built, .player = e.owner, .at = b->pos, .who = b->id, .type = Type::Cave});
        idle(e);
        return;
    }
    if (b->undone) { dismantle(e, *b); return; }
    if (b->built() && b->hp >= def(b->type).hp) { moveOn(e, b->type, b->pos); return; }
    if (!approach(e, *b, kBuildReach)) { e.work = Work::None; return; }
    e.work = Work::Swing;
    if (++e.workTick >= 24) e.workTick = 0;
    if (e.workTick == 13)
        emit({.kind = Event::Strike, .player = e.owner, .at = e.pos + e.facing * 0.5_fx, .who = e.id, .target = b->id, .type = b->type});
    const int full = def(b->type).hp, make = def(b->type).makeTicks;
    if (!b->built()) {
        const int base = full / 10;
        const int before = (full - base) * std::max(b->progress, 0) / make;
        const bool sparks = b->type != Type::Campfire || !player(e.owner).marching || player(e.owner).embers;
        if (sparks || now_ % 5 == 0) dig(*b, digging(e, *b));       // without embers one drills for fire
        b->hp = std::min(full, b->hp + (full - base) * std::max(b->progress, 0) / make - before);
        if (b->built() && b->type == Type::Hearth) players_[e.owner].marching = false;
        if (!b->built()) return;
        const Type done = b->type;
        const Vec2 at = b->pos;
        if (Entity* was = get(b->target); done == Type::Campfire && was && was->type == done && was->owner == e.owner) {       // lit from the old one, which is taken up with all that still burns in it
            b->fuel = was->fuel, b->burnt = was->burnt, b->paid = was->paid;
            remove(*was);
        }
        b->target = {};
        const bool more = (isLine(done) || done == Type::Level) && std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == done && ents_[s].owner == e.owner && !ents_[s].built() && distance(ents_[s].pos, at) < 12; });
        if (!more) emit({.kind = Event::Built, .player = e.owner, .at = at, .who = b->id, .type = done});     // of a fence, once
        if (isEarthwork(done)) { remove(*b); moveOn(e, done, at); }
    } else if (now_ % 3 == 0) {
        b->hp = std::min(full, b->hp + 1);
    }
}

// What comes back when a building is taken apart: hides, furs, bones and flint as good as they were, two thirds of the wood - the rest has rotted in the
// ground or breaks - and what a fire has not burnt yet. Less if it was damaged. Where nobody has begun to build, everything.
Cost World::salvage(const Entity& b) const {
    if (b.type == Type::Campfire && b.target.v) return {};          // only moved here, and has cost nothing
    Cost c = b.paid.wood || b.paid.stone || b.paid.parts.any() ? b.paid : costOf(b.owner, b.type);      // the first ones have always stood here
    const int make = def(b.type).makeTicks, had = std::max(b.stood, b.progress), full = def(b.type).hp;
    if (had > 0) {
        const int sound = full / 10 + (full - full / 10) * had / make, good = std::min(100, b.hp * 100 / std::max(sound, 1));
        const auto left = [&](int n) { return n * good / 100; };
        c.wood = left(c.wood - c.wood * had / make / 3), c.stone = left(c.stone);
        c.parts = {left(c.parts.hide), left(c.parts.fur), left(c.parts.bone), left(c.parts.ivory), left(c.parts.fat)};
    }
    if ((b.type == Type::Hearth || b.type == Type::Campfire) && !b.burnt) c.wood += b.fuel;
    return c;
}

Deny World::canTakeDown(const Entity& b) const {
    if (b.type == Type::Cave) return Deny::Rock;
    const auto other = [&](uint16_t s) { return ents_[s].type == Type::Hearth && ents_[s].owner == b.owner && ents_[s].id != b.id && ents_[s].built() && !ents_[s].undone; };
    if (b.type == Type::Hearth && b.built() && std::none_of(actors_.begin(), actors_.end(), other)) return Deny::Last;
    return b.queue.empty() ? Deny::None : Deny::Busy;
}

// Whatever is good goes back to where it came from.
void World::reclaim(Entity& b, Id by) {
    Player& pl = players_[b.owner];
    const Cost back = salvage(b);
    pl.wood += back.wood, pl.stone += back.stone;
    pl.parts.add(back.parts);
    if (b.type == Type::Snare) pl.raw += b.amount, pl.parts.add(b.parts);      // the hare that hung in it
    if (b.type == Type::RoastPit) pl.raw += b.amount;
    emit({.kind = Event::TakenDown, .player = b.owner, .at = b.pos, .who = by, .target = b.id, .type = b.type, .value = back.wood, .parts = back.parts, .flint = back.stone});
    remove(b);
}

// Building the other way round, in a third of the time. From the first blow on nobody lives in it, and a fire is out.
void World::dismantle(Entity& e, Entity& b) {
    if (!approach(e, b, kBuildReach)) { e.work = Work::None; return; }
    e.work = Work::Swing;
    if (++e.workTick >= 24) e.workTick = 0;
    if (e.workTick == 13) emit({.kind = Event::Strike, .player = e.owner, .at = e.pos + e.facing * 0.5_fx, .who = e.id, .target = b.id, .type = b.type});
    if (b.built()) for (uint16_t s : actors_) if (ents_[s].within == b.id) ents_[s].within = {};
    b.progress = std::max(0, std::min(b.progress, def(b.type).makeTicks) - 3);
    if (b.progress) return;
    const Vec2 at = b.pos;
    reclaim(b, e.id);
    moveOn(e, Type::None, at);
}

// Faster in the dark and in the cold; out of the wind, wood lasts longer.
int World::appetite(const Entity& f, bool dark, bool cold) const {
    bool sheltered = false;
    for (uint16_t s : actors_) sheltered |= ents_[s].type == Type::Cave && ents_[s].owner == f.owner && distance(ents_[s].pos, f.pos) < 6;
    return (f.type == Type::Hearth ? 75 : 160) * (sheltered ? 3 : 2) / 2 / (dark ? 2 : 1) * 10 / (cold ? 16 : 10);
}
int World::burns(int p) const {
    const Sun sun = country().winter;
    const int dark = kDayTicks / 100 * (1000 - sun.dusk + sun.dawn) / 10;
    int wood = 0;
    for (uint16_t s : actors_)
        if (const Entity& f = ents_[s]; f.owner == p && (f.type == Type::Hearth || f.type == Type::Campfire) && f.built() && (f.type == Type::Hearth || f.lit()))
            wood += (dark / appetite(f, true, true) + (kDayTicks - dark) / appetite(f, false, true)) * (gentle_ ? 1 : kWinterFire);
    return wood;
}
// The same for fat, when there is no wood: a hearth burns three pieces in the time a lamp burns one, and the roofs want theirs for half the day.
int World::fatPerDay(int p) const {
    int fat = 0;
    for (uint16_t s : actors_)
        if (const Entity& f = ents_[s]; f.owner == p && f.built()) fat += f.type == Type::Hearth ? 3 * kDayTicks / kLampTicks : isRoof(f.type) ? kDayTicks / kLampTicks / 2 : 0;
    return fat;
}
int World::winterDays() const { return day() % 6 == 5 ? 1 : 2; }

// A fire is a hungry animal: it eats the tribe's wood, and cooks in return.
void World::burn(Entity& f) {
    if (!f.built() || !f.owner) return;                             // that one belongs to nobody, see meeting.cpp
    Player& pl = players_[f.owner];
    const bool wasLit = f.fuel > 0;
    const int before = f.fuel;
    const int bite = winter() && !gentle_ ? kWinterFire : 1, half = fuelRoom(f.type) / 2;
    if ((now_ + f.id.v) % static_cast<uint32_t>(f.burnt ? kLampTicks / 3 / kLampWood : appetite(f, dark(), winter())) == 0) f.fuel = std::max(0, f.fuel - (f.burnt ? 1 : bite));
    // On the march nobody feeds a fire that was left behind.
    const bool tended = !pl.marching || std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].owner == f.owner && isHuman(ents_[s].type) && distance(ents_[s].pos, f.pos) < 8; });
    if (const int more = std::min({bite, pl.wood, fuelRoom(f.type) - f.fuel}); more > 0 && tended && now_ % 10 == 0) { pl.wood -= more; f.fuel += more; f.burnt = false; }
    else if (f.fuel < 5 && tended && pl.parts.bone > 0 && now_ % 10 == 0) { --pl.parts.bone; f.fuel += 3; f.burnt = false; }  // greasy bones burn when the wood is gone
    else if (f.fuel < 5 && tended && pl.burnsFat() && f.type == Type::Hearth && now_ % 10 == 0) { --pl.parts.fat; f.fuel += kLampWood; f.burnt = true; }
    if (tended && !pl.wood && f.fuel <= half && before > half) emit({.kind = Event::LowFire, .player = f.owner, .at = f.pos, .who = f.id});
    if (wasLit && !f.fuel && f.type == Type::Hearth && tended) pl.dark = day();
    if (wasLit != (f.fuel > 0)) emit({.kind = f.fuel ? Event::FireLit : Event::FireOut, .player = f.owner, .at = f.pos, .who = f.id});
    // The fire cooks what the evening will take. The rest is for the racks. Cooked overnight it would be stale by morning, so what
    // lies cold in a pit stays there till then, or till noon if there is a roasting pit for it.
    if (f.fuel && pl.raw > 0 && (now_ + f.id.v) % 20 == 0 && (pl.owed || pl.food + roasted(roasting(f.owner)) < mealFor(f.owner))) {
        const bool waits = dayTick() >= kMealtime || dayTick() < kMorning ||
                           (dayTick() < kBury && std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::RoastPit && ents_[s].owner == f.owner && ents_[s].built(); }));
        if (waits && !pl.owed && pl.raw <= cold(f.owner)) return;
        --pl.raw;
        const int meal = now_ % 80 < 20 ? 2 : 1;  // cooking draws more out of the same meat
        pl.food += pl.feed(meal);
    }
}

void World::tickBuilding(Entity& b) {
    if (isRoof(b.type) && b.owner) trimLamp(b);
    if (!b.built() || b.queue.empty()) return;
    Job& j = b.queue.front();
    const int need = j.unit != Type::None ? def(j.unit).makeTicks : def(j.tech).ticks;
    // No child is born to a cold hearth or a starving tribe.
    if (j.unit == Type::Gatherer && (!b.lit() || players_[b.owner].owed)) return;
    if (j.unit == Type::Gatherer && players_[b.owner].has(Tech::Figures) && now_ % 2 == 0 && j.ticks < need) ++j.ticks;
    if (j.ticks < need) { ++j.ticks; return; }
    Player& pl = players_[b.owner];
    const Job done = j;
    if (done.unit == Type::None) {
        pl.tech[static_cast<size_t>(done.tech)] = true;
        b.queue.erase(b.queue.begin());
        emit({.kind = Event::Researched, .player = b.owner, .at = b.pos, .who = b.id, .tech = done.tech});
        return;
    }
    recountPop();
    if (pl.pop >= pl.popCap) return;  // wait for a hut
    const int mother = motherToBe(b.owner);
    if (mother < 0) return;           // ... or for whoever has her hands free
    b.queue.erase(b.queue.begin());
    // Step out on the side that faces the rally point.
    const Vec2 want = b.rally.value_or(b.pos + Vec2{0, 4});
    const int n = def(b.type).footprint;
    const Tile c = cornerFor(b.type, b.pos);
    Vec2 door = b.pos;
    Fixed best = 10000;
    for (int y = -1; y <= n; ++y)
        for (int x = -1; x <= n; ++x)
            if (const Tile t{c.x + x, c.y + y}; walkable(t) && distance(center(t), want) < best) {
                best = distance(center(t), want);
                door = center(t);
            }
    const uint8_t owner = b.owner;
    const auto rally = b.rally;
    const Id who = person(done.unit, owner, door);  // `b` may dangle from here on
    bear(*get(who), mother);
    get(who)->grownAt = now_ + kChildTicks;
    ++pl.births;
    emit({.kind = Event::Born, .player = owner, .at = door, .who = who, .target = who, .type = done.unit});
    if (!rally) return;
    Entity& e = *get(who);
    for (const Entity& r : ents_)
        if (r.id != who && (isResource(r.type) || (isAnimal(r.type))) && distance(r.pos, *rally) < 0.9_fx) {
            assign(e, r);
            return;
        }
    e.task = Task::Move;
    e.home = *rally;
    walkTo(e, *rally);
}

void World::tickResource(Entity& e) {
    if (e.falling()) swingDown(e);
    if (isPlant(e.type)) { grow(e); return; }
    if (e.amount <= 0) { remove(e); return; }
    const uint32_t beat = now_ + (e.id.v & 0xFFFF);
    if (e.type == Type::Shoal && beat % 250 == 0) e.amount = std::min(e.amount + 1, def(e.type).amount);
    if (e.type == Type::Carcass && beat % 120 == 0 && !winter()) --e.amount;  // meat does not keep, except in the frost
}

}  // namespace sim
