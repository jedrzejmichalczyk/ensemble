// A tribe on the move. The hearth is packed up and what was in the stores lies on people's backs: the stores are still
// shared by all, but they weigh, they are limited, and whoever dies takes a share along.
#include <algorithm>
#include "sim/helpers.h"
#include "sim/scenery.h"

namespace sim {

int World::burden(int p) const {
    const Player& pl = player(p);
    return pl.food + pl.berries + pl.roots + (pl.dried + pl.nuts + pl.parts.fat) / 2 + pl.raw + pl.wood + pl.stone + pl.parts.hide + pl.parts.fur + pl.parts.bone + pl.parts.ivory * 2;
}

// 1 is all that they can carry.
Fixed World::laden(int p) const {
    const Player& pl = player(p);
    return pl.marching ? min(Fixed::ratio(burden(p), std::max(1, packRoom(p))), 2) : 0_fx;
}

// With less wood it is a small one, and without any it is made of bones.
Cost World::firstFire(int p) const {
    const Player& pl = player(p);
    return pl.wood < kFirstFire / 3 && pl.parts.bone >= 12 ? Cost{0, 0, 0, {.bone = 12}} : Cost{0, std::clamp(pl.wood, kFirstFire / 3, kFirstFire), 0};
}

// The fire that made the old camp cannot be carried whole: on the march a new hearth is only a ring of stones and its first wood.
Cost World::costOf(int p, Type building) const {
    if (building == Type::Hearth && player(p).marching) return firstFire(p);
    Cost c = def(building).cost;
    if (north() >= kOpen && c.wood >= 20 && building != Type::Campfire) c.parts.bone += c.wood / 10, c.wood /= 2;     // where nothing grows, bones and tusks hold up the hides
    return c;
}

// Whoever has come as far as the last trees builds with bones, or not at all.
Tech World::needs(Type building) const { return building == Type::BoneHouse && north() >= 2 ? Tech::Count : def(building).needs; }

// `most` says what matters: BerryBush food, Tree firewood, None to go light. What does not fit stays behind; `aside` of the wood comes along in any case.
void World::packUp(Entity& hearth, Type most, int aside) {
    const uint8_t p = hearth.owner;
    Player& pl = players_[p];
    recountPop();
    for (uint16_t slot : actors_)                                   // first everybody lets go of what they do: a half-learnt hunter gives the spear back
        if (Entity& e = ents_[slot]; e.owner == p && isHuman(e.type) && !e.downed()) { idle(e); e.lastWork = Type::None; e.cargo = 0; }
    const int room = packRoom(p) * (most == Type::None ? 60 : 100) / 100 - aside, before = burden(p);
    pl.embers = hearth.lit() ? kEmberTicks : 0;
    pl.wood += hearth.fuel / 2 - aside;                             // the half-burnt logs come along
    pl.parts.hide = std::min(pl.parts.hide, 24);
    pl.parts.bone = std::min(pl.parts.bone, 12);
    pl.stone = std::min(pl.stone, 10);
    pl.parts.fat = std::min(pl.parts.fat, packRoom(p) / 8);         // what the bladders hold
    const int light = pl.parts.fat + pl.nuts + pl.dried, eats = pl.food + pl.berries + pl.roots + pl.raw + light / 2;    // dried is half the weight
    const int left = std::max(0, room - (burden(p) - eats - pl.wood));
    const int share = most == Type::BerryBush ? 75 : most == Type::Tree ? 35 : 60;
    int food = std::min(eats, left * share / 100);
    const int wood = std::min(pl.wood, left - food);
    food = std::min(eats, left - wood);                             // no empty hands
    int spare = food * 2;                                          // what feeds best for its weight goes in first
    for (int* have : {&pl.parts.fat, &pl.nuts, &pl.dried}) { *have = std::min(*have, spare); spare -= *have; }
    spare /= 2;
    for (int* have : {&pl.food, &pl.roots, &pl.berries, &pl.raw}) { *have = std::min(*have, spare); spare -= *have; }
    pl.wood = wood + aside;
    pl.marching = true;
    const Vec2 at = hearth.pos;
    remove(hearth);
    emit({.kind = Event::Packed, .player = p, .at = at, .value = std::max(0, before - burden(p))});
}

// Into the packs at once: there is no store to walk to.
void World::stow(Entity& e) {
    Player& pl = players_[e.owner];
    const int n = std::clamp(packRoom(e.owner) * 5 / 4 - burden(e.owner), 0, e.cargo);
    pl.parts.add(e.parts);
    pl.gathered[static_cast<int>(e.cargoRes)] += n;
    shelve(pl, e.cargoFrom, n);
    emit({.kind = Event::Deposit, .player = e.owner, .at = e.pos, .who = e.id, .type = e.cargoFrom, .value = n});
    e.parts = {};
    e.cargo = 0;
    e.task = e.lastWork == Type::None || !n ? Task::Idle : Task::Gather;
}

// Ten ticks' worth of walking or resting.
void World::weary(Entity& e, bool fire, bool roof) {
    if (!player(e.owner).marching) { e.tired = std::max(0, e.tired - 10); return; }
    if (e.step >= e.path.size()) { e.tired = std::max(0, e.tired - (fire ? 14 : roof ? 10 : 3)); return; }
    const auto i = static_cast<size_t>(Map::idx(tileOf(e.pos)));
    const Vec2 dir = e.facing;
    const Fixed up = clamp(map_.height(e.pos + dir * 0.5_fx) - map_.height(e.pos - dir * 0.5_fx), 0, 1.5_fx);
    const Fixed toil = 2 + laden(e.owner) * 4 + up * 12 + Fixed::ratio(ground_.snow[i], kDeepSnow) * 6 + (dark() ? 3 : 0) + storm(e.pos) * 5;
    e.tired = std::min(kSpent, e.tired + toil.floor());
}

// Somebody who is worn out, on snow or in the dark, close to a drop: sooner or later a foot slips.
void World::watchStep(Entity& e) {
    const Player& pl = player(e.owner);
    if (!pl.marching || e.pos == e.prev || (now_ + e.id.v) % 10) return;
    const auto i = static_cast<size_t>(Map::idx(tileOf(e.pos)));
    int risk = (e.tired > 700 ? 9 : 0) + (e.tired >= kSpent * 95 / 100 ? 12 : 0) + (ground_.snow[i] > 200 ? 5 : 0) + (dark() ? 6 : 0) + (storm(e.pos) * 8).floor() + (laden(e.owner) > 1 ? 5 : 0);
    if (risk < 6) return;
    if (pl.has(Tech::Boots)) risk /= 2;
    for (const Vec2 d : kCompass)
        if (dropFrom(e.pos, d) > 1.6_fx) {
            if (rng_.range(0, 999) < risk) {
                emit({.kind = Event::Slipped, .player = e.owner, .at = e.pos, .target = e.id});
                tumble(e, d * 1.6_fx);
            }
            return;
        }
}

// --- Falling -----------------------------------------------------------------------------------------

void World::tumble(Entity& e, Vec2 push) {
    halt(e);
    e.work = Work::None;
    e.airborne = true;
    e.leap = {};
    e.brink = e.pos;
    e.high = map_.height(e.pos);
    e.rush = {push, 0.8_fx};
    e.stuck = 0;
}

// True while the ground is not under control. Bodies slide and bounce until the slope lets go of them.
bool World::falls(Entity& e) {
    if (!e.airborne) return false;
    const BareLand land(map_);
    ++e.stuck;
    bool touch = false;
    int harm = 0;
    for (int k = 0; k < 4; ++k) {
        e.rush.z -= kGravity / 80;
        e.pos = {clamp(e.pos.x + e.rush.x / 80, 6, Map::N - 6), clamp(e.pos.y + e.rush.y / 80, 6, Map::N - 6)};
        e.high += e.rush.z / 80;
        const Fixed ground = map_.height(e.pos);
        if (e.high > ground) continue;
        const Vec3 n = normalAt(land, e.pos);
        const Fixed into = -dot(e.rush, n);
        e.high = ground;
        touch = true;
        if (into <= 0) continue;
        if (into > 2.6_fx) {                                             // two body heights are bad, four are the end for most
            const Fixed hard = into - 2.6_fx;
            const Fixed heavy = e.type == Type::Mammoth ? 7 : e.type == Type::Bear ? 3 : e.type == Type::Lion ? 2 : 1;
            harm += (hard * hard * 1.9_fx * heavy).floor();
        }
        e.rush += n * (into * 1.15_fx);
        e.rush = e.rush * (ground_.snow[static_cast<size_t>(Map::idx(tileOf(e.pos)))] > 150 ? 0.988_fx : 0.95_fx);      // snow does not hold
    }
    if (harm > 0) {
        emit({.kind = Event::Tumbled, .player = e.owner, .at = e.pos, .target = e.id, .type = e.type, .value = harm});
        hurt(e, harm, Cause::Fall);
    }
    const bool steady = touch && length(e.rush) < 1.1_fx && walkable(tileOf(e.pos));
    if (!steady && e.stuck < 160) return true;
    e.airborne = false;
    e.stuck = 0;
    e.rush = {};
    // A long slide over stones and ice breaks bones without any hard landing.
    if (const Fixed deep = map_.height(e.brink) - e.high; deep > 1) {
        const int scraped = ((deep - 1) * 11).floor();
        emit({.kind = Event::Tumbled, .player = e.owner, .at = e.pos, .target = e.id, .type = e.type, .value = scraped});
        hurt(e, scraped, Cause::Fall);
    }
    // Down there may be a place that nobody can walk to: they crawl to the nearest one that can be left again.
    if (!walkable(tileOf(e.pos)) || !connected(e.brink, e.pos, 0, 0.6_fx, gaitOf(e.type, e.owner)))
        if (const auto t = nearestConnected(e.brink, e.pos, gaitOf(e.type, e.owner))) e.pos = center(*t);
    e.prev = e.pos;
    e.home = e.pos;
    return false;
}

// Beasts in panic do not look where they run. True if there is an edge ahead and they are going over it.
bool World::overTheEdge(Entity& e, Vec2 away) {
    if (e.airborne || rng_.range(0, 99) >= (e.type == Type::Deer || e.type == Type::Mammoth ? 65 : 20)) return false;
    for (Fixed s = 0; s < 8; s += 0.5_fx) {
        const Vec2 p = e.pos + away * s;
        if (!Map::inside(tileOf(p)) || !walkable(tileOf(p)) || !clearLine(e.pos, p, gaitOf(e.type, e.owner))) return false;
        if (dropFrom(p, away) < 1.8_fx) continue;
        e.path.assign(1, p);
        e.step = 0;
        e.goal = p;
        e.stuck = 0;
        e.best = 1000;
        e.leap = away;
        return true;
    }
    return false;
}

// --- Arriving ----------------------------------------------------------------------------------------

// Once a second in a crossing: how far have they come, and is everybody there?
void World::watchJourney() {
    if (map_.kind != Land::Crossing) return;
    Player& pl = players_[1];
    const Vec2 from = center(map_.start[1]), to = center(map_.start[2]), way = to - from;
    const Fixed whole = length(way);
    int living = 0, there = 0;
    // Under high walls something is always coming loose.
    if (pl.marching && now_ % 500 == 0) {
        std::vector<const Entity*> below;
        for (uint16_t slot : actors_) if (ents_[slot].owner == 1 && isHuman(ents_[slot].type)) below.push_back(&ents_[slot]);
        if (!below.empty()) rockfall(below[static_cast<size_t>(rng_.range(0, static_cast<int>(below.size()) - 1))]);
    }
    for (uint16_t slot : actors_) {
        const Entity& e = ents_[slot];
        if (e.owner != 1 || !isHuman(e.type)) continue;
        ++living;
        there += distance(e.pos, to) < kGoodLand && !e.downed();
        pl.farthest = std::max(pl.farthest, std::clamp((dot(e.pos - from, way) / whole / whole * 100).floor(), 0, 100));
    }
    pl.there = there;
    if (!living || pl.arrived || there < living) return;
    pl.arrived = now_;
    pl.farthest = 100;
    emit({.kind = Event::Arrived, .player = 1, .at = to, .value = living});
}

}  // namespace sim
