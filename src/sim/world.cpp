// The world itself: its things, what one can ask about it, and the order in which a tick happens.
#include <algorithm>
#include <cstdio>
#include "sim/helpers.h"
#include "sim/journal.h"

namespace sim {

static Map grown(uint64_t seed, Land land, int north) {
    Map m;
    m.generate(seed, land, north);
    return m;
}

World::World(uint64_t seed, Land land, bool gentle, int north, uint32_t now) : World(seed, grown(seed, land, north)) {
    gentle_ = gentle, now_ = came_ = now;
    populate();
    updateRegions();
    recountPop();
    updateSight();
}

World::World(uint64_t seed, Map land) : seed_(seed), map_(std::move(land)), rng_(seed ^ 0xA5A5A5A5ULL) {
    ents_.reserve(kMaxEntities);  // never moves in memory, so a reference outlives a birth; unused room costs nothing
    ents_.emplace_back();  // slot 0 is never used
    generation_.push_back(0);
    const size_t tiles = static_cast<size_t>(Map::N) * Map::N;
    occupant_.assign(tiles, 0);
    high_.resize(tiles);
    rough_.assign(tiles, 0);
    for (int i = 0; i < static_cast<int>(tiles); ++i) high_[static_cast<size_t>(i)] = static_cast<int16_t>((map_.height(Tile{i % Map::N, i / Map::N}) * 10).floor());
    mark_.assign(tiles, 0);
    cost_.assign(tiles, 0);
    from_.assign(tiles, 0);
    for (auto& s : sight_) s.assign(tiles, 0);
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
        if (slot >= kMaxEntities) { std::fputs("the valley is full\n", stderr); std::abort(); }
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
    e.darts = t == Type::Hunter ? 3 : 1;
    e.seed = rng_.next();
    e.facing = normalize({rng_.between(-1, 1), rng_.between(-1, 1) + 0.01_fx});
    ents_[slot] = std::move(e);
    occupy(ents_[slot], true);
    // Whoever held this place may have gone only a moment ago, and be listed still. Nobody may be listed twice: `separate` would never end.
    if (const auto s = static_cast<uint16_t>(slot); !isResource(t) && def(t).kind != Kind::Marker && std::find(actors_.begin(), actors_.end(), s) == actors_.end()) actors_.push_back(s);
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

// Stakes stand in shallow water too: a wall that stopped at the shore could be waded round.
bool World::canPlace(int p, Type b, Tile corner) const {
    const int n = def(b).footprint;
    if (common(Vec2{corner.x, corner.y} + Vec2{Fixed::ratio(n, 2), Fixed::ratio(n, 2)})) return false;
    Fixed lo = 1000, hi = -1000;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const Tile t{corner.x + x, corner.y + y};
            if (!map_.passableGround(t)) return false;              // outside the valley as well
            const Fixed high = b == Type::Level ? (map_.wild(t.x, t.y) + map_.wild(t.x + 1, t.y + 1)) / 2 : map_.height(t);
            if (!(walkable(t) || yields(p, b, t)) || !explored(p, t) || (high < 0.08_fx && !isBarrier(b))) return false;
            lo = min(lo, map_.height(t));
            hi = max(hi, map_.height(t));
        }
    if (hi - lo >= 1.4_fx || (b == Type::Snare && !haresCome(center(corner)))) return false;
    if (b != Type::Ditch && hi - lo < 0.9_fx) return true;
    for (int y = 0; y <= n; ++y)                                    // here the ground has to give way
        for (int x = 0; x <= n; ++x)
            if (fast(corner.x + x, corner.y + y, nullptr)) return false;
    return true;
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

const char* fate(Cause c) {
    switch (c) {
        case Cause::Spear: return "a spear";
        case Cause::Claws: return "beasts";
        case Cause::Cold: return "the cold";
        case Cause::Hunger: return "hunger";
        case Cause::Illness: return "a fever";
        case Cause::Trunk: return "a falling tree";
        case Cause::Rock: return "falling rocks";
        case Cause::Fire: return "the fire";
        case Cause::Fall: return "a fall";
        case Cause::Age: return "old age";
        default: return "";
    }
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

std::string whatEndedThem(const Player& p) {
    int of[static_cast<size_t>(Cause::Age) + 1] = {};
    for (int i : p.fallen) ++of[static_cast<size_t>(p.lives[static_cast<size_t>(i)].end)];
    const int cold = of[static_cast<size_t>(Cause::Cold)] + of[static_cast<size_t>(Cause::Illness)], hunger = of[static_cast<size_t>(Cause::Hunger)];
    const int beasts = of[static_cast<size_t>(Cause::Claws)], spears = of[static_cast<size_t>(Cause::Spear)], old = of[static_cast<size_t>(Cause::Age)], most = std::max({cold, hunger, beasts, spears, old});
    if (!most) return "";
    if (old == most) return "Most died of old age, and too few children came after them.";
    if (cold == most) return p.dark ? "The wood ran out on day " + std::to_string(p.dark) + ", and then the fire. Most died of the cold and of fevers." : "Most died of the cold and of fevers, too far from a fire.";
    if (hunger == most) return "There was too little to eat. Most died of hunger.";
    return beasts == most ? "Most were killed by beasts." : "Most were killed by the other tribe.";
}

void World::rollCall() {
    actors_.clear();
    for (size_t i = 1; i < ents_.size(); ++i)
        if (const Kind k = def(ents_[i].type).kind; k == Kind::Human || k == Kind::Animal || k == Kind::Building) actors_.push_back(static_cast<uint16_t>(i));
}

void World::tick() {
    ++now_;
    rollCall();
    fillGrid();
    // Indexing (not iterators): spawning during the loop may grow the vector.
    for (size_t i = 1; i < ents_.size(); ++i) {
        ents_[i].prev = ents_[i].pos;
        switch (def(ents_[i].type).kind) {
            case Kind::Human: tickHuman(ents_[i]); break;
            case Kind::Animal: tickAnimal(ents_[i]); break;
            case Kind::Building:
                if (ents_[i].type == Type::Hearth || ents_[i].type == Type::Campfire) burn(ents_[i]);
                if (ents_[i].type == Type::DryingRack || ents_[i].type == Type::Smokehouse) cure(ents_[i]);
                if (ents_[i].type == Type::RoastPit) roast(ents_[i]);
                if (ents_[i].type == Type::Snare) lure(ents_[i]);
                tickBuilding(ents_[i]);
                break;
            case Kind::Marker: case Kind::Loose: break;
            case Kind::Resource: tickResource(ents_[i]); break;
            case Kind::None: break;
        }
    }
    for (Player& pl : players_)
        if (pl.marching && pl.embers && !--pl.embers) emit({.kind = Event::ColdEmbers, .player = static_cast<uint8_t>(&pl - players_.data())});
    moveBodies();
    mourn();
    if (now_ % 100 == 0) rot();
    separate();
    for (uint16_t i : actors_) if (isMobile(ents_[i].type)) { tread(ents_[i]); stepOnto(ents_[i]); }
    for (uint16_t i : actors_) if (isHuman(ents_[i].type) && !ents_[i].downed() && !ents_[i].airborne) watchStep(ents_[i]);
    if (now_ % 20 == 0) { changeGround(); burnOn(); }
    fleeFire();
    weather();
    if (dayTick() == kMealtime) eveningMeal();
    pairUp();
    meetings();
    tales();
    neighbours();
    burials();
    if (dayTick() == kMorning && !winter()) spoil();
    if (dayTick() == kDayTicks * 30 / 100) newcomers();
    wildlife();
    tides();
    endure();
    recountPop();
    if (now_ % 4 == 0) updateSight();
    if (now_ % 20 == 0) { updateRegions(); watchForStrangers(); watchJourney(); }
    if (now_ % 20 == 0 && storm() > 0 && storm() < 0.18_fx && dayTick() < kDayTicks * 60 / 100) emit({.kind = Event::StormComing, .player = 1, .at = center(map_.start[0])});
    rumours();
    if (players_[1].leaving != Type::Count) {
        if (const Deny why = canGo(1); why == Deny::None) *this = further();
        else {                                                      // somebody was struck down since they were told: nobody is left behind
            players_[1].leaving = Type::Count;
            emit({.kind = Event::Denied, .player = 1, .value = static_cast<int>(why)});
        }
    }
    if (journal_ && now_ % Journal::kEvery == 0) journal_->marks.push_back({now_, checksum()});
}

void World::recountPop() {
    std::array<int, kPlayers> hands{}, bearers{}, pop{}, cap{}, seats{};
    for (uint16_t slot : actors_) {
        const Entity& e = ents_[slot];
        if (!e.owner) continue;
        if (isHuman(e.type)) { ++pop[e.owner]; hands[e.owner] += e.type == Type::Gatherer; bearers[e.owner] += !child(e) && !e.downed(); }
        if (isBuilding(e.type)) {
            if (e.built()) cap[e.owner] += def(e.type).pop;
            seats[e.owner] += e.type == Type::Hearth;
        }
    }
    for (size_t p = 1; p < kPlayers; ++p) {
        Player& pl = players_[p];
        pl.pop = pop[p];
        pl.bearers = bearers[p];
        pl.owed = std::min(pl.owed, pop[p] * kWinterMeal);  // the dead do not eat
        pl.popCap = std::min(cap[p], kMaxPop);
        if (pl.alive && (!pop[p] || (!seats[p] && !hands[p] && !pl.marching))) {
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
        if (dark() && isHuman(e.type)) r -= 2;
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

}  // namespace sim
