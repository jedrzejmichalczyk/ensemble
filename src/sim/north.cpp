// The north: what a tribe takes along when it leaves one land for the next, the lamps that burn fat where nothing grows,
// and the edge of the sea with its driftwood and its seals.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

std::string landName(int north) {                                   // "the thin woods"
    std::string s = kNorth[std::clamp(north, 0, kFarthest)].name;
    s[0] = 't';
    return s;
}

// --- Going on ----------------------------------------------------------------------------------------

// The way is long and the year is short: nobody sets out before the thaw or after midsummer, and nobody leaves a land they do not know in winter.
Deny World::canGo(int p) const {
    if (map_.kind != Land::Valley || north() >= kFarthest || !campOf(p) || player(p).marching) return Deny::Busy;
    if (wintersHere() < 1) return Deny::TooSoon;
    if (season() != Season::Spring && season() != Season::Summer) return Deny::TooLate;
    if (!player(p).canPay(firstFire(p))) return Deny::Cost;         // one cannot arrive with nothing to burn
    for (uint16_t s : actors_)
        if (const Entity& e = ents_[s]; e.owner == p && isHuman(e.type) && (e.downed() || (e.sick && child(e)))) return Deny::Helpless;
    return Deny::None;
}

int World::wintersHere() const {
    const auto year = [](uint32_t tick) { return (static_cast<int>((tick + kDayTicks * 3 / 10) / kDayTicks) + 1) / 6; };
    return year(now_) - year(came_);
}

// The next land, on the following morning. Everybody who can walk is there, with what they could carry, all they know and all they have lived through.
World World::further() {
    Player& pl = players_[1];
    for (uint16_t s : std::vector<uint16_t>(actors_))
        if (Entity& e = ents_[s]; e.owner == 1 && e.type == Type::Hearth) {
            if (pl.marching) { remove(e); continue; }               // a second fire
            packUp(e, pl.leaving, std::min(pl.wood, kFirstFire));
        }
    if (dayTick() < kMealtime) {                                    // the evening on the way, unless they have eaten already
        const int meal = pl.pop * kMeal, had = pl.eat(meal);
        pl.owed = meal - had;
        pl.hungry = pl.owed ? pl.hungry + 1 : 0;
    }

    const auto dawn = static_cast<uint32_t>(day()) * static_cast<uint32_t>(kDayTicks);
    World next(seed_ * 6364136223846793005ULL + 1442695040888963407ULL, Land::Valley, gentle_, north() + 1, dawn);
    next.journal_ = journal_;
    for (uint16_t s : std::vector<uint16_t>(next.actors_))
        if (Entity& e = next.ents_[s]; e.owner == 1) next.remove(e);
    next.rollCall();
    Player& to = next.players_[1];
    to = pl;
    to.leaving = Type::Count;
    to.took = 0;
    for (Life& l : to.lives) l.from = -1;                           // those who went to the neighbours stay behind with them
    to.regard = to.owes = to.giftOn = to.called = to.unburied = 0;  // other people live there, or nobody
    to.friends = to.met = false;
    to.teller = {};
    to.tale = -1;
    to.warned = 0;
    const Vec2 at = next.landfall();
    int n = 0;
    for (uint16_t s : actors_) {
        const Entity& e = ents_[s];
        if (e.owner != 1 || !isHuman(e.type) || e.downed()) continue;
        Vec2 p = at + Vec2{Fixed(n % 5) * 0.8_fx - 1.6_fx, Fixed(n / 5) * 0.8_fx};
        if (!next.walkable(tileOf(p)) || !next.reachable(at, p)) p = at;
        ++n;
        Entity& c = *next.get(next.spawn(e.type, 1, p));
        c.name = e.name, c.life = e.life, c.old = e.old, c.seed = e.seed, c.missing = e.missing;
        c.hp = e.hp, c.falls = e.falls, c.warmth = kWarm, c.sick = e.sick / 2, c.grownAt = e.grownAt;
        c.darts = e.darts, c.heart = e.heart, c.born = e.born, c.tired = 250;
        next.remember(1, c.life, {.kind = Moment::North, .who = next.north()});
    }
    next.keep(1, {.kind = Deed::North, .who = static_cast<uint16_t>(next.north())}, 9);
    next.recountPop();
    next.updateRegions();
    next.updateSight();
    next.emit({.kind = Event::North, .player = 1, .at = center(next.map_.start[1]), .value = next.north()});
    return next;
}

// Whoever lives in the cold knows how: two more families, warm roofs, the skills of the north, and in autumn the winter's wood is cut.
void World::natives(Entity& hearth) {
    const uint8_t p = hearth.owner;
    const Vec2 c = hearth.pos;
    const auto level = [&](Tile t) { return walkable(t) && walkable({t.x + 1, t.y}) && walkable({t.x, t.y + 1}) && walkable({t.x + 1, t.y + 1}) && map_.height(t) > 0.12_fx; };
    for (const int side : {-1, 1})
        for (int r = 5; r < 12; ++r)
            if (const Tile at = tileOf(c + Vec2{side * r, r / 2 - 3}); level(at)) {
                Entity& hut = *get(spawn(Type::Hut, p, Vec2{at.x + 1, at.y + 1}));
                hut.progress = def(Type::Hut).makeTicks;
                break;
            }
    const Vec2 six[] = {c + Vec2{-3, 1}, c + Vec2{-3, 3}, c + Vec2{0, 4}, c + Vec2{1, 4}, c + Vec2{3, 2}, c + Vec2{2, 4}};
    Player& pl = players_[p];
    const size_t before = pl.lives.size();
    family(p, six, 2);
    for (size_t i = before; i < pl.lives.size(); ++i)               // the young couple of these is none: both still look for somebody
        if (Life& l = pl.lives[i]; l.mate >= 0 && kDayTicks * 4 > static_cast<int64_t>(now_) - l.born) l.mate = -1;
    for (const Tech t : {Tech::HaftedAxe, Tech::Furs, Tech::Lamps, Tech::FurCoats}) pl.tech[static_cast<size_t>(t)] = true;
    pl.wood += season() == Season::Autumn || winter() ? burns(p) * winterDays() : 60;
    pl.dried += 12 * kMeal * 2;
    pl.parts.add({.hide = 10, .fur = 8, .bone = 10, .fat = 60});
}

// They come up from the south: the lower left edge of the land, as near to it as one can walk from the good places.
Vec2 World::landfall() const {
    const auto safe = [&](Vec2 p) { return std::none_of(actors_.begin(), actors_.end(), [&](uint16_t s) { const Type t = ents_[s].type; const int keep = t == Type::Mammoth ? 11 : t == Type::Wolf || t == Type::Lion || t == Type::Bear ? 16 : 0; return keep && distance(ents_[s].pos, p) < keep; }); };
    for (int far = Map::N - 9; far > Map::N / 2; far -= 2)
        for (int off = 0; off < 20; off += 2)
            for (const int side : {-1, 1})
                if (const Vec2 p = center(Tile{46 + side * off, far}); walkable(tileOf(p)) && !map_.water(tileOf(p)) && safe(p) && reachable(p, center(Tile{map_.start[1].x, map_.start[1].y + 4}))) return p;
    return center(map_.start[1]) + Vec2{0, 4};
}

// The sun is back over the last land, and there is still somebody to see it.
void World::endure() {
    if (north() == kFarthest && dayTick() == kDayTicks * 27 / 100 && day() % 6 == 0 && wintersHere() == 1 && players_[1].alive)
        emit({.kind = Event::Endured, .player = 1, .at = campOf(1) ? campOf(1)->pos : center(map_.start[1]), .value = players_[1].pop});
}

// --- Lamps -------------------------------------------------------------------------------------------

// A hollow stone, a wick of moss, melted fat. It warms no more than one roof, but it needs no wood.
bool World::lampLit(const Entity& roof) const { return isRoof(roof.type) && roof.fuel > 0; }

void World::trimLamp(Entity& roof) {
    Player& pl = players_[roof.owner];
    if (now_ % 10) return;
    if (roof.fuel > 0) {
        --roof.fuel;
        if (pl.raw > 0 && now_ % 40 == 0) { --pl.raw; pl.food += pl.feed(1); }     // a little is cooked over it
    }
    if (roof.fuel > 0 || !pl.burnsFat() || !roof.built() || !inside(roof) || temperature(roof.pos) >= 5 || warmRoof(roof, false)) return;
    --pl.parts.fat;
    roof.fuel = kLampTicks / 10;
    if (!pl.parts.fat) emit({.kind = Event::NoFat, .player = roof.owner, .at = roof.pos, .who = roof.id});
}

// --- The edge of the sea -------------------------------------------------------------------------------

// Somewhere along the beach: dry sand with the open sea a few steps up the picture.
void World::driftwood() {
    for (int tries = 0; tries < 60; ++tries) {
        const int x = rng_.range(6, kShore - 2);
        const Tile t{x, kShore - x + rng_.range(-9, 12)};
        if (!Map::inside(t) || !walkable(t) || map_.water(t) || map_.height(t) > 0.7_fx || map_.height(center(t) - Vec2{3, 3}) > 0_fx) continue;
        if (std::any_of(map_.holes.begin(), map_.holes.end(), [&](const Map::Hole& h) { return distance(h.shore, center(t)) < 2.5_fx; })) continue;     // the seals' own places stay free
        Entity& e = *get(spawn(Type::Tree, 0, center(t)));
        e.was = Type::Tree;                                         // it has come a long way, see Entity::drifted
        e.fell = kFellStrokes;
        e.fellAt = e.landedAt = std::max(now_, 1u);
        e.amount = 55;
        e.hinge = {1.57_fx, 0};
        e.fallDir = normalize(Vec2{1, -1} + Vec2{rng_.between(-0.4_fx, 0.4_fx), rng_.between(-0.4_fx, 0.4_fx)});
        e.log = e.pos + e.fallDir * 0.9_fx;
        return;
    }
}

// They come up at their places: in summer to lie in the sun, in winter only to breathe. Whoever sits there without stirring is a stone to them.
void World::comeAshore(int ashore) {
    std::vector<const Map::Hole*> watched;
    for (const Map::Hole& h : map_.holes)
        if (std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { const Entity& e = ents_[s]; return e.lastWork == Type::Seal && e.pos == e.prev && distance(e.pos, h.shore) < 5; })) watched.push_back(&h);
    const std::vector<Map::Hole>& all = map_.holes;                 // whoever has patience is rewarded sooner than chance alone would have it
    const bool there = !watched.empty() && rng_.range(0, 99) < 45;
    if (!there && ashore >= 5) return;
    const Map::Hole& h = there ? *watched[static_cast<size_t>(rng_.range(0, static_cast<int>(watched.size()) - 1))] : all[static_cast<size_t>(rng_.range(0, static_cast<int>(all.size()) - 1))];
    bool quiet = true;
    nearby(h.shore, 7, [&](const Entity& e) { quiet &= e.type != Type::Seal && (!isHuman(e.type) || (e.pos == e.prev && distance(e.pos, h.shore) > 1_fx)); });
    if (!quiet || !walkable(tileOf(h.shore))) return;
    Entity& e = *get(spawn(Type::Seal, 0, h.shore + (h.sea - h.shore) * (winter() ? 0.5_fx : 0_fx)));
    e.home = h.sea;
    e.facing = normalize(h.shore - h.sea);
    e.spell = now_ + static_cast<uint32_t>(rng_.range(winter() ? 25 : 60, winter() ? 50 : 140) * kTicksPerSecond);
}

// On land they are slow and see badly, but what moves they see, and the water is never far.
void World::bask(Entity& e) {
    if (e.task != Task::Flee) {
        bool off = e.spell <= now_ || e.hp < def(e.type).hp;
        if (!off && (now_ + e.id.v) % 4 == 0)
            nearby(e.pos, 6, [&](const Entity& h) { off |= isHuman(h.type) && !h.downed() && h.pos != h.prev && distance(h.pos, e.pos) < 5.2_fx; });
        if (!off) return;
        e.task = Task::Flee;
        e.work = Work::None;
    }
    const bool held = e.hp < def(e.type).hp && player(1).has(Tech::Harpoons);      // the barbs sit, and somebody holds the line
    e.facing = normalize(e.home - e.pos);
    e.pos += e.facing * (def(e.type).speed / (held ? 4 : 1) / kTicksPerSecond);
    if (distance(e.pos, e.home) > 0.2_fx) return;
    emit({.kind = Event::Dived, .at = e.pos, .who = e.id, .type = e.type});
    remove(e);
}

// Whoever hunts them waits: a few steps from the hole, upwind, and does not stir until one is there.
void World::waitForSeal(Entity& e) {
    e.work = Work::None;
    const Map::Hole* hole = nullptr;
    for (const Map::Hole& h : map_.holes) if (!hole || distance(h.shore, e.home) < distance(hole->shore, e.home)) hole = &h;
    if (!hole) { idle(e); e.lastWork = Type::None; return; }
    Entity *kill = nullptr, *prey = nullptr;
    for (uint16_t s : actors_) if (Entity& a = ents_[s]; a.type == Type::Seal && distance(a.pos, e.pos) <= def(e.type).range + 0.3_fx) prey = &a;
    if (!e.cargo && prey) { e.task = Task::Attack; e.target = prey->id; return; }
    for (Entity& r : ents_) if (r.type == Type::Carcass && r.was == Type::Seal && r.amount > 0 && distance(r.pos, hole->shore) < 7 && reachable(e.pos, r, peopleOf(e.owner))) kill = &r;
    if (kill && e.cargo < carryLimit(e)) { e.target = kill->id; return; }
    if (e.cargo) { e.task = Task::Return; e.target = {}; halt(e); return; }
    const Fixed far = min(3.4_fx, def(e.type).range - 0.6_fx), spread = Fixed(static_cast<int>(e.id.v % 5) - 2) * 0.35_fx;
    const Vec2 in = normalize(hole->shore - hole->sea);
    Vec2 seat = hole->shore + Vec2{in.x * cos(spread) - in.y * sin(spread), in.x * sin(spread) + in.y * cos(spread)} * far;
    if (!walkable(tileOf(seat)) || !reachable(e.pos, seat, peopleOf(e.owner))) seat = hole->shore + in * 2;
    if (distance(e.pos, seat) > 0.8_fx) {
        if (e.path.empty()) walkTo(e, seat);
        if (!follow(e)) return;
    }
    halt(e);
    turnTo(e, hole->shore);
}

void World::tides() {
    if (north() != kFarthest) return;
    if (dayTick() == kDayTicks * 22 / 100) {
        if (!winter()) for (int i = 0; i < 3; ++i) driftwood();
        seals_ = std::min(seals_ + (season() == Season::Spring ? 6 : winter() ? 0 : 2), kSeals);
    }
    if (now_ % 160) return;
    const auto ashore = static_cast<int>(std::count_if(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::Seal; }));
    if (ashore < seals_) comeAshore(ashore);
}

}  // namespace sim
