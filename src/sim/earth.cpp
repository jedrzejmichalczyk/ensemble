// Moving earth: level ground under roofs, ditches and their banks, pits and what falls into them, fences and who gets through.
#include <algorithm>
#include <cstdlib>
#include "sim/helpers.h"

namespace sim {
namespace {

constexpr Fixed kDeep = 0.8_fx, kBank = 0.5_fx;                     // of a ditch
constexpr Fixed kMost = 1.5_fx;                                     // nobody moves more than that in one place
constexpr Fixed kWet = -0.25_fx;                                    // where the ground water stops all digging. One can still wade there
constexpr int kSpade = 20;                                          // ticks of work between one change of the land and the next
constexpr Tile kRound[] = {{-1, -1}, {0, -1}, {-1, 0}, {0, 0}};     // the tiles that meet in a corner

int sign(int n) { return n < 0 ? -1 : 1; }

}  // namespace

// --- the land ----------------------------------------------------------------------------------------

// Brings heights and slopes at this corner in line with what the books say.
void World::survey(int x, int y) {
    const auto dug = [&](int cx, int cy) { return static_cast<int>(ground_.dug[static_cast<size_t>(cy * (Map::N + 1) + cx)]); };
    map_.dig(x, y, Fixed::ratio(dug(x, y), 100));
    for (const Tile d : kRound) {
        const Tile t{x + d.x, y + d.y};
        if (!Map::inside(t)) continue;
        const auto i = static_cast<size_t>(Map::idx(t));
        high_[i] = static_cast<int16_t>((map_.height(t) * 10).floor());
        const auto [least, most] = std::minmax({dug(t.x, t.y), dug(t.x + 1, t.y), dug(t.x, t.y + 1), dug(t.x + 1, t.y + 1)});
        const auto [low, high] = std::minmax({map_.vertex(t.x, t.y), map_.vertex(t.x + 1, t.y), map_.vertex(t.x, t.y + 1), map_.vertex(t.x + 1, t.y + 1)});
        rough_[i] = static_cast<uint8_t>(std::min((most - least) / 10, ((high - low) * 10).floor()));       // a slope cut level is not rough, however much it took
    }
}

void World::moveEarth(int x, int y, Fixed by) {
    int16_t& dug = ground_.dug[static_cast<size_t>(y * (Map::N + 1) + x)];
    const auto now = static_cast<int16_t>((by * 100 + 0.5_fx).floor());
    if (now == dug) return;
    dug = now;
    for (const Tile d : kRound) {
        const Tile t{x + d.x, y + d.y};
        if (!Map::inside(t)) continue;
        const auto i = static_cast<size_t>(Map::idx(t));
        ground_.worn[i] = std::max<uint16_t>(ground_.worn[i], kWellWorn * 2);
        ground_.snow[i] = std::min<uint16_t>(ground_.snow[i], 60);
    }
    survey(x, y);
}

// Corners that cannot be moved: rock, water, what others stand on, and the edge of the world.
bool World::fast(int x, int y, const Entity* but) const {
    if (x < 0 || y < 0 || x > Map::N || y > Map::N || map_.wild(x, y) < 0.02_fx) return true;
    return std::any_of(std::begin(kRound), std::end(kRound), [&](Tile d) {
        const Tile t{x + d.x, y + d.y};
        if (!map_.passableGround(t)) return true;
        const Entity* o = occupantOf(t);
        return o && o != but && isBuilding(o->type) && !isBarrier(o->type) && !liesLow(o->type);
    });
}

bool World::frozen(Tile t) const { return Map::inside(t) && ground_.snow[static_cast<size_t>(Map::idx(t))] > 40; }

Fixed World::levelOf(const std::vector<Tile>& tiles) const {
    Fixed sum = 0;
    for (const Tile t : tiles) sum += map_.height(t);
    return tiles.empty() ? 0_fx : sum / static_cast<int>(tiles.size());
}

// --- sites -------------------------------------------------------------------------------------------

std::vector<Tile> World::layout(Type b, Vec2 from, Vec2 to) {
    const Tile a = tileOf(from), z = tileOf(to);
    const int dx = z.x - a.x, dy = z.y - a.y;
    std::vector<Tile> out;
    if (b == Type::Level) {
        for (int y = 0; y <= std::min(std::abs(dy), kWidest - 1); ++y)
            for (int x = 0; x <= std::min(std::abs(dx), kWidest - 1); ++x) out.push_back({a.x + x * sign(dx), a.y + y * sign(dy)});
        return out;
    }
    const int whole = isLine(b) ? std::max(std::abs(dx), std::abs(dy)) : 0;
    for (int i = 0; i <= std::min(whole, kLongest - 1); ++i)
        out.push_back(whole ? Tile{a.x + (2 * dx * i + sign(dx) * whole) / (2 * whole), a.y + (2 * dy * i + sign(dy) * whole) / (2 * whole)} : a);
    return out;
}

std::vector<Tile> World::plan(int p, Type b, Vec2 from, Vec2 to) const {
    std::vector<Tile> out = layout(b, from, to);
    const Fixed level = levelOf(out);
    std::erase_if(out, [&](Tile t) {
        if (!canPlace(p, b, t)) return true;
        if (!isEarthwork(b)) return false;
        bool work = b == Type::Level && occupantOf(t);              // something to clear away
        for (int k = 0; k < 4; ++k) {
            const int x = t.x + k % 2, y = t.y + k / 2;
            if (b == Type::Level) work |= !fast(x, y, nullptr) && abs(map_.vertex(x, y) - level) > 0.03_fx;
            else work |= map_.vertex(x, y) - map_.wild(x, y) > -0.6_fx;
        }
        return !work;
    });
    return out;
}

// One's own fence makes room for a gate, and whatever is levelled goes.
bool World::yields(int p, Type b, Tile t) const {
    const Entity* o = occupantOf(t);
    if (!o || o->owner != p) return false;
    if (b == Type::Level) return isBarrier(o->type) || liesLow(o->type);
    return (b == Type::Gate && (o->type == Type::Fence || o->type == Type::Palisade)) || (b == Type::Palisade && o->type == Type::Fence);
}

// Towards the nearest fire of one's own.
Vec2 World::bankSide(int p, Vec2 at, Vec2 along) const {
    const Entity* camp = nullptr;
    for (uint16_t s : actors_)
        if (const Entity& h = ents_[s]; h.type == Type::Hearth && h.owner == p && (!camp || distance(h.pos, at) < distance(camp->pos, at))) camp = &h;
    const Vec2 in = camp ? camp->pos - at : Vec2{0, 1};
    along = {abs(along.x), abs(along.y)};
    const bool across = along.x > along.y ? true : along.y > along.x ? false : abs(in.y) > abs(in.x);     // the bank lies beside the ditch, not at its end
    return across ? Vec2{0, in.y < 0 ? -1 : 1} : Vec2{in.x < 0 ? -1 : 1, 0};
}

// What is to become of the ground here, and how long it takes: that much work comes before the rest.
void World::survey(Entity& site, Fixed level) {
    if (site.type == Type::Ditch) {
        site.fallDir = bankSide(site.owner, site.pos, site.fallDir);
        return;
    }
    const int n = def(site.type).footprint;
    if (n < 2 && site.type != Type::Level) return;
    site.high = level;
    const Tile c = cornerFor(site.type, site.pos);
    Fixed sum = 0;
    for (int y = 0; y <= n; ++y)
        for (int x = 0; x <= n; ++x)
            if (!fast(c.x + x, c.y + y, &site)) sum += min(abs(map_.vertex(c.x + x, c.y + y) - level), kMost);
    site.progress = -(sum * (site.type == Type::Level ? 45 : 55)).floor();
}

// Moves the ground part of the way to where it shall be: all of it if `left` is 1.
void World::shape(const Entity& site, int left) {
    const Tile c = cornerFor(site.type, site.pos);
    const auto toward = [&](int x, int y, Fixed goal) {
        if (fast(x, y, &site)) return;
        const Fixed wild = map_.wild(x, y), now = map_.vertex(x, y);
        goal = max(clamp(goal, wild - kMost, wild + kMost), kWet);
        moveEarth(x, y, now + (goal - now) / left - wild);
    };
    if (site.type != Type::Ditch) {
        const int n = def(site.type).footprint;
        for (int y = 0; y <= n; ++y)
            for (int x = 0; x <= n; ++x) toward(c.x + x, c.y + y, site.high);
        return;
    }
    const Tile bank{c.x + site.fallDir.x.floor() * 2, c.y + site.fallDir.y.floor() * 2};
    for (int k = 0; k < 4; ++k) {
        const int x = c.x + k % 2, y = c.y + k / 2, bx = bank.x + k % 2, by = bank.y + k / 2;
        toward(x, y, map_.wild(x, y) - kDeep);
        if (fast(bx, by, &site)) continue;
        const bool ditch = map_.vertex(bx, by) < map_.wild(bx, by) - 0.05_fx || std::any_of(std::begin(kRound), std::end(kRound), [&](Tile d) {
            const Entity* o = occupantOf({bx + d.x, by + d.y});
            return o && o->type == Type::Ditch;
        });
        if (!ditch) toward(bx, by, map_.wild(bx, by) + kBank);
    }
}

// How far the work on a site gets in this tick.
int World::digging(const Entity& e, const Entity& site) const {
    if (!isDug(site.type) && site.progress >= 0) return 1;
    const bool hard = frozen(tileOf(site.pos));
    if (hard && now_ % 4) return 0;
    return 1 + (player(e.owner).has(Tech::BonePicks) && (now_ / (hard ? 4 : 1)) % 2);
}

void World::dig(Entity& site, int by) {
    const int make = def(site.type).makeTicks, end = isEarthwork(site.type) ? make : 0, was = end - site.progress;
    site.progress = std::min(make, site.progress + by);
    if (was <= 0 || !(isEarthwork(site.type) || site.high.raw)) return;
    const int left = std::max(0, end - site.progress);
    if (was / kSpade != left / kSpade || !left) shape(site, left / kSpade + 1);
}

// Done here: the nearest site, or the work this building was put up for.
void World::moveOn(Entity& e, Type done, Vec2 at) {
    const Type habit = e.lastWork;
    idle(e);
    Entity* site = nullptr;
    Fixed best = 14;
    for (uint16_t slot : actors_) {
        Entity& s = ents_[slot];
        if (s.owner != e.owner || !isBuilding(s.type) || (s.built() && !s.undone) || distance(s.pos, at) >= 12) continue;
        Fixed d = distance(s.pos, e.pos);
        for (uint16_t o : actors_) if (ents_[o].task == Task::Build && ents_[o].target == s.id) d += 1.5_fx;    // spread out
        if (d < best) { best = d; site = &s; }
    }
    if (site) { assign(e, *site); e.lastWork = habit; return; }
    Entity* next = nullptr;
    if (done == Type::DryingRack) {
        next = ripe(Type::BerryBush) ? nearestResource(e, Type::BerryBush, at, 9) : nullptr;
        if (Entity* fish = nearestResource(e, Type::Shoal, at, 9); fish && (!next || distance(fish->pos, at) < distance(next->pos, at))) next = fish;
    } else if (done == Type::Stockpile) {
        next = nearestResource(e, Type::Tree, at, 9);
        if (Entity* flint = nearestResource(e, Type::Flint, at, 6)) next = flint;
    } else if (habit != Type::None && !isTrap(done)) {
        next = nearestResource(e, habit, e.home, 16);
    }
    if (isTrap(done)) { e.task = Task::Gather; e.lastWork = Type::Snare; e.spell = 0; }      // whoever set it looks after it
    if (next) assign(e, *next);
}

// --- pits --------------------------------------------------------------------------------------------

int World::cold(int p) const {
    int pits = 0;
    for (uint16_t s : actors_) pits += ents_[s].type == Type::StoragePit && ents_[s].owner == p && ents_[s].built();
    return std::min(player(p).raw, pits * kPitMeat);
}

// For whoever has come onto another tile: what is under their feet?
void World::stepOnto(Entity& e) {
    const Tile t = tileOf(e.pos);
    if (t == tileOf(e.prev) || !occupantOf(t)) return;
    Entity& o = ents_[occupant_[static_cast<size_t>(Map::idx(t))]];
    if (!o.built()) return;
    if (o.type == Type::Fence && (e.type == Type::Bear || e.type == Type::Mammoth)) {
        emit({.kind = Event::Breached, .player = o.owner, .at = o.pos, .who = e.id, .type = o.type});
        remove(o);
    } else if (o.type == Type::TrapPit && !o.amount) pitfall(e, o);
}

void World::pitfall(Entity& e, Entity& pit) {
    if (e.airborne || e.trapped || e.downed()) return;
    const bool person = isHuman(e.type), wild = e.task == Task::Flee || e.task == Task::Attack || e.rushing > now_;
    if (person && (e.owner == pit.owner || player(pit.owner).friends)) return;     // they have been told
    if (!person && !wild && rng_.range(0, 99) >= 30) return;                        // smells people, and steps round it
    const bool great = e.type == Type::Mammoth;
    emit({.kind = Event::Pitfall, .player = pit.owner, .at = pit.pos, .who = pit.id, .target = e.id, .type = e.type, .value = great});
    if (great) {                                                    // one leg goes in, and that is the end of the pit
        remove(pit);
        hurt(e, 60, Cause::Fall);
        return;
    }
    pit.amount = 1;
    if (person) e.work = Work::None, halt(e);
    else idle(e);
    e.pos = e.brink = pit.pos;
    e.rushing = 0;
    e.trapped = now_ + static_cast<uint32_t>((person ? 8 : e.type == Type::Deer ? 150 : e.type == Type::Wolf ? 90 : 45) * kTicksPerSecond);
    hurt(e, person ? 8 : 10, Cause::Fall);
}

// True while somebody is down there and cannot get out.
bool World::struggle(Entity& e) {
    if (!e.trapped) return false;
    const Entity* pit = occupantOf(tileOf(e.brink));
    if (now_ < e.trapped && pit && pit->type == Type::TrapPit) {
        e.pos = e.brink;
        e.work = Work::None;
        halt(e);
        return true;
    }
    e.trapped = 0;
    const Gait as = gaitOf(e.type, e.owner);
    for (const Vec2 d : kCompass)
        if (const Tile t = tileOf(e.brink + d * 1.1_fx); passable(t, as)) { e.pos = center(t); break; }
    emit({.kind = Event::Escaped, .player = pit ? pit->owner : uint8_t{0}, .at = e.brink, .target = e.id, .type = e.type});
    return false;
}

Entity* World::caught(const Entity& pit) {
    for (Entity& e : ents_)
        if ((isMobile(e.type) && e.trapped && distance(e.brink, pit.pos) < 0.5_fx) || (e.type == Type::Carcass && e.amount > 0 && distance(e.pos, pit.pos) < 0.7_fx)) return &e;
    return nullptr;
}

// On the round, beside a pit. True while there is something to do here.
bool World::watchPit(Entity& e, Entity& pit) {
    if (!pit.amount) return false;
    Entity* prey = caught(pit);
    if (prey && isMobile(prey->type)) {
        if (isHuman(prey->type) || child(e)) return false;          // that is for others
        e.work = Work::Swing;
        turnTo(e, pit.pos);
        if (++e.workTick < 24) return true;
        e.workTick = 0;
        emit({.kind = Event::Strike, .player = e.owner, .at = pit.pos, .who = e.id, .target = prey->id, .type = Type::Carcass});
        const Task busy = e.task;
        hurt(*prey, def(e.type).damage * 2, Cause::Spear, e.id);    // from above
        e.task = busy;
        return true;
    }
    if (prey) {
        e.work = Work::None;
        e.workTick = 0;
        halt(e);
        e.task = Task::Gather;
        e.lastWork = Type::Carcass;
        e.target = prey->id;
        e.home = prey->pos;
        e.rounds = true;
        return true;
    }
    e.work = Work::Swing;                                           // twigs and grass over it again
    turnTo(e, pit.pos);
    if (++e.workTick < 60) return true;
    e.workTick = 0;
    e.work = Work::None;
    pit.amount = 0;
    return false;
}

// --- fences ------------------------------------------------------------------------------------------

bool World::lets(const Entity& o, Gait as) const {
    if (liesLow(o.type)) return true;
    if (!isBarrier(o.type)) return false;
    if (!o.built()) return true;
    if (o.type == Type::Fence) return as != Gait::Herd;
    return as == peopleOf(o.owner) || (o.type == Type::Gate && player(o.owner).friends && as != Gait::Herd && as != Gait::Great);
}

// Cut off from what they came for: where is the way in?
Entity* World::breach(const Entity& e, Vec2 to) {
    const Gait as = peopleOf(e.owner);
    Entity* best = nullptr;
    Fixed least = 1000;
    for (uint16_t s : actors_) {
        Entity& w = ents_[s];
        if (!isBarrier(w.type) || w.owner == e.owner || !w.built() || lets(w, as) || !reachable(e.pos, w, as)) continue;
        if (const Fixed d = gap(e.pos, w) + distance(w.pos, to) - (w.type == Type::Gate ? 3 : 0); d < least) { least = d; best = &w; }
    }
    return best;
}

// From one side of this wall to the other without going through it: the way strangers would take, or herds if it is
// only a fence. Empty if there is none: it does close something off. Nothing if it has no two sides to stand on.
std::optional<std::vector<Tile>> World::wayRound(const Entity& wall) const {
    const Gait as = wall.type == Type::Fence ? Gait::Herd : peopleOf(3 - wall.owner);
    const Tile at = tileOf(wall.pos);
    std::optional<std::vector<Tile>> way;
    for (const Tile side : {Tile{1, 0}, Tile{0, 1}, Tile{1, 1}, Tile{1, -1}}) {
        const Tile from{at.x + side.x, at.y + side.y}, to{at.x - side.x, at.y - side.y};
        if (!passable(from, as) || !passable(to, as)) continue;
        std::vector<int> before(static_cast<size_t>(Map::N * Map::N), -1), open{Map::idx(from)};
        before[static_cast<size_t>(open[0])] = open[0];
        for (size_t i = 0; i < open.size() && before[static_cast<size_t>(Map::idx(to))] < 0; ++i) {
            const Tile t{open[i] % Map::N, open[i] / Map::N};
            for (const Tile d : {Tile{1, 0}, Tile{-1, 0}, Tile{0, 1}, Tile{0, -1}, Tile{1, 1}, Tile{1, -1}, Tile{-1, 1}, Tile{-1, -1}}) {
                const Tile n{t.x + d.x, t.y + d.y};
                if (!passable(n, as) || before[static_cast<size_t>(Map::idx(n))] >= 0) continue;
                if (d.x && d.y && (!passable({n.x, t.y}, as) || !passable({t.x, n.y}, as))) continue;
                before[static_cast<size_t>(Map::idx(n))] = open[i];
                open.push_back(Map::idx(n));
            }
        }
        way.emplace();
        if (before[static_cast<size_t>(Map::idx(to))] < 0) continue;
        for (int i = Map::idx(to); ; i = before[static_cast<size_t>(i)]) {
            way->push_back({i % Map::N, i / Map::N});
            if (i == before[static_cast<size_t>(i)]) return way;
        }
    }
    return way;
}

// Away in this direction, or as nearly so as fences and thickets allow.
Vec2 World::bolt(const Entity& e, Vec2 away, Fixed far) const {
    const Gait as = gaitOf(e.type, e.owner);
    const Fixed turn = e.seed % 2 ? 1 : -1;
    for (const Vec2 k : {Vec2{1, 0}, Vec2{0.7071_fx, 0.7071_fx}, Vec2{0.7071_fx, -0.7071_fx}, Vec2{0.1736_fx, 0.9848_fx}, Vec2{0.1736_fx, -0.9848_fx}}) {
        const Vec2 dir{away.x * k.x - away.y * k.y * turn, away.y * k.x + away.x * k.y * turn};
        if (clearLine(e.pos, e.pos + dir * far, as)) return e.pos + dir * far;
    }
    return e.pos + away * far;
}

}  // namespace sim
