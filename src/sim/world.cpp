#include "sim/world.h"
#include <algorithm>
#include <cstdlib>

namespace sim {

World::World(uint64_t seed) : seed_(seed), rng_(seed ^ 0xA5A5A5A5ULL) {
    ents_.reserve(4096);
    ents_.emplace_back();  // slot 0 is never used
    generation_.push_back(0);
    map_.generate(seed);
    const size_t tiles = static_cast<size_t>(Map::N) * Map::N;
    occupant_.assign(tiles, 0);
    mark_.assign(tiles, 0);
    cost_.assign(tiles, 0);
    from_.assign(tiles, 0);
    for (auto& s : sight_) s.assign(tiles, 0);
    populate();
    updateRegions();
    recountPop();
    updateSight();
}

const Entity* World::find(Id id) const {
    const uint32_t slot = id.v & 0xFFFF;
    if (!id || slot >= ents_.size()) return nullptr;
    const Entity& e = ents_[slot];
    return e.id == id && e.type != Type::None ? &e : nullptr;
}

const Entity* World::occupantOf(Tile t) const {
    if (!Map::inside(t)) return nullptr;
    const uint16_t s = occupant_[static_cast<size_t>(Map::idx(t))];
    return s ? &ents_[s] : nullptr;
}

Id World::spawn(Type t, uint8_t owner, Vec2 pos) {
    uint32_t slot;
    if (!free_.empty()) {
        slot = free_.back();
        free_.pop_back();
    } else {
        slot = static_cast<uint32_t>(ents_.size());
        ents_.emplace_back();
        generation_.push_back(0);
    }
    generation_[slot] = (generation_[slot] + 1) & 0xFFFF;
    if (!generation_[slot]) generation_[slot] = 1;
    Entity e;
    e.id = {generation_[slot] << 16 | slot};
    e.type = t;
    e.owner = owner;
    e.pos = e.prev = e.goal = e.home = pos;
    e.hp = def(t).hp;
    e.amount = def(t).amount;
    e.born = now_;
    e.seed = rng_.next();
    if (isHuman(t)) {
        // Do not reuse a name while someone who bears it is alive or mourned.
        for (int tries = 0; tries < 40; ++tries) {
            e.name = static_cast<uint16_t>(rng_.range(0, kNameCount - 1));
            const auto& gone = players_[owner].fallen;
            bool taken = std::find(gone.begin(), gone.end(), e.name) != gone.end();
            for (const Entity& o : ents_) taken |= isHuman(o.type) && o.name == e.name;
            if (!taken) break;
        }
    }
    e.facing = normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx});
    ents_[slot] = std::move(e);
    occupy(ents_[slot], true);
    if (!isResource(t) && t != Type::Grave) actors_.push_back(static_cast<uint16_t>(slot));
    return ents_[slot].id;
}

void World::remove(Entity& e) {
    occupy(e, false);
    free_.push_back(e.id.v & 0xFFFF);
    e = Entity{};
}

void World::occupy(const Entity& e, bool on) {
    const int n = def(e.type).footprint;
    if (!n) return;
    const Tile c = cornerFor(e.type, e.pos);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (const Tile t{c.x + x, c.y + y}; Map::inside(t))
                occupant_[static_cast<size_t>(Map::idx(t))] = on ? static_cast<uint16_t>(e.id.v & 0xFFFF) : uint16_t{0};
}

Tile World::cornerFor(Type b, Vec2 at) {
    const Fixed half = Fixed::ratio(def(b).footprint - 1, 2);
    return {(at.x - half).floor(), (at.y - half).floor()};
}

bool World::canPlace(int p, Type b, Tile corner) const {
    const int n = def(b).footprint;
    Fixed lo = 1000, hi = -1000;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const Tile t{corner.x + x, corner.y + y};
            if (!walkable(t) || !explored(p, t) || map_.height(t) < 0.08_fx) return false;
            lo = min(lo, map_.height(t));
            hi = max(hi, map_.height(t));
        }
    return hi - lo < 0.9_fx;
}

bool World::accepts(Type building, Res r) const {
    switch (building) {
        case Type::Hearth: case Type::Cave: return true;
        case Type::DryingRack: case Type::Smokehouse: return r == Res::Food;
        case Type::Stockpile: return r != Res::Food;
        default: return false;
    }
}

Fixed World::gap(Vec2 from, const Entity& to) const {
    if (isBuilding(to.type)) {
        const Fixed half = Fixed::ratio(def(to.type).footprint, 2);
        const Vec2 d{max(abs(from.x - to.pos.x) - half, 0), max(abs(from.y - to.pos.y) - half, 0)};
        return length(d);
    }
    return max(distance(from, to.workPos()) - def(to.type).radius, 0);
}

void World::updateRegions() {
    region_.assign(occupant_.size(), 0);
    std::vector<int> open;
    uint16_t label = 0;
    for (int i = 0; i < Map::N * Map::N; ++i) {
        if (region_[static_cast<size_t>(i)] || !walkable({i % Map::N, i / Map::N})) continue;
        ++label;
        region_[static_cast<size_t>(i)] = label;
        open.push_back(i);
        while (!open.empty()) {
            const int at = open.back();
            open.pop_back();
            for (const Tile d : {Tile{1, 0}, Tile{-1, 0}, Tile{0, 1}, Tile{0, -1}}) {
                const Tile n{at % Map::N + d.x, at / Map::N + d.y};
                if (!walkable(n)) continue;
                uint16_t& r = region_[static_cast<size_t>(Map::idx(n))];
                if (r) continue;
                r = label;
                open.push_back(Map::idx(n));
            }
        }
    }
}

bool World::reachable(Vec2 from, const Entity& target) const {
    auto region = [&](Tile t) { return Map::inside(t) ? region_[static_cast<size_t>(Map::idx(t))] : uint16_t{0}; };
    const Tile a = tileOf(from);
    const bool wide = isBuilding(target.type);
    const Tile b = wide ? cornerFor(target.type, target.pos) : tileOf(target.workPos());
    const int size = wide ? def(target.type).footprint : 1;
    const int mine = region(a) ? 0 : 2;  // standing in a doorway: look just outside
    for (int y = -1; y <= size; ++y)
        for (int x = -1; x <= size; ++x) {
            const uint16_t r = region({b.x + x, b.y + y});
            if (!r) continue;
            for (int j = -mine; j <= mine; ++j)
                for (int i = -mine; i <= mine; ++i)
                    if (region({a.x + i, a.y + j}) == r) return true;
        }
    return false;
}

std::string listed(const Parts& p) {
    std::string s;
    const auto add = [&](int n, const char* what) { if (n) s += ", " + std::to_string(n) + what; };
    add(p.hide, " hides");
    add(p.fur, " furs");
    add(p.bone, " bones");
    add(p.ivory, " ivory");
    return s;
}

const char* bearing(Vec2 from, Vec2 to) {
    static constexpr const char* names[] = {"east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east"};
    const Vec2 d = to - from;
    const Fixed x = d.x - d.y, y = d.x + d.y, a = abs(x), b = abs(y);   // the camera looks along the diagonal
    if (b * 2 < a) return names[x > 0 ? 0 : 4];
    if (a * 2 < b) return names[y > 0 ? 2 : 6];
    return names[y > 0 ? (x > 0 ? 1 : 3) : (x > 0 ? 7 : 5)];
}

bool World::winter() const { return day() % 6 == 4 || day() % 6 == 5; }

int World::temperature() const {
    // Six days make a year: mild, mild, crisp, deep cold, deep cold, thaw.
    static constexpr int byDay[] = {-3, 2, 1, -2, -10, -13};
    static constexpr int byHour[] = {-4, -5, -5, 0, 8, 13, 16, 17, 14, 9, 3, -1};  // from midnight
    const int slot = kDayTicks / 12, t = dayTick();
    const int a = byHour[t / slot % 12], b = byHour[(t / slot + 1) % 12];
    return a + (b - a) * (t % slot) / slot + byDay[day() % 6];
}

int World::carryLimit(const Entity& e) const {
    if (child(e)) return 5;
    if (e.cargoFrom == Type::Hearth) return kLoot;
    return (e.cargoFrom == Type::Carcass ? 30 : 10) + (player(e.owner).has(Tech::Baskets) ? 5 : 0);
}

Deny World::canQueue(int p, const Entity& at, Type unit, Tech tech) const {
    const Player& pl = player(p);
    if (at.owner != p || !isBuilding(at.type) || !at.built() || at.queue.size() >= 5) return Deny::Busy;
    if (unit != Type::None) {
        if (unit == Type::Hunter && at.type == Type::Lodge) {
            if (!pl.canPay(def(unit).cost)) return Deny::Cost;
            return const_cast<World*>(this)->apprenticeFor(at) ? Deny::None : Deny::People;
        }
        if (unit != Type::Gatherer || at.type != Type::Hearth) return Deny::Busy;
        if (!pl.canPay(def(unit).cost)) return Deny::Cost;
        int coming = 0;
        for (const Entity& e : ents_)
            if (e.owner == p)
                for (const Job& j : e.queue) coming += j.unit != Type::None;
        return pl.pop + coming >= pl.popCap ? Deny::Pop : Deny::None;
    }
    if (tech >= Tech::Count || def(tech).at != at.type || pl.has(tech)) return Deny::Busy;
    for (const Entity& e : ents_)
        if (e.owner == p)
            for (const Job& j : e.queue)
                if (j.unit == Type::None && j.tech == tech) return Deny::Busy;
    if (def(tech).needs != Tech::Count && !pl.has(def(tech).needs)) return Deny::Know;
    return pl.canPay(def(tech).cost) ? Deny::None : Deny::Cost;
}

void World::apply(const Command& c) {
    if (c.player == 0 || c.player >= kPlayers || !player(c.player).alive) return;
    Player& pl = players_[c.player];
    auto pay = [&](Cost k, int sign) {
        pl.food -= sign * k.food;
        pl.wood -= sign * k.wood;
        pl.stone -= sign * k.stone;
        pl.parts.add(k.parts, -sign);
    };
    auto deny = [&](Deny why) {
        emit({.kind = Event::Denied, .player = c.player, .at = c.at, .value = static_cast<int>(why)});
    };
    // Only the player's own living people listen.
    std::vector<Entity*> people;
    for (Id id : c.units)
        if (Entity* e = get(id); e && e->owner == c.player && isHuman(e->type) && !e->downed()) {
            e->pushed = c.kind != Command::Rest;
            people.push_back(e);
        }

    switch (c.kind) {
        case Command::Move:
        case Command::AttackMove: {
            // Spread the group over free tiles spiralling out from the clicked point.
            std::vector<Vec2> spots;
            const Tile mid = tileOf(c.at);
            for (int r = 0; r < 12 && spots.size() < people.size(); ++r)
                for (int y = -r; y <= r && spots.size() < people.size(); ++y)
                    for (int x = -r; x <= r && spots.size() < people.size(); ++x) {
                        if (std::max(std::abs(x), std::abs(y)) != r) continue;
                        const Tile t{mid.x + x, mid.y + y};
                        if (walkable(t)) spots.push_back(r == 0 ? c.at : center(t));
                    }
            for (size_t i = 0; i < people.size() && !spots.empty(); ++i) {
                Entity& e = *people[i];
                idle(e);
                e.task = Task::Move;
                e.aggressive = c.kind == Command::AttackMove;
                e.lastWork = Type::None;
                e.home = spots[std::min(i, spots.size() - 1)];
                walkTo(e, e.home);
            }
            if (!people.empty() && !people[0]->path.empty()) {  // forests hide long detours: say so before somebody freezes on one
                Fixed way = 0;
                Vec2 at = people[0]->pos;
                for (const Vec2 p : people[0]->path) { way += distance(at, p); at = p; }
                if (way > 40 && way > distance(people[0]->pos, c.at) * 5 / 2) deny(Deny::Far);
            }
            break;
        }
        case Command::Target:
            if (const Entity* t = find(c.target); t && t->type == Type::BerryBush && winter()) deny(Deny::Bare);
            else if (t)
                for (Entity* e : people)
                    if (e->id != c.target) assign(*e, *t);
            break;
        case Command::Build: {
            if (c.type == Type::None || c.type >= Type::Count || !isBuilding(c.type) || c.type == Type::Cave) break;
            const bool builder = std::any_of(people.begin(), people.end(), [&](auto* e) { return e->type == Type::Gatherer && !child(*e); });
            if (!builder) { deny(Deny::People); break; }
            const Tile corner = cornerFor(c.type, c.at);
            if (def(c.type).needs != Tech::Count && !pl.has(def(c.type).needs)) { deny(Deny::Know); break; }
            if (!pl.canPay(def(c.type).cost)) { deny(Deny::Cost); break; }
            if (!canPlace(c.player, c.type, corner)) { deny(Deny::Place); break; }
            pay(def(c.type).cost, 1);
            const Fixed half = Fixed::ratio(def(c.type).footprint, 2);
            std::vector<Id> ids;
            for (Entity* e : people) ids.push_back(e->id);
            const Id site = spawn(c.type, c.player, {Fixed(corner.x) + half, Fixed(corner.y) + half});  // may reallocate
            get(site)->hp = std::max(1, def(c.type).hp / 10);
            emit({.kind = Event::Placed, .player = c.player, .at = get(site)->pos, .who = site, .type = c.type});
            for (Id id : ids) assign(*get(id), *get(site));
            break;
        }
        case Command::Train:
        case Command::Research: {
            Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b) break;
            const Type unit = c.kind == Command::Train ? c.type : Type::None;
            const Tech tech = c.kind == Command::Research ? c.tech : Tech::Count;
            if (c.kind == Command::Train && !isHuman(unit)) break;
            if (const Deny why = canQueue(c.player, *b, unit, tech); why != Deny::None) { deny(why); break; }
            pay(unit != Type::None ? def(unit).cost : def(tech).cost, 1);
            if (unit == Type::Hunter) {  // nobody appears out of thin air: one of us takes up the spear
                Entity* who = apprenticeFor(*b);
                idle(*who);
                who->task = Task::Learn;
                who->target = b->id;
                break;
            }
            b->queue.push_back({unit, tech, 0});
            break;
        }
        case Command::CancelJob: {
            Entity* b = c.units.empty() ? nullptr : get(c.units[0]);
            if (!b || b->owner != c.player || b->queue.empty()) break;
            const Job j = b->queue.back();
            pay(j.unit != Type::None ? def(j.unit).cost : def(j.tech).cost, -1);
            b->queue.pop_back();
            break;
        }
        case Command::Rally:
            for (Id id : c.units)
                if (Entity* b = get(id); b && b->owner == c.player && isBuilding(b->type)) b->rally = c.at;
            break;
        case Command::Rest:
            for (Entity* e : people) { idle(*e); e->task = Task::Rest; }
            break;
        case Command::Stop:
            for (Entity* e : people) { idle(*e); e->lastWork = Type::None; e->home = e->pos; }
            break;
    }
}

void World::tick() {
    ++now_;
    actors_.clear();
    for (size_t i = 1; i < ents_.size(); ++i)
        if (const Kind k = def(ents_[i].type).kind; k == Kind::Human || k == Kind::Animal || k == Kind::Building) actors_.push_back(static_cast<uint16_t>(i));
    // Indexing (not iterators): spawning during the loop may grow the vector.
    for (size_t i = 1; i < ents_.size(); ++i) {
        ents_[i].prev = ents_[i].pos;
        switch (def(ents_[i].type).kind) {
            case Kind::Human: tickHuman(ents_[i]); break;
            case Kind::Animal: tickAnimal(ents_[i]); break;
            case Kind::Building:
                if (ents_[i].type == Type::Hearth || ents_[i].type == Type::Campfire) burn(ents_[i]);
                if (ents_[i].type == Type::Smokehouse && ents_[i].built() && now_ % 20 == 0)
                    if (Player& pl = players_[ents_[i].owner]; pl.raw > 0) { --pl.raw; ++pl.food; }
                tickBuilding(ents_[i]);
                break;
            case Kind::Marker: break;
            case Kind::Resource: tickResource(ents_[i]); break;
            case Kind::None: break;
        }
    }
    for (size_t i = 0; i < shots_.size();) {
        if (shots_[i].lands > now_) { ++i; continue; }
        const Projectile s = shots_[i];
        shots_.erase(shots_.begin() + static_cast<std::ptrdiff_t>(i));
        if (Entity* v = get(s.target); v && v->type != Type::Carcass) hurt(*v, s.from, s.damage);
    }
    for (size_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        // Whoever has a cave wall or a pole to paint the dead on mourns half as long. Music helps too.
        const bool wall = std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return (ents_[s].type == Type::Cave || ents_[s].type == Type::SpiritPole) && ents_[s].built() && ents_[s].owner && &players_[ents_[s].owner] == &pl; });
        if (pl.grief > 0) pl.grief = std::max(0, pl.grief - (wall ? 2 : 1) * (pl.has(Tech::Flute) ? 2 : 1));
    }
    if (now_ % 100 == 0) {  // raw meat spoils unless there is a rack to hang it on
        std::array<bool, kPlayers> rack{};
        for (uint16_t s : actors_) rack[ents_[s].owner] |= ents_[s].type == Type::DryingRack && ents_[s].built();
        for (size_t p = 1; p < kPlayers; ++p)
            if (!rack[p] && players_[p].raw > 20) --players_[p].raw;
    }
    separate();
    if (dayTick() == kDayTicks * 74 / 100) eveningMeal();
    if (dayTick() == kDayTicks * 25 / 100 && !winter()) spoil();
    if (dayTick() == kDayTicks * 30 / 100) newcomers();
    if (dayTick() == kDayTicks * 40 / 100 && !winter()) {  // where the deer are gone, new ones wander in after a while
        for (uint8_t p = 1; p < kPlayers; ++p) {
            const Vec2 home = center(map_.start[p]);
            if (std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) { return ents_[s].type == Type::Deer && distance(ents_[s].pos, home) < 26; })) continue;
            for (int tries = 0; tries < 80; ++tries) {
                const Vec2 at = home + normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx}) * rng_.between(18, 24);
                const Tile t = tileOf(at);
                if (!Map::inside(t) || !walkable(t) || map_.water(t) || region_[static_cast<size_t>(Map::idx(t))] != region_[static_cast<size_t>(Map::idx(tileOf(home + Vec2{0, 3})))]) continue;
                for (int i = 0; i < 4; ++i) get(spawn(Type::Deer, 0, at + Vec2{Fixed::ratio(i, 3), 0}))->home = at;
                break;
            }
        }
    }
    if (dayTick() == kDayTicks * 25 / 100 && !winter()) {  // a herd that is not hunted out grows back
        const std::vector<uint16_t> before = actors_;
        for (uint16_t s : before) {
            if (ents_[s].type != Type::Deer) continue;
            int herd = 0;
            for (uint16_t o : before) herd += ents_[o].type == Type::Deer && distance(ents_[o].pos, ents_[s].pos) < 9;
            if (herd < 2 || herd > 7 || rng_.range(0, 99) >= 40) continue;
            const Vec2 at = ents_[s].pos, home = ents_[s].home;
            get(spawn(Type::Deer, 0, at + Vec2{0.3_fx, 0}))->home = home;
        }
    }
    recountPop();
    if (now_ % 4 == 0) updateSight();
    if (now_ % 20 == 0) { updateRegions(); watchForStrangers(); }
    for (const auto& [day, beast] : {std::pair{1, Type::Mammoth}, std::pair{2, Type::Bear}, std::pair{3, Type::Hearth}}) {
        if (now_ != static_cast<uint32_t>(kDayTicks * day)) continue;
        for (uint8_t p = 1; p < kPlayers; ++p) {
            const Vec2 home = center(map_.start[p]);
            const Entity* best = nullptr;
            for (const Entity& e : ents_)
                if (e.type == beast && e.owner != p && (!best || distance(e.pos, home) < distance(best->pos, home))) best = &e;
            if (best) emit({.kind = Event::Rumour, .player = p, .at = best->pos, .target = best->id, .type = beast});
        }
    }
}

// Two or more of the other tribe lingering near the hearth do not go unnoticed: there is smoke, there are tracks.
void World::watchForStrangers() {
    for (uint8_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        if (pl.warned && now_ - pl.warned < 180 * kTicksPerSecond) continue;
        for (uint16_t h : actors_) {
            if (ents_[h].type != Type::Hearth || ents_[h].owner != p) continue;
            int count = 0;
            Vec2 at;
            for (uint16_t s : actors_)
                if (const Entity& e = ents_[s]; e.type == Type::Hunter && e.owner != p && e.task == Task::Idle && distance(e.pos, ents_[h].pos) < 27)
                    if (!count || distance(e.pos, at) < 6) { ++count; at = e.pos; }      // sitting together, waiting
            if (count < 2) continue;
            pl.warned = now_;
            pl.warnedAt = at;
            emit({.kind = Event::Strangers, .player = p, .at = at, .value = count});
            break;
        }
    }
}

int World::foodRoom(int p) const {
    int room = 0;
    for (uint16_t s : actors_)
        if (const Entity& e = ents_[s]; e.owner == p && e.built() && (e.type == Type::Hearth || e.type == Type::DryingRack || e.type == Type::Cave || e.type == Type::Smokehouse)) room += kKeeps * (e.type == Type::Cave || e.type == Type::Smokehouse ? 2 : 1);
    return room;
}

bool World::denned(const Entity& cave) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
        const Entity& e = ents_[s];
        return (e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear) && distance(e.pos, cave.pos) < 8;
    });
}

void World::newcomers() {
    const std::vector<uint16_t> before = actors_;
    // Caves never stay empty for long: before winter a bear moves into any that people have left alone.
    if (day() % 6 == 3)
        for (uint16_t s : before) {
            if (ents_[s].type != Type::Cave || ents_[s].owner || denned(ents_[s]) || rng_.range(0, 1)) continue;
            const Vec2 at = ents_[s].pos + Vec2{2.5_fx, 2.5_fx};
            const bool people = std::any_of(before.begin(), before.end(), [&](uint16_t h) { return isHuman(ents_[h].type) && distance(ents_[h].pos, at) < 10; });
            if (!people && walkable(tileOf(at))) { const Id bear = spawn(Type::Bear, 0, at); get(bear)->home = at; }
        }
    // Bands that small did not last alone. Word of a warm fire travels, and now and then somebody comes to stay.
    for (uint8_t p = 1; p < kPlayers; ++p) {
        const Player& pl = players_[p];
        if (!pl.alive || winter() || day() < 3 || pl.pop > 6 || pl.pop >= pl.popCap || pl.owed || rng_.range(0, 99) >= 40) continue;
        const Entity* fire = nullptr;
        for (uint16_t s : before) if (ents_[s].type == Type::Hearth && ents_[s].owner == p && ents_[s].lit()) fire = &ents_[s];
        if (!fire) continue;
        const Vec2 home = fire->pos;
        for (int tries = 0; tries < 60; ++tries) {
            const Vec2 at = home + normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx}) * 13;
            if (!Map::inside(tileOf(at)) || !walkable(tileOf(at)) || map_.water(tileOf(at)) || !reachable(at, *fire)) continue;
            const Id who = spawn(Type::Gatherer, p, at);
            Entity& e = *get(who);
            e.task = Task::Move;
            e.home = home + Vec2{0, 3};
            walkTo(e, e.home);
            emit({.kind = Event::Joined, .player = p, .at = at, .who = who, .target = who});
            break;
        }
    }
}

// What does not fit on the racks goes bad, a quarter of it every morning. The frost keeps everything.
void World::spoil() {
    // Every hearth and rack has a winter store of fat and smoked meat that its people do not touch. Raiders do.
    for (uint16_t s : actors_)
        if (Entity& b = ents_[s]; (b.type == Type::Hearth || b.type == Type::DryingRack) && b.built()) b.amount = std::min(b.amount + def(b.type).amount / 5, def(b.type).amount);
    for (uint8_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        const int lost = (pl.food - foodRoom(p)) / 4;
        if (lost <= 0) continue;
        pl.food -= lost;
        emit({.kind = Event::Spoiled, .player = p, .value = lost});
    }
}

void World::eveningMeal() {
    for (int p = 1; p < kPlayers; ++p) {
        Player& pl = players_[static_cast<size_t>(p)];
        if (!pl.alive) continue;
        const int need = mealFor(p), cooked = std::min(need, pl.food), raw = std::min(need - cooked, pl.raw);
        pl.food -= cooked;
        pl.raw -= raw;
        const int eaten = cooked + raw;
        pl.owed = std::min(pl.owed + need - eaten, need);  // one full meal makes up for everything
        pl.hungry = pl.owed ? pl.hungry + 1 : 0;
        // Raw meat fills the belly, but not everybody keeps it down.
        for (uint16_t s : actors_)
            if (Entity& e = ents_[s]; raw > 0 && e.owner == p && isHuman(e.type) && rng_.range(0, need * 2) < raw) sicken(e);
        emit({.kind = pl.owed ? Event::Hungry : Event::Meal, .player = static_cast<uint8_t>(p), .value = pl.owed ? pl.hungry : eaten});
    }
}

void World::recountPop() {
    std::array<int, kPlayers> hands{}, pop{}, cap{}, seats{};
    for (uint16_t slot : actors_) {
        const Entity& e = ents_[slot];
        if (!e.owner) continue;
        if (isHuman(e.type)) { ++pop[e.owner]; hands[e.owner] += e.type == Type::Gatherer; }
        if (isBuilding(e.type)) {
            if (e.built()) cap[e.owner] += def(e.type).pop;
            seats[e.owner] += e.type == Type::Hearth;
        }
    }
    for (size_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        pl.pop = pop[p];
        pl.owed = std::min(pl.owed, pop[p] * kWinterMeal);  // the dead do not eat
        pl.popCap = std::min(cap[p], kMaxPop);
        if (pl.alive && (!pop[p] || (!seats[p] && !hands[p]))) {
            pl.alive = false;
            emit({.kind = Event::PlayerFallen, .player = static_cast<uint8_t>(p)});
        }
    }
}

void World::updateSight() {
    for (auto& s : sight_)
        for (uint8_t& v : s) v &= 2;
    for (uint16_t slot : actors_) {
        const Entity& e = ents_[slot];
        if (!e.owner) continue;
        int r = def(e.type).sight;
        if (isBuilding(e.type) && !e.built()) r = 2;
        if (night() && isHuman(e.type)) r -= 2;
        if (e.type == Type::Campfire && !e.lit()) r = 2;
        const Tile c = tileOf(e.pos);
        auto& s = sight_[e.owner];
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
                if (const Tile t{c.x + x, c.y + y}; x * x + y * y <= r * r + r && Map::inside(t))
                    s[static_cast<size_t>(Map::idx(t))] = 3;
    }
    for (size_t p = 1; p < kPlayers; ++p) {
        const Player& pl = players_[p];
        if (!pl.warned || now_ - pl.warned > 110 * kTicksPerSecond) continue;
        const Tile c = tileOf(pl.warnedAt);
        for (int y = -4; y <= 4; ++y)
            for (int x = -4; x <= 4; ++x)
                if (const Tile t{c.x + x, c.y + y}; x * x + y * y <= 18 && Map::inside(t)) sight_[p][static_cast<size_t>(Map::idx(t))] = 3;
    }
}

uint64_t World::checksum() const {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ULL; };
    mix(now_);
    mix(rng_.state);
    for (const Entity& e : ents_) {
        if (e.type == Type::None) continue;
        mix(e.id.v);
        mix(static_cast<uint64_t>(e.type) << 16 | static_cast<uint64_t>(e.task) << 8 | e.owner);
        mix(static_cast<uint64_t>(e.pos.x.raw));
        mix(static_cast<uint64_t>(e.pos.y.raw));
        mix(static_cast<uint64_t>(e.hp) << 32 | static_cast<uint32_t>(e.amount));
        mix(static_cast<uint64_t>(e.warmth) << 40 ^ static_cast<uint64_t>(e.sick) << 16 ^ static_cast<uint64_t>(e.fuel) ^ static_cast<uint64_t>(e.downedAt) << 20);
        mix(static_cast<uint64_t>(e.cargo) << 32 | static_cast<uint32_t>(e.progress));
    }
    for (const Player& p : players_) {
        mix(static_cast<uint64_t>(p.food) << 32 | static_cast<uint32_t>(p.wood));
        mix(static_cast<uint64_t>(p.stone) << 32 | static_cast<uint32_t>(p.pop));
    }
    return h;
}

// --- Laying out a fresh valley ------------------------------------------------------------

struct Setup {
    World& w;

    bool free(Tile t) const { return w.walkable(t) && w.map_.height(t) > 0.12_fx; }

    // Drops `count` things in a loose cluster around a point.
    void cluster(Type t, Vec2 at, int count) const {
        for (int r = 0, left = count; r < 9 && left; ++r)
            for (int y = -r; y <= r && left; ++y)
                for (int x = -r; x <= r && left; ++x) {
                    if (std::max(std::abs(x), std::abs(y)) != r) continue;
                    const Tile c{at.x.floor() + x, at.y.floor() + y};
                    if (!free(c) || (r > 0 && w.rng_.range(0, 2) == 0)) continue;
                    w.spawn(t, 0, center(c));
                    --left;
                }
    }
    void herd(Type t, Vec2 at, int count) const {
        for (int i = 0, tries = 0; i < count && tries < 200; ++tries) {
            const Vec2 p = at + Vec2{w.rng_.between(-3, 3), w.rng_.between(-3, 3)};
            if (!free(tileOf(p))) continue;
            w.get(w.spawn(t, 0, p))->home = at;
            ++i;
        }
    }
    // A cave with its mouth towards the eye, and whoever has made it theirs.
    bool den(Vec2 at, Type beast, int count) const {
        const Tile c = tileOf(at);
        for (int y = -1; y <= 2; ++y)  // its own floor and the ground before it; behind it stands the mountain
            for (int x = -1; x <= 2; ++x)
                if (!free({c.x + x, c.y + y}) || w.map_.water({c.x + x, c.y + y})) return false;
        for (const Entity& e : w.ents_) if (e.type == Type::Cave && distance(e.pos, center(c)) < 14) return false;
        w.spawn(Type::Cave, 0, center(c));
        for (int i = 0; i < count; ++i) {
            const Vec2 p = center(c) + Vec2{2.6_fx - Fixed(i), 2.2_fx + Fixed(i)};
            w.get(w.spawn(beast, 0, p))->home = p;
        }
        return true;
    }
    Vec2 around(Vec2 c, Fixed r) const {
        for (int tries = 0; tries < 60; ++tries) {
            const Vec2 p = c + normalize({w.rng_.between(-1, 1), w.rng_.between(-1, 1) + 0.01_fx}) * r;
            if (free(tileOf(p))) return p;
        }
        return c;
    }
};

// Beasts and people keep paths open. Without them a wood grown across a pass would cut the valley in two.
void World::blazeTrails(const std::vector<Tile>& ends) {
    constexpr size_t kTiles = static_cast<size_t>(Map::N) * Map::N;
    std::vector<int> cost(kTiles, 1 << 30), from(kTiles, -1);
    std::vector<std::vector<int>> ring(1);
    const Tile s{map_.start[1].x, map_.start[1].y + 3};
    cost[static_cast<size_t>(Map::idx(s))] = 0;
    ring[0].push_back(Map::idx(s));
    for (size_t c = 0; c < ring.size(); ++c)
        for (size_t k = 0; k < ring[c].size(); ++k) {
            const int i = ring[c][k];
            if (cost[static_cast<size_t>(i)] != static_cast<int>(c)) continue;
            for (const Tile d : {Tile{1, 0}, Tile{-1, 0}, Tile{0, 1}, Tile{0, -1}}) {
                const Tile n{i % Map::N + d.x, i / Map::N + d.y};
                if (!map_.passableGround(n)) continue;
                const Entity* o = occupantOf(n);
                const auto j = static_cast<size_t>(Map::idx(n));
                const int to = static_cast<int>(c) + (!o ? 1 : o->type == Type::Tree ? 9 : 40);
                if (to >= cost[j]) continue;
                cost[j] = to;
                from[j] = i;
                if (ring.size() <= static_cast<size_t>(to)) ring.resize(static_cast<size_t>(to) + 1);
                ring[static_cast<size_t>(to)].push_back(static_cast<int>(j));
            }
        }
    for (const Tile end : ends)
        for (int i = Map::idx(end); i >= 0; i = from[static_cast<size_t>(i)])
            for (const Tile d : {Tile{0, 0}, Tile{1, 0}, Tile{0, 1}})
                if (const Tile t{i % Map::N + d.x, i / Map::N + d.y}; Map::inside(t))
                    if (const Entity* o = occupantOf(t); o && o->type == Type::Tree) remove(*get(o->id));
}

void World::populate() {
    const Setup s{*this};
    for (uint8_t p = 1; p < kPlayers; ++p) {
        const Vec2 c = center(map_.start[p]);
        players_[p].parts = {.hide = 10, .bone = 6};
        const Id fire = spawn(Type::Hearth, p, c);
        get(fire)->progress = def(Type::Hearth).makeTicks;
        get(fire)->fuel = fuelRoom(Type::Hearth);
        for (int i = 0; i < 5; ++i) {
            const Vec2 off[5] = {{-2, 2}, {-1, 3}, {0, 3}, {1, 3}, {2, 2}};
            spawn(Type::Gatherer, p, c + off[i]);
        }
        spawn(Type::Hunter, p, c + Vec2{3, 0});
        s.cluster(Type::BerryBush, s.around(c, 7), 6);
        s.cluster(Type::Flint, s.around(c, 10), 4);
        s.cluster(Type::Tree, s.around(c, 8), 9);
        s.cluster(Type::Tree, s.around(c, 10), 12);
        s.herd(Type::Deer, s.around(c, 13), 5);
    }
    // Fish gather where the shallows drop off, within a wading spear-fisher's reach.
    for (int y = 6; y < Map::N - 6; ++y)
        for (int x = 6; x < Map::N - 6; ++x) {
            const Tile t{x, y};
            if (map_.height(t) >= kWadeDepth || rng_.range(0, 13)) continue;
            const bool shore = map_.passableGround({x + 1, y}) || map_.passableGround({x - 1, y}) ||
                               map_.passableGround({x, y + 1}) || map_.passableGround({x, y - 1});
            if (shore) spawn(Type::Shoal, 0, center(t));
        }
    for (int y = 5; y < Map::N - 5; ++y)
        for (int x = 5; x < Map::N - 5; ++x)
            if (const Tile t{x, y}; s.free(t) && std::none_of(map_.caves.begin(), map_.caves.end(), [&](Tile c) { return distance(center(c), center(t)) < 4; }) && rng_.range(0, 330) < map_.forest[static_cast<size_t>(Map::idx(t))])
                spawn(Type::Tree, 0, center(t));
    // Each camp has a cave within a morning's walk. A bear sleeps in it.
    for (uint8_t p = 1; p < kPlayers; ++p) {
        std::vector<Tile> near = map_.caves;
        const Vec2 home = center(map_.start[p]);
        std::stable_sort(near.begin(), near.end(), [&](Tile a, Tile b) { return distance(center(a), home) < distance(center(b), home); });
        for (const Tile t : near)
            if (distance(center(t), home) < 32 && s.den(center(t), Type::Bear, 1)) break;
    }
    // The other caves belong to bears and lions, or to nobody yet. Good stone lies broken at the foot of every cliff.
    int other = 0;
    for (const Tile t : map_.caves) {
        const Vec2 at = center(t);
        const bool nearCamp = distance(at, center(map_.start[1])) < 26 || distance(at, center(map_.start[2])) < 26;
        const Type beast = other & 1 ? Type::Lion : Type::Bear;
        if (!nearCamp && s.den(at, beast, rng_.range(0, 3) == 0 ? 0 : beast == Type::Bear ? 1 : 2)) ++other;
        s.cluster(Type::Flint, at + Vec2{4, -4}, 3);
    }
    std::vector<Vec2> taken{s.around(center(map_.start[0]), 18), s.around(center(map_.start[0]), 26)};
    s.herd(Type::Mammoth, taken[0], 3);
    s.herd(Type::Wolf, taken[1], 3);
    for (int i = 0, tries = 0; i < 16 && tries < 400; ++tries) {
        const Vec2 at{Fixed(rng_.range(14, Map::N - 15)), Fixed(rng_.range(14, Map::N - 15))};
        const bool nearCamp = distance(at, center(map_.start[1])) < 22 || distance(at, center(map_.start[2])) < 22;
        const bool crowded = std::any_of(taken.begin(), taken.end(), [&](Vec2 t) { return distance(t, at) < 13; });
        if (nearCamp || crowded || !s.free(tileOf(at))) continue;
        taken.push_back(at);
        switch (i % 7) {
            case 0: s.cluster(Type::BerryBush, at, 5); break;
            case 1: s.cluster(Type::Flint, at, 4); break;
            case 2: s.herd(Type::Deer, at, 6); break;
            case 3: s.herd(Type::Wolf, at, 3); break;
            case 4: s.cluster(Type::Flint, at, 5); break;
            case 5: s.herd(Type::Deer, at, 5); break;
            default: s.herd(Type::Mammoth, at, 2); break;
        }
        ++i;
    }
    std::vector<Tile> ends{{map_.start[2].x, map_.start[2].y + 3}};
    for (const Entity& e : ents_) if (e.type == Type::Cave) ends.push_back({e.pos.x.floor() + 2, e.pos.y.floor() + 2});
    blazeTrails(ends);
    // Trees may have grown shut around a beast. Let it out, or nobody will ever meet it.
    updateRegions();
    const Vec2 camp = center(map_.start[1]) + Vec2{0, 3};
    for (Entity& e : ents_) if (e.type == Type::Cave && !reachable(camp, e)) remove(e);  // a cave nobody can walk to is only a taunt
    updateRegions();
    for (Entity& e : ents_) {
        if (!isAnimal(e.type) || reachable(camp, e)) continue;
        for (int r = 1; r < 30 && !reachable(camp, e); ++r)
            for (int y = -r; y <= r && !reachable(camp, e); ++y)
                for (int x = -r; x <= r; ++x) {
                    const Tile t{e.home.x.floor() + x, e.home.y.floor() + y};
                    if (std::max(std::abs(x), std::abs(y)) != r || !Map::inside(t) || !s.free(t)) continue;
                    const Vec2 was = e.pos;
                    e.pos = center(t);
                    if (reachable(camp, e)) break;
                    e.pos = was;
                }
        e.prev = e.home = e.pos;
    }
}

}  // namespace sim
