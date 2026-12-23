// What people, animals, buildings and resources do each tick.
#include <algorithm>
#include <cstdlib>
#include "sim/world.h"

namespace sim {
namespace {

constexpr Fixed kBuildReach = 0.4_fx;

constexpr Fixed reachFor(Type t) {
    switch (t) {
        case Type::Shoal: return 0.95_fx;
        case Type::Tree: return 0.6_fx;
        case Type::Carcass: return 0.3_fx;
        default: return 0.42_fx;
    }
}

int& stockOf(Player& p, Res r) { return r == Res::Food ? p.food : r == Res::Wood ? p.wood : p.stone; }
constexpr Type signOf(Res r) { return r == Res::Food ? Type::BerryBush : r == Res::Wood ? Type::Tree : Type::Flint; }

void turnTo(Entity& e, Vec2 at) {
    const Vec2 d = at - e.pos;
    if (length(d) < 0.02_fx) return;
    e.facing = normalize(e.facing + normalize(d) * 0.35_fx);
}

}  // namespace

// --- Walking --------------------------------------------------------------------------------

bool World::clearLine(Vec2 a, Vec2 b) const {
    const Vec2 d = b - a;
    const Fixed len = length(d);
    if (len < 0.01_fx) return true;
    const Vec2 dir = normalize(d), side{-dir.y * 0.26_fx, dir.x * 0.26_fx};
    const bool dry = !map_.water(tileOf(a));
    for (Fixed s = 0; s < len; s += 0.3_fx) {
        const Vec2 p = a + dir * s;
        if (!walkable(tileOf(p + side)) || !walkable(tileOf(p - side))) return false;
        if (dry && map_.water(tileOf(p))) return false;
    }
    return walkable(tileOf(b));
}

// The labels of the ground somebody stands on, or right beside if they stand in a doorway or among trees.
std::array<uint16_t, 9> World::footing(Vec2 p) const {
    std::array<uint16_t, 9> out{};
    const Tile t = tileOf(p);
    auto region = [&](Tile n) { return Map::inside(n) ? region_[static_cast<size_t>(Map::idx(n))] : uint16_t{0}; };
    if ((out[0] = region(t))) return out;
    size_t i = 0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x) out[i++] = region({t.x + x, t.y + y});
    return out;
}

// Is there ground within `reach` of a square around `to` that one can walk to? Same measure as the path-finder's.
bool World::connected(Vec2 from, Vec2 to, Fixed half, Fixed reach) const {
    const auto mine = footing(from);
    const Tile c = tileOf(to);
    const int r = (half + reach).floor() + 1;
    for (int y = c.y - r; y <= c.y + r; ++y)
        for (int x = c.x - r; x <= c.x + r; ++x) {
            if (!Map::inside({x, y})) continue;
            const uint16_t there = region_[static_cast<size_t>(Map::idx({x, y}))];
            if (!there || std::find(mine.begin(), mine.end(), there) == mine.end()) continue;
            const Vec2 p = center({x, y});
            if (length({max(abs(p.x - to.x) - half, 0), max(abs(p.y - to.y) - half, 0)}) < reach + 0.1_fx) return true;
        }
    return false;
}

std::optional<Tile> World::nearestConnected(Vec2 from, Vec2 to) const {
    const auto mine = footing(from);
    const Tile c = tileOf(to);
    std::optional<Tile> best;
    Fixed bestD = 1000;
    for (int r = 0; r < Map::N && Fixed(r) - 1 < bestD; ++r)        // ring by ring
        for (int y = c.y - r; y <= c.y + r; ++y)
            for (int x = c.x - r; x <= c.x + r; x += (y == c.y - r || y == c.y + r || !r) ? 1 : 2 * r) {
                if (!Map::inside({x, y})) continue;
                const uint16_t there = region_[static_cast<size_t>(Map::idx({x, y}))];
                if (!there || std::find(mine.begin(), mine.end(), there) == mine.end()) continue;
                if (const Fixed d = distance(center({x, y}), to); d < bestD) { bestD = d; best = Tile{x, y}; }
            }
    return best;
}

// A* over tiles. If the goal cannot be reached the path leads as close as possible and the
// function returns false.
bool World::findPath(Vec2 from, Vec2 to, Fixed reach, int half2, std::vector<Vec2>& out) {
    out.clear();
    const Tile start = tileOf(from);
    if (!Map::inside(start)) return false;
    ++stamp_;
    Fixed half = Fixed::ratio(half2, 2);
    // Can we get there at all? If not, do not search the whole valley to find out: head for the nearest spot we can reach.
    const bool cutOff = !connected(from, to, half, reach);
    if (cutOff) {
        const std::optional<Tile> near = nearestConnected(from, to);
        if (!near) return false;
        to = center(*near);
        half = 0;
        reach = 0.4_fx;
    }
    // Remaining distance in tenths of a tile, never an overestimate.
    auto remaining = [&](Tile t) {
        const Vec2 c = center(t);
        const Fixed dx = max(abs(c.x - to.x) - half, 0), dy = max(abs(c.y - to.y) - half, 0);
        return static_cast<uint32_t>((max(length({dx, dy}) - reach, 0) * 10).floor());
    };
    using Node = std::pair<uint32_t, uint32_t>;  // estimated total, tile
    static constexpr auto later = [](const Node& a, const Node& b) { return a > b; };
    std::vector<Node> open;
    const auto s = static_cast<uint32_t>(Map::idx(start));
    mark_[s] = stamp_;
    cost_[s] = 0;
    from_[s] = s;
    open.push_back({remaining(start), s});
    uint32_t best = s, bestLeft = remaining(start);
    int budget = 7000;
    while (!open.empty() && budget-- > 0) {
        std::pop_heap(open.begin(), open.end(), later);
        const auto [f, cur] = open.back();
        open.pop_back();
        const Tile t{static_cast<int>(cur) % Map::N, static_cast<int>(cur) / Map::N};
        const uint32_t left = remaining(t);
        if (f > cost_[cur] + left) continue;  // stale entry
        if (left < bestLeft) { best = cur; bestLeft = left; }
        if (left == 0) break;
        for (int d = 0; d < 8; ++d) {
            static constexpr int dx[] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[] = {0, 0, 1, -1, 1, -1, 1, -1};
            const Tile n{t.x + dx[d], t.y + dy[d]};
            if (!walkable(n)) continue;
            if (d >= 4 && (!walkable({n.x, t.y}) || !walkable({t.x, n.y}))) continue;
            const auto ni = static_cast<uint32_t>(Map::idx(n));
            const uint32_t c = cost_[cur] + (d < 4 ? 10u : 14u) + (map_.water(n) ? 8u : 0u);
            if (mark_[ni] == stamp_ && cost_[ni] <= c) continue;
            mark_[ni] = stamp_;
            cost_[ni] = c;
            from_[ni] = cur;
            open.push_back({c + remaining(n), ni});
            std::push_heap(open.begin(), open.end(), later);
        }
    }
    std::vector<Vec2> tiles;
    for (uint32_t i = best; i != s; i = from_[i])
        tiles.push_back(center({static_cast<int>(i) % Map::N, static_cast<int>(i) / Map::N}));
    std::reverse(tiles.begin(), tiles.end());
    // Pull the string tight: people do not walk along grid lines.
    Vec2 at = from;
    for (size_t i = 0; i < tiles.size();) {
        size_t j = i;
        while (j + 1 < tiles.size() && j - i < 24 && clearLine(at, tiles[j + 1])) ++j;
        out.push_back(at = tiles[j]);
        i = j + 1;
    }
    return bestLeft == 0 && !cutOff;
}

void World::walkTo(Entity& e, Vec2 goal) {
    e.goal = goal;
    e.step = 0;
    e.stuck = 0;
    e.best = 1000;
    if (clearLine(e.pos, goal)) { e.path.assign(1, goal); return; }
    if (findPath(e.pos, goal, 0.75_fx, 0, e.path) && walkable(tileOf(goal))) e.path.push_back(goal);
}

bool World::follow(Entity& e) {
    if (e.step >= e.path.size()) return true;
    Fixed pace = def(e.type).speed / kTicksPerSecond;
    if (map_.water(tileOf(e.pos))) pace = pace * 0.6_fx;
    if (e.owner) {
        if (player(e.owner).has(Tech::Boots)) pace = pace * 1.1_fx;
        if (player(e.owner).owed) pace = pace * 0.8_fx;
        if (e.sick || e.hp * 3 < def(e.type).hp) pace = pace * 0.65_fx;
        else if (e.warmth < 200) pace = pace * 0.8_fx;
        if (e.hasLoot()) pace = pace * 0.85_fx;  // a thief can be caught
        if (child(e)) pace = pace * 0.85_fx;
    }
    if (isAnimal(e.type) && e.task == Task::Move) pace = pace * 0.35_fx;
    while (e.step < e.path.size()) {
        const Vec2 to = e.path[e.step];
        const Fixed d = distance(e.pos, to);
        if (d <= pace) {
            e.pos = to;
            ++e.step;
            e.best = 1000;
            e.stuck = 0;
            break;
        }
        const Vec2 dir = normalize(to - e.pos), next = e.pos + dir * pace;
        if (map_.passableGround(tileOf(next)) || !map_.passableGround(tileOf(e.pos))) e.pos = next;  // never up a cliff or into the deep
        turnTo(e, e.pos + dir);
        if (d < e.best - 0.02_fx) { e.best = d; e.stuck = 0; }
        else ++e.stuck;
        break;
    }
    return e.step >= e.path.size();
}

bool World::approach(Entity& e, const Entity& target, Fixed reach) {
    const Fixed g = gap(e.pos, target);
    const Vec2 at = target.workPos();
    // In a crowd, near enough is good enough; and whoever has begun does not stop for a nudge.
    const Fixed slack = e.stuck > 12 || e.work != Work::None ? 0.5_fx : 0_fx;
    if (g <= reach + slack) {
        e.path.clear();
        e.step = 0;
        e.stuck = 0;
        turnTo(e, at);
        return true;
    }
    if (e.repath > 0) --e.repath;
    const bool done = e.step >= e.path.size();
    if ((done || distance(e.goal, at) > 1 || e.stuck > 24) && e.repath == 0) {
        const bool building = isBuilding(target.type);
        const Fixed loose = max(reach, building ? 0.75_fx : 1.2_fx);
        if (g > loose) {
            // Tiles are coarser than our reach: if the path-finder thinks we have arrived, close in directly.
            if (findPath(e.pos, at, loose + (building ? 0_fx : def(target.type).radius), building ? def(target.type).footprint : 0, e.path) &&
                e.path.empty())
                e.path.assign(1, at);
        } else {
            e.path.assign(1, at);  // last step: straight in, we stop as soon as we are within reach
        }
        const int patience = e.stuck;
        e.goal = at;
        e.step = 0;
        // Not a fresh start: a new path that leads nowhere either must keep the count of wasted ticks.
        e.best = e.path.empty() ? 1000_fx : distance(e.pos, e.path[0]);
        e.repath = 12;
        if (e.path.empty()) e.stuck = patience + 40;
    }
    follow(e);
    return false;
}

void World::separate() {
    constexpr int cells = Map::N / 2;
    static constexpr uint16_t none = 0;
    std::vector<uint16_t> head(static_cast<size_t>(cells) * cells, none), next(ents_.size(), none);
    auto cellOf = [](Vec2 p) { return Tile{std::clamp(p.x.floor() / 2, 0, cells - 1), std::clamp(p.y.floor() / 2, 0, cells - 1)}; };
    for (uint16_t i : actors_)
        if (isMobile(ents_[i].type)) {
            const Tile c = cellOf(ents_[i].pos);
            uint16_t& h = head[static_cast<size_t>(c.y * cells + c.x)];
            next[i] = h;
            h = i;
        }
    auto nudge = [&](Entity& e, Vec2 by) {
        const Vec2 p = e.pos + by;
        const Tile a = tileOf(e.pos), b = tileOf(p);
        // Nobody is squeezed through the gap where two trees touch: there may be no way back.
        if (walkable(b) && (a.x == b.x || a.y == b.y || (walkable({a.x, b.y}) && walkable({b.x, a.y})))) e.pos = p;
    };
    for (uint16_t i : actors_) {
        Entity& a = ents_[i];
        if (!isMobile(a.type)) continue;
        if (const Entity* wall = occupantOf(tileOf(a.pos)); wall && isBuilding(wall->type))
            a.pos += normalize(a.pos - wall->pos) * 0.12_fx;  // step out from under a new building
        const Tile c = cellOf(a.pos);
        for (int y = std::max(0, c.y - 1); y <= std::min(cells - 1, c.y + 1); ++y)
            for (int x = std::max(0, c.x - 1); x <= std::min(cells - 1, c.x + 1); ++x)
                for (uint16_t j = head[static_cast<size_t>(y * cells + x)]; j; j = next[j]) {
                    if (j <= i) continue;
                    Entity& b = ents_[j];
                    const Fixed want = def(a.type).radius + def(b.type).radius;
                    const Vec2 d = b.pos - a.pos;
                    if (abs(d.x) >= want || abs(d.y) >= want) continue;
                    const Fixed dist = length(d);
                    if (dist >= want) continue;
                    const Vec2 dir = dist.raw ? normalize(d) : Vec2{1, 0};
                    const Fixed push = (want - dist) * 0.3_fx;
                    // The idle make way for the walking, the walking go around those at work.
                    auto weight = [](const Entity& e) { return e.work != Work::None && e.work != Work::Eat ? 2 : e.task != Task::Idle ? 1 : 0; };
                    const int wa = weight(a), wb = weight(b);
                    if (wa <= wb) nudge(a, dir * -push);
                    if (wb <= wa) nudge(b, dir * push);
                }
    }
}

// --- Orders ---------------------------------------------------------------------------------

void World::idle(Entity& e) {
    if (e.task == Task::Learn) {  // called away before the lesson was over: the spear goes back on the rack
        const Cost c = def(Type::Hunter).cost;
        players_[e.owner].wood += c.wood;
        players_[e.owner].stone += c.stone;
    }
    e.task = Task::Idle;
    e.target = {};
    e.path.clear();
    e.step = 0;
    e.stuck = 0;
    e.repath = 0;
    e.work = Work::None;
    e.workTick = 0;
    e.aggressive = false;
}

void World::assign(Entity& e, const Entity& t) {
    const bool gatherer = e.type == Type::Gatherer;
    if (isHuman(t.type) && t.owner == e.owner && !child(e) && (t.downed() || (child(t) && t.sick))) {
        idle(e);
        e.task = Task::Tend;
        e.target = t.id;
        return;
    }
    // Children pick berries; everything else is kept away from them.
    if (child(e) && (isAnimal(t.type) || (isResource(t.type) && t.type != Type::BerryBush) || (isBuilding(t.type) && !t.built()))) return;
    idle(e);
    e.target = t.id;
    if (t.type == Type::Cave && !t.owner) { e.task = Task::Build; return; }  // to move in
    if (isBuilding(t.type) && t.owner == e.owner) {
        if (gatherer && (!t.built() || t.hp < def(t.type).hp)) { e.task = Task::Build; return; }
        if (gatherer && e.cargo && accepts(t.type, e.cargoRes)) { e.task = Task::Return; return; }
        e.task = Task::Move;
        e.target = {};
        walkTo(e, t.pos);
        return;
    }
    if (isResource(t.type)) {
        if (gatherer || t.type == Type::Carcass || t.type == Type::Tree) {
            e.task = Task::Gather;
            e.lastWork = t.type;
            e.home = t.pos;
        } else {
            e.task = Task::Move;
            e.target = {};
            e.home = t.pos;
            walkTo(e, t.pos);
        }
        return;
    }
    if (t.owner == e.owner) {
        e.task = Task::Move;
        e.target = {};
        e.home = t.pos;
        walkTo(e, t.pos);
        return;
    }
    e.task = Task::Attack;
    e.lastWork = isAnimal(t.type) ? Type::Carcass : Type::None;
    e.home = t.pos;
}

Entity* World::nearestResource(const Entity& e, Type like, Vec2 around, int radius) {
    Entity* best = nullptr;
    Fixed bestD = radius;
    for (Entity& r : ents_) {
        if (r.type == Type::BerryBush && winter()) continue;
        const bool prey = like == Type::Carcass && r.type == Type::Deer && !child(e);
        if ((r.type != like && !prey) || (!prey && r.amount <= 0)) continue;
        Fixed d = distance(around, r.pos) + distance(e.pos, r.pos) * 0.25_fx;
        if (prey) d += 4;
        if (d >= bestD || !explored(e.owner, tileOf(r.pos)) || !reachable(e.pos, r)) continue;
        if (like == Type::Carcass) {  // nobody walks up to a kill with its owner still there
            bool guarded = false;
            for (uint16_t slot : actors_)
                if (const Entity& g = ents_[slot]; (g.type == Type::Wolf || g.type == Type::Lion || g.type == Type::Bear) && distance(g.pos, r.pos) < 8) guarded = true;
            if (guarded) continue;
        }
        best = &r;
        bestD = d;
    }
    return best;
}

Entity* World::nearestDropoff(const Entity& e, Res r) {
    Entity* best = nullptr;
    Fixed bestD = 1000;
    for (uint16_t slot : actors_) {
        Entity& b = ents_[slot];
        if (b.owner != e.owner || !accepts(b.type, r) || !b.built() || !reachable(e.pos, b)) continue;
        if (const Fixed d = gap(e.pos, b); d < bestD) { best = &b; bestD = d; }
    }
    return best;
}

Entity* World::nearestFoe(const Entity& e, Fixed radius) {
    Entity* best = nullptr;
    Fixed bestD = radius;
    for (uint16_t slot : actors_) {
        Entity& f = ents_[slot];
        if (f.type == Type::None || f.owner == e.owner) continue;
        // The other tribe is left in peace until somebody comes for blood.
        const Entity* prey = f.owner && f.task == Task::Attack ? find(f.target) : nullptr;
        const bool war = e.aggressive || f.aggressive || f.hasLoot() || (prey && prey->owner == e.owner);
        const bool rival = f.owner != 0 && war && (isHuman(f.type) || (e.aggressive && isBuilding(f.type)));
        if (f.downed() || (!rival && f.type != Type::Wolf && f.type != Type::Lion && f.type != Type::Bear)) continue;
        if (e.aggressive && f.type == Type::Gatherer && f.task != Task::Attack && !f.hasLoot()) continue;  // they came for food, not for unarmed people
        Fixed d = gap(e.pos, f);
        if (isBuilding(f.type) && prize(e, f) && gap(e.home, f) > 8) continue;  // not what they marched for
        if (isBuilding(f.type)) d += prize(e, f) ? 3 + gap(e.home, f) * 0.5_fx : 12_fx;  // people first, then the stores
        if (d < bestD) { best = &f; bestD = d; }
    }
    return best;
}

bool World::firelit(Vec2 p) const {
    for (uint16_t slot : actors_)
        if (const Entity& e = ents_[slot]; (e.type == Type::Hearth || e.type == Type::Campfire) && e.lit() &&
                distance(e.pos, p) < (e.type == Type::Hearth ? 9 : 6)) return true;
    return false;
}

// --- People ---------------------------------------------------------------------------------

void World::tickHuman(Entity& e) {
    if (e.cooldown > 0) --e.cooldown;
    feel(e);
    if (e.type == Type::None || e.task == Task::Down) return;
    if (e.stuck > 160) {  // the way is barred; stop trying
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        return;
    }
    if ((now_ + e.id.v) % 100 == 0)  // shut in among trees or huts: find a gap
        if (const Entity* fire = nullptr; std::any_of(actors_.begin(), actors_.end(), [&](uint16_t s) {
                const Entity& b = ents_[s];
                if (b.owner != e.owner || b.type != Type::Hearth) return false;
                if (reachable(e.pos, b) && walkable(tileOf(e.pos))) { fire = nullptr; return true; }
                fire = &b;
                return false;
            }) == false && fire) {
            const Tile c = tileOf(e.pos);
            Fixed near = 5;
            Vec2 gapAt = e.pos;
            for (int y = -4; y <= 4; ++y)
                for (int x = -4; x <= 4; ++x)
                    if (const Tile t{c.x + x, c.y + y}; Map::inside(t) && walkable(t) && distance(center(t), e.pos) < near && reachable(center(t), *fire)) {
                        near = distance(center(t), e.pos);
                        gapAt = center(t);
                    }
            e.pos = gapAt;
            e.path.clear();
            e.step = 0;
        }
    switch (e.task) {
        case Task::Idle:
            if (e.type == Type::Hunter && (now_ + e.id.v) % 10 == 0)
                if (const Entity* foe = nearestFoe(e, 8)) { e.task = Task::Attack; e.target = foe->id; e.home = e.pos; }
            if (e.aggressive && !e.cargo && e.task == Task::Idle && (now_ + e.id.v) % 40 == 0) {  // the stores are empty and nobody is left to fight: home
                const Entity *mine = nullptr, *theirs = nullptr;
                for (uint16_t slot : actors_) {
                    const Entity& b = ents_[slot];
                    if (b.owner == e.owner && b.type == Type::Hearth) mine = &b;
                    if (b.owner && b.owner != e.owner && isBuilding(b.type) && gap(e.pos, b) < 8) theirs = &b;
                }
                if (mine && theirs) {
                    e.aggressive = false;
                    e.task = Task::Move;
                    walkTo(e, mine->pos + Vec2{0, 3});
                }
            }
            if (e.cargo && (now_ + e.id.v) % 50 == 0 && nearestDropoff(e, e.cargoRes)) e.task = Task::Return;  // nobody stands about with full arms
            break;
        case Task::Flee:
        case Task::Move:
            if (e.aggressive && (now_ + e.id.v) % 8 == 0)
                if (const Entity* foe = nearestFoe(e, 7)) { e.task = Task::Attack; e.target = foe->id; break; }
            if (follow(e)) {
                const bool march = e.aggressive && e.type == Type::Hunter;
                idle(e);
                e.aggressive = march;  // having marched there, they keep at it
                break;
            }
            if (e.stuck > 24) {
                if (distance(e.pos, e.goal) < 2.5_fx) idle(e);
                else { const int s = e.stuck; walkTo(e, e.goal); e.stuck = s + 20; e.best = 1000; }
            }
            break;
        case Task::Gather: gather(e); break;
        case Task::Return: bringHome(e); break;
        case Task::Build: construct(e); break;
        case Task::Attack: fight(e); break;
        case Task::Warm:
        case Task::Rest: recover(e); break;
        case Task::Tend: tend(e); break;
        case Task::Learn: learn(e); break;
        case Task::Down: break;
    }
}

// --- The body: cold, wounds, illness --------------------------------------------------------

Entity* World::nearestShelter(const Entity& e, bool fireOnly) {
    Entity* best = nullptr;
    Fixed bestD = 60;
    for (uint16_t slot : actors_) {
        Entity& b = ents_[slot];
        const bool fire = (b.type == Type::Hearth || b.type == Type::Campfire) && b.lit();
        const bool hut = isRoof(b.type) && b.built() && !fireOnly && (warmRoof(b) || (e.task == Task::Rest && e.warmth > 500));
        if (b.owner != e.owner || (!fire && !hut)) continue;
        if (const Fixed d = gap(e.pos, b); d < bestD && reachable(e.pos, b)) { best = &b; bestD = d; }
    }
    return best;
}

bool World::warmRoof(const Entity& hut) const {
    const int far = hut.type == Type::Cave ? 6 : 13;  // embers can be carried into a hut; a cave wants its own fire at the mouth
    for (uint16_t slot : actors_)
        if (const Entity& f = ents_[slot]; (f.type == Type::Hearth || f.type == Type::Campfire) && f.owner == hut.owner && f.lit() && distance(f.pos, hut.pos) < far) return true;
    return false;
}

void World::sicken(Entity& e) {
    if (e.sick || e.downed()) return;
    e.sick = kSickTicks;
    e.pushed = false;
    emit({.kind = Event::Sick, .player = e.owner, .at = e.pos, .target = e.id});
}

void World::feel(Entity& e) {
    if (e.grownAt && now_ == e.grownAt) emit({.kind = Event::Grown, .player = e.owner, .at = e.pos, .target = e.id});
    if (e.task == Task::Down) { lieDown(e); return; }
    if (child(e) && e.seed % 3 == 0 && now_ + kFeverAt == e.grownAt) {
        e.hp = std::min(e.hp, def(e.type).hp / 2);
        sicken(e);
    }
    if ((now_ + e.id.v) % 10) return;

    const Player& pl = player(e.owner);
    const Def& d = def(e.type);
    bool fire = false, roof = false, cosy = false, cave = false;
    for (uint16_t slot : actors_) {
        const Entity& b = ents_[slot];
        if (b.owner != e.owner) continue;
        if (b.type == Type::Hearth || b.type == Type::Campfire) fire |= b.lit() && distance(b.pos, e.pos) < 5;
        else if (b.type == Type::Cave) { if (gap(e.pos, b) < 1.4_fx) { roof = cave = true; cosy |= warmRoof(b); } }
        else if (b.type == Type::Hut || b.type == Type::BoneHouse) { if (b.built() && gap(e.pos, b) < 1.2_fx) { roof = true; cave |= b.type == Type::BoneHouse; cosy |= warmRoof(b); } }
    }
    const bool wet = map_.water(tileOf(e.pos));
    const int chill = std::max(0, 12 - temperature()) + (wet ? 9 : 0);
    if (fire) e.warmth += 40;
    else if (cosy && !wet) e.warmth += cave ? 20 : 8;
    else e.warmth += chill ? -(chill * (pl.has(Tech::FurCoats) ? 1 : pl.has(Tech::Furs) ? 2 : 4) / 2 / (cave ? 20 : roof ? 12 : child(e) ? 4 : 5) + 1) : 6;
    e.warmth = std::clamp(e.warmth, 0, kWarm);

    const uint32_t beat = now_ / 10 + (e.id.v & 0xFFFF);
    if (e.warmth == 0 && beat % (temperature() < -5 ? 2 : 5) == 0) {  // deep cold: a strong adult lasts forty seconds
        if (e.hp == d.hp || beat % 20 == 0) emit({.kind = Event::Freezing, .player = e.owner, .at = e.pos, .target = e.id});
        if (rng_.range(0, 30) == 0) sicken(e);
        hurt(e, {}, 1);
        if (e.downed()) return;
    }
    if (pl.hungry >= 2 && pl.owed * 2 > mealFor(e.owner) && beat % (16 + e.seed % 4 * 8) == 0) {  // from the second evening without food; some last longer than others
        hurt(e, {}, 1);
        if (e.downed()) return;
    }
    const bool resting = e.task == Task::Rest && (fire || (child(e) ? cosy : roof)) && e.path.empty();
    if (e.sick && child(e)) {
        // A child gets through a fever by the fire with a grown-up at its side, and hardly ever alone. Anybody will do.
        bool carer = false;
        for (uint16_t slot : actors_) {
            Entity& h = ents_[slot];
            if (h.owner != e.owner || !isHuman(h.type) || h.downed() || h.sick || child(h)) continue;
            carer |= h.task == Task::Tend && h.target == e.id;
        }
        const bool held = carer && resting;
        e.sick = std::max(0, e.sick - (held ? 25 : 10));
        if (!held && beat % (resting ? 6 : 3) == 0) {
            hurt(e, {}, 1);
            if (e.downed()) return;
        }
    } else if (e.sick) {
        e.sick = std::max(0, e.sick - (resting ? 25 : 10));
        if (!resting && beat % 12 == 0) {
            hurt(e, {}, 1);
            if (e.downed()) return;
        }
    } else if (e.hp < d.hp && !pl.owed && e.warmth > 300 && beat % (resting ? 3 : 24) == 0) {
        ++e.hp;
        if (e.hp * 10 >= d.hp * 9) e.falls = 0;
    }

    // People look after themselves unless told to carry on.
    const bool working = e.task == Task::Idle || e.task == Task::Gather || e.task == Task::Return || e.task == Task::Build ||
                         (e.task == Task::Attack && !e.aggressive && !e.pushed);
    if (!working) return;
    const bool weak = (e.sick || e.hp * 5 < d.hp * 2) && !e.hasLoot();  // a thief rests at home, not on the way
    if (weak && !e.pushed && nearestShelter(e, false)) {
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Rest;
    } else if (e.warmth < 220 && nearestShelter(e, false)) {
        const Type habit = e.lastWork;
        idle(e);
        e.lastWork = habit;
        e.task = Task::Warm;
    }
}

void World::recover(Entity& e) {
    const bool warming = e.task == Task::Warm;
    const bool well = warming ? e.warmth > 850 : (!e.sick && e.hp * 10 >= def(e.type).hp * 9);
    if (well) {
        const Type habit = e.lastWork;
        idle(e);
        e.pushed = false;
        if (habit != Type::None) e.task = e.cargo ? Task::Return : Task::Gather;
        return;
    }
    const Entity* s = nearestShelter(e, false);
    if (!s) { if (warming) idle(e); return; }  // no fire, no roof: rest where you are
    const Fixed close = isRoof(s->type) ? 0.5_fx : 1.3_fx;
    if (gap(e.pos, *s) <= close + 0.6_fx && e.path.empty()) { turnTo(e, s->pos); return; }
    if (approach(e, *s, close)) e.path.clear();
}

void World::lieDown(Entity& e) {
    if (now_ >= e.diesAt()) { die(e); return; }
    if (e.tended >= kTendTicks) {
        e.downedAt = 0;
        e.tended = 0;
        e.hp = std::max(4, def(e.type).hp / 5);
        e.sick = 0;
        emit({.kind = Event::Saved, .player = e.owner, .at = e.pos, .target = e.id});
        idle(e);
        sicken(e);  // the wound will fester; only rest helps now
        e.warmth = std::max(e.warmth, 700);  // wrapped in somebody else's hides: enough to reach a fire, if there is one
        e.task = Task::Rest;
        return;
    }
    if ((now_ + e.id.v) % 10) return;
    // Whoever is closest drops what they are doing and runs.
    Entity* helper = nullptr;
    Fixed best = 14;
    for (uint16_t slot : actors_) {
        Entity& h = ents_[slot];
        if (h.owner != e.owner || !isHuman(h.type) || h.id == e.id || h.downed()) continue;
        if (h.task == Task::Tend && h.target == e.id) return;
        if (h.task == Task::Attack || h.task == Task::Tend || h.task == Task::Move || child(h)) continue;
        if (const Fixed d = distance(h.pos, e.pos); d < best) { best = d; helper = &h; }
    }
    if (!helper) return;
    const Type habit = helper->lastWork;
    assign(*helper, e);
    helper->lastWork = habit;
}

void World::tend(Entity& e) {
    Entity* t = get(e.target);
    const bool fever = t && !t->downed() && child(*t) && t->sick;
    if (!t || (!t->downed() && !fever)) {
        const Type habit = e.lastWork;
        idle(e);
        if (habit != Type::None && e.type == Type::Gatherer) e.task = Task::Gather;
        return;
    }
    if (!approach(e, *t, 0.45_fx)) return;
    e.work = Work::Swing;
    e.workTick = (e.workTick + 1) % 30;
    if (!fever) ++t->tended;
}

void World::die(Entity& e) {
    const uint16_t name = e.name;
    const uint8_t owner = e.owner;
    const Vec2 at = e.pos;
    const uint32_t seed = e.seed;
    Player& pl = players_[owner];
    pl.fallen.push_back(name);
    pl.grief = std::min(pl.grief + kGriefTicks, kGriefTicks * 3);
    emit({.kind = Event::Death, .player = owner, .at = at, .target = e.id, .type = e.type, .value = name});
    remove(e);
    const Id cairn = spawn(Type::Grave, owner, at);  // takes over the slot just freed, so nothing moves
    Entity& g = *get(cairn);
    g.name = name;
    g.seed = seed;
}

Entity* World::apprenticeFor(const Entity& lodge) {
    Entity* best = nullptr;
    Fixed bestD = 1000;
    for (uint16_t slot : actors_) {
        Entity& e = ents_[slot];
        if (e.owner != lodge.owner || e.type != Type::Gatherer || child(e) || e.sick || e.downed() || e.task == Task::Learn) continue;
        const Fixed d = distance(e.pos, lodge.pos) + (e.task == Task::Idle ? 0 : 40);
        if (d < bestD && reachable(e.pos, lodge)) { best = &e; bestD = d; }
    }
    return best;
}

void World::learn(Entity& e) {
    const Entity* lodge = get(e.target);
    if (!lodge) { idle(e); return; }
    if (!approach(e, *lodge, kBuildReach)) return;
    e.work = Work::Swing;
    if (++e.workTick < def(Type::Hunter).makeTicks) return;
    e.type = Type::Hunter;
    e.hp += def(Type::Hunter).hp - def(Type::Gatherer).hp;
    e.cargo = 0;
    e.lastWork = Type::None;
    e.task = Task::Idle;
    idle(e);
    emit({.kind = Event::Trained, .player = e.owner, .at = e.pos, .who = e.id, .type = Type::Hunter});
}

// A fire is a hungry animal: it eats the tribe's wood, faster in the dark, and cooks in return.
void World::burn(Entity& f) {
    if (!f.built()) return;
    Player& pl = players_[f.owner];
    const bool wasLit = f.fuel > 0;
    const int before = f.fuel;
    bool sheltered = false;                                         // out of the wind, wood lasts longer
    for (uint16_t s : actors_) sheltered |= ents_[s].type == Type::Cave && ents_[s].owner == f.owner && distance(ents_[s].pos, f.pos) < 6;
    const int appetite = (f.type == Type::Hearth ? 75 : 160) * (sheltered ? 3 : 2) / 2 / (night() ? 2 : 1) * 10 / (winter() ? 18 : 10);
    if ((now_ + f.id.v) % static_cast<uint32_t>(appetite) == 0 && f.fuel > 0) --f.fuel;
    if (f.fuel < fuelRoom(f.type) && pl.wood > 0 && now_ % 10 == 0) { --pl.wood; ++f.fuel; }
    else if (f.fuel < 5 && pl.parts.bone > 0 && now_ % 10 == 0) { --pl.parts.bone; f.fuel += 3; }  // greasy bones burn when the wood is gone
    if (!pl.wood && f.fuel == fuelRoom(f.type) / 2 && before > f.fuel) emit({.kind = Event::LowFire, .player = f.owner, .at = f.pos, .who = f.id});
    if (wasLit != (f.fuel > 0)) emit({.kind = f.fuel ? Event::FireLit : Event::FireOut, .player = f.owner, .at = f.pos, .who = f.id});
    if (f.fuel && pl.raw > 0 && (now_ + f.id.v) % 20 == 0) {
        --pl.raw;
        const int meal = now_ % 80 < 20 ? 2 : 1;  // cooking draws more out of the same meat
        const int paid = std::min(meal, pl.owed);
        pl.owed -= paid;
        if (!pl.owed) pl.hungry = 0;
        pl.food += meal - paid;
    }
}

void World::gather(Entity& e) {
    Entity* r = get(e.target);
    if (e.stuck > 80 && r) { r = nullptr; e.stuck = 0; }  // cannot get at this one, try a neighbour
    if (!r || !isResource(r->type) || r->amount <= 0 || (r->type == Type::BerryBush && winter())) {
        e.work = Work::None;
        r = e.cargo >= carryLimit(e) ? nullptr : nearestResource(e, e.lastWork, e.home, 13);
        if (!r) {
            if (e.cargo) { e.task = Task::Return; e.target = {}; e.path.clear(); e.step = 0; }
            else {
                emit({.kind = Event::NoWork, .player = e.owner, .at = e.pos, .target = e.id, .type = e.lastWork});
                idle(e);
                e.lastWork = Type::None;
            }
            return;
        }
        e.target = r->id;
        e.path.clear();
        e.step = 0;
        e.home = r->pos;
        if (isAnimal(r->type)) { e.task = Task::Attack; return; }
    }
    if (!approach(e, *r, reachFor(r->type))) {
        e.work = Work::None;
        e.workTick = 0;
        return;
    }
    if (r->felled() && now_ < r->fellAt + kFallTicks) {  // stand back and watch it come down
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
    if (pl.owed && now_ % 3 == 0) --speed;
    if (pl.grief && now_ % 4 == 0) --speed;                // hard to swing an axe with a heavy heart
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
                fell(*r, e);
                emit({.kind = Event::TreeCracks, .at = r->pos, .target = r->id});
            }
        } else {
            const bool fishing = r->type == Type::Shoal;
            e.lastStrikeHit = !fishing || rng_.range(0, 99) < (pl.has(Tech::BoneHooks) ? 90 : 62);
            if (e.lastStrikeHit) {
                const int got = std::min({stroke.yield + (fishing && pl.has(Tech::Harpoons) ? 3 : 0), r->amount, carryLimit(e) - e.cargo});
                e.cargo += got;
                r->amount -= got;
                auto take = [&](int Parts::*what) {
                    if (r->parts.*what <= 0) return false;
                    --(r->parts.*what);
                    ++(e.parts.*what);
                    return true;
                };
                if (got && r->type == Type::Carcass && !take(&Parts::hide) && !take(&Parts::fur) && !take(&Parts::bone)) take(&Parts::ivory);
            }
            if (fishing) emit({.kind = e.lastStrikeHit ? Event::FishCaught : Event::FishMissed, .at = r->pos, .who = e.id});
        }
    }
    if (e.workTick >= stroke.cycle) {
        e.workTick = 0;
        if (e.cargo >= carryLimit(e)) {
            e.work = Work::None;
            e.task = Task::Return;
            e.path.clear();
            e.step = 0;
        }
    }
}

// Trees come down away from the axe, but a good cutter steers them towards open ground.
void World::fell(Entity& tree, const Entity& cutter) {
    tree.fellAt = now_;
    const Vec2 away = normalize(tree.pos - cutter.pos), side{away.y, -away.x};
    const Vec2 tries[] = {away * 2 + side, away * 2 - side, away + side * 2, away - side * 2, side * 2 - away, side * -2 - away};
    tree.fallDir = normalize(tries[0]);
    tree.log = tree.pos;
    for (const Vec2 t : tries) {
        const Vec2 dir = normalize(t), at = tree.pos + dir * 1.15_fx;
        if (!walkable(tileOf(at)) || !clearLine(at, at + dir * 0.4_fx)) continue;
        if (!connected(cutter.pos, center(tileOf(at)), 0, 0)) continue;  // not into a thicket where nobody can get at it
        tree.fallDir = dir;
        tree.log = at;
        break;
    }
}

void World::bringHome(Entity& e) {
    e.work = Work::None;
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
    if (e.cargoFrom == Type::Carcass || e.cargoFrom == Type::Shoal) {
        pl.raw += n;
    } else if (e.cargoRes == Res::Food) {
        const int paid = std::min(n, pl.owed);
        pl.owed -= paid;
        if (!pl.owed) pl.hungry = 0;
        pl.food += n - paid;
    } else {
        (e.cargoRes == Res::Wood ? pl.wood : pl.stone) += n;
    }
    e.cargo = 0;
    e.task = e.lastWork == Type::None ? Task::Idle : Task::Gather;
}

void World::construct(Entity& e) {
    Entity* b = get(e.target);
    if (!b || !isBuilding(b->type)) { idle(e); return; }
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
    if (b->built() && b->hp >= def(b->type).hp) {
        // Move on by oneself: the next site, or the work this building was put up for.
        const Type done = b->type;
        const Vec2 at = b->pos;
        const Type habit = e.lastWork;
        idle(e);
        for (uint16_t slot : actors_)
            if (Entity& s = ents_[slot]; s.owner == e.owner && isBuilding(s.type) && !s.built() && distance(s.pos, at) < 12) { assign(e, s); return; }
        Entity* next = nullptr;
        if (done == Type::DryingRack) {
            next = nearestResource(e, Type::BerryBush, at, 9);
            if (Entity* fish = nearestResource(e, Type::Shoal, at, 9); fish && (!next || distance(fish->pos, at) < distance(next->pos, at))) next = fish;
        } else if (done == Type::Stockpile) {
            next = nearestResource(e, Type::Tree, at, 9);
            if (Entity* flint = nearestResource(e, Type::Flint, at, 6)) next = flint;
        } else if (habit != Type::None) {
            next = nearestResource(e, habit, e.home, 16);
        }
        if (next) assign(e, *next);
        return;
    }
    if (!approach(e, *b, kBuildReach)) { e.work = Work::None; return; }
    e.work = Work::Swing;
    if (++e.workTick >= 24) e.workTick = 0;
    if (e.workTick == 13)
        emit({.kind = Event::Strike, .player = e.owner, .at = e.pos + e.facing * 0.5_fx, .who = e.id, .target = b->id, .type = b->type});
    const int full = def(b->type).hp, make = def(b->type).makeTicks;
    if (!b->built()) {
        const int base = full / 10;
        const int before = (full - base) * b->progress / make;
        b->progress = std::min(make, b->progress + 1);
        b->hp = std::min(full, b->hp + (full - base) * b->progress / make - before);
        if (b->built()) emit({.kind = Event::Built, .player = e.owner, .at = b->pos, .who = b->id, .type = b->type});
    } else if (now_ % 3 == 0) {
        b->hp = std::min(full, b->hp + 1);
    }
}

// Every tribe hides enough for one evening and a night's fire. The rest is there for the taking.
int World::open(uint8_t owner, Res r) const {
    const Player& pl = player(owner);
    return std::max(0, r == Res::Food ? pl.food + pl.raw - mealFor(owner) : r == Res::Wood ? pl.wood - 40 : pl.stone);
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

void World::put(uint8_t owner, Res r, int n) {
    Player& pl = players_[owner];
    if (r == Res::Food) {
        const int paid = std::min(n, pl.owed);
        pl.owed -= paid;
        if (!pl.owed) pl.hungry = 0;
        n -= paid;
    }
    stockOf(pl, r) += n;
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
    int& have = stockOf(players_[store.owner], e.cargoRes);
    const int n = accepts(store.type, e.cargoRes) ? std::min({6, open(store.owner, e.cargoRes) + (e.cargoRes == Res::Food ? store.amount : 0), kLoot - e.cargo}) : 0;
    if (!n) { away(); return; }
    if (!e.cargo) emit({.kind = Event::Robbed, .player = store.owner, .at = store.pos, .who = e.id, .target = store.id, .type = signOf(e.cargoRes)});
    // First the winter store, then the meat still waiting for the fire, then what is in daily use.
    const int smoked = e.cargoRes == Res::Food ? std::min(n, store.amount) : 0;
    const int uncooked = e.cargoRes == Res::Food ? std::min(n - smoked, players_[store.owner].raw) : 0;
    store.amount -= smoked;
    players_[store.owner].raw -= uncooked;
    have -= n - smoked - uncooked;
    e.cargo += n;
}

void World::fight(Entity& e) {
    Entity* t = get(e.target);
    if (e.aggressive && e.type == Type::Hunter && e.hp * 5 < def(e.type).hp * 2) {  // a raider this badly hurt runs for home, loot or no loot
        for (uint16_t slot : actors_)
            if (const Entity& b = ents_[slot]; b.owner == e.owner && b.type == Type::Hearth && distance(b.pos, e.pos) > 20) {
                const Vec2 at = b.pos + Vec2{0, 3};
                if (e.hasLoot()) { idle(e); e.lastWork = Type::None; e.task = Task::Return; }
                else { idle(e); e.lastWork = Type::None; e.pushed = true; e.task = Task::Move; walkTo(e, at); }
                return;
            }
    }
    if (t && t->type == Type::Carcass && (e.type == Type::Gatherer || e.lastWork == Type::Carcass)) {
        e.work = Work::None;
        e.lastWork = Type::Carcass;
        e.home = t->pos;
        e.task = Task::Gather;
        return;
    }
    if (!t || t->type == Type::Carcass || t->downed()) {
        const bool march = e.aggressive;
        const Type habit = e.lastWork;
        const Vec2 to = e.home;
        idle(e);
        if (march) { e.task = Task::Move; e.aggressive = true; walkTo(e, to); }
        else if (habit != Type::None) e.task = Task::Gather;
        return;
    }
    // A chase has to end somewhere, unless it was ordered as a march.
    if (!e.aggressive && isMobile(t->type) && distance(t->pos, e.home) > 17) {
        const Type habit = e.lastWork;
        const Vec2 post = e.home;
        idle(e);
        e.lastWork = habit;
        if (habit != Type::None) e.task = Task::Gather;
        else { e.task = Task::Move; walkTo(e, post); }
        return;
    }
    // On a march the stores are for plundering. Only a direct order tears them down.
    if (e.aggressive && e.type == Type::Hunter && isBuilding(t->type) && (e.hasLoot() || prize(e, *t))) { plunder(e, *t); return; }
    const Def& d = def(e.type);
    const Player& pl = player(e.owner);
    const bool atlatl = e.type == Type::Hunter && pl.has(Tech::Atlatl);
    if (e.work != Work::Throw) {
        if (!approach(e, *t, d.range + (atlatl ? 2 : 0)) || e.cooldown > 0) return;
        e.work = Work::Throw;
        e.workTick = 0;
    }
    turnTo(e, t->pos);
    ++e.workTick;
    if (e.workTick == 9) {
        int dmg = d.damage + (atlatl ? 3 : 0);
        if (isBuilding(t->type)) dmg = std::max(1, dmg / 3);
        if (pl.owed) dmg = std::max(1, dmg * 3 / 4);
        const uint32_t flight = 3 + static_cast<uint32_t>((distance(e.pos, t->pos) * 2).floor());
        shots_.push_back({e.id, t->id, e.pos, t->pos, now_, now_ + flight, dmg});
        emit({.kind = Event::Launch, .player = e.owner, .at = e.pos, .who = e.id, .target = t->id});
        e.cooldown = d.reload;
    }
    if (e.workTick >= 18) { e.work = Work::None; e.workTick = 0; }
}

void World::hurt(Entity& v, Id by, int damage) {
    if (v.downed()) return;
    if (v.type == Type::Bear && winter() && v.task == Task::Idle) damage *= 3;  // speared in its sleep
    if (v.type == Type::Hunter && damage > 2 && players_[v.owner].has(Tech::Shields)) damage = damage * 3 / 4;
    v.hp -= damage;
    const Entity* a = get(by);
    if (a) emit({.kind = Event::Hit, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type, .value = damage});
    if (v.owner && a && a->owner != v.owner)
        emit({.kind = Event::UnderAttack, .player = v.owner, .at = v.pos, .target = v.id});
    if (v.hp <= 0 && isHuman(v.type)) {  // not dead yet
        idle(v);
        v.hp = 0;
        v.task = Task::Down;
        v.downedAt = now_;
        v.tended = 0;
        if (v.falls < 100) ++v.falls;
        if (v.hasLoot() && a && a->owner && a->owner != v.owner) {  // the thief is caught: everything goes back
            put(a->owner, v.cargoRes, v.cargo);
            players_[a->owner].parts.add(v.parts);
            emit({.kind = Event::Recovered, .player = a->owner, .at = v.pos, .who = by, .target = v.id, .type = signOf(v.cargoRes), .value = v.cargo});
        }
        v.cargo = 0;
        v.parts = {};
        const bool starved = !a && v.warmth > 0 && !v.sick && players_[v.owner].hungry >= 2;
        emit({.kind = Event::Downed, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type, .value = starved});
        return;
    }
    if (v.hp <= 0) {
        emit({.kind = Event::Death, .player = v.owner, .at = v.pos, .who = by, .target = v.id, .type = v.type});
        if (v.built() && a && a->owner && a->owner != v.owner)  // a store in ruins hides nothing: everybody near fills their arms at once
            for (uint16_t slot : actors_) {
                Entity& h = ents_[slot];
                if (h.owner != a->owner || h.type != Type::Hunter || h.downed() || gap(h.pos, v) > 7) continue;
                const Res order[3] = {Res::Food, Res::Stone, Res::Wood};
                for (Res r : order) {
                    int& have = stockOf(players_[v.owner], r);
                    if (!accepts(v.type, r) || have < 10) continue;
                    idle(h);
                    h.lastWork = Type::None;
                    h.cargo = std::min(have, kLoot);
                    h.cargoRes = r;
                    h.cargoFrom = Type::Hearth;
                    h.task = Task::Return;
                    have -= h.cargo;
                    break;
                }
            }
        if (v.type == Type::Cave) { v.owner = 0; v.hp = def(v.type).hp; return; }  // rock does not fall; its people are driven out
        if (!isAnimal(v.type)) { remove(v); return; }
        v.was = v.type;
        v.amount = def(v.type).amount * (winter() && v.type != Type::Bear ? 2 : 3) / 3;  // winter game is lean; a sleeping bear is not
        v.parts = def(v.type).parts;
        v.hp = 0;
        idle(v);
        v.type = Type::Carcass;
        v.born = now_;
        return;
    }
    if (!a) return;
    if (isHuman(v.type)) {
        if (rng_.range(0, 99) < damage) sicken(v);  // deep wounds turn bad
        const bool raider = a->type == Type::Hunter && a->owner != v.owner && a->aggressive;
        if (child(v) || (raider && v.type == Type::Gatherer && v.task != Task::Attack)) {  // no match for spears: run for the fire
            if (const Entity* home = nearestShelter(v, true)) {
                idle(v);
                v.task = Task::Move;
                walkTo(v, home->pos + normalize(v.pos - home->pos) * 2);
            }
            return;
        }
        if (a->owner != v.owner) {  // the band stands together
            for (uint16_t slot : actors_) {
                Entity& f = ents_[slot];
                if (f.id == v.id || f.owner != v.owner || !isHuman(f.type) || f.downed() || child(f) || f.sick || (raider && f.type == Type::Gatherer)) continue;
                const bool busy = f.task == Task::Attack || f.task == Task::Move || f.task == Task::Tend || f.task == Task::Rest || f.hasLoot();
                if (busy || distance(f.pos, v.pos) > (f.type == Type::Hunter ? 13 : 7)) continue;
                f.home = f.lastWork == Type::None ? f.pos : f.home;
                f.work = Work::None;
                f.path.clear();
                f.step = 0;
                f.target = by;
                f.task = Task::Attack;
            }
        }
        if (v.task == Task::Tend || v.task == Task::Learn) return;
        if (const Entity* store = get(v.target); v.task == Task::Attack && isHuman(a->type) && store && isBuilding(store->type)) {
            v.work = Work::None;            // caught at it: run with what there is, or turn and fight
            v.path.clear();
            v.step = 0;
            if (v.hasLoot()) v.task = Task::Return, v.lastWork = Type::None, v.aggressive = false;
            else v.target = by;
            return;
        }
        const bool free = v.task == Task::Idle || ((v.type == Type::Gatherer || v.lastWork == Type::Tree) && v.task != Task::Move && v.task != Task::Attack);
        if (free) {
            if (v.lastWork == Type::None) v.home = v.pos;
            v.work = Work::None;
            v.path.clear();
            v.step = 0;
            v.target = by;
            v.task = Task::Attack;
        }
        return;
    }
    if (!isAnimal(v.type)) return;
    const Vec2 from = a->pos;
    // Cornered by several, a beast does not stay with the first one.
    if (v.task == Task::Attack && v.type != Type::Deer && v.target != by && distance(from, v.pos) < 6 && rng_.range(0, 99) < 35) {
        v.target = by;
        v.path.clear();
        v.step = 0;
    }
    for (uint16_t slot : actors_) {  // the herd reacts as one
        Entity& h = ents_[slot];
        if (h.type != v.type || distance(h.pos, v.pos) > 5) continue;
        h.work = Work::None;
        if (h.type == Type::Deer) {
            h.task = Task::Flee;
            const Vec2 run = h.pos + normalize(h.pos - from) * rng_.between(4, 7);
            walkTo(h, run);
        } else if (h.task != Task::Attack) {
            h.task = Task::Attack;
            h.target = by;
            h.path.clear();
            h.step = 0;
        }
    }
}

// --- Animals --------------------------------------------------------------------------------

void World::tickAnimal(Entity& e) {
    if (e.cooldown > 0) --e.cooldown;
    const uint32_t beat = now_ + (e.id.v & 0xFFFF);
    if (e.type == Type::Deer && e.task != Task::Flee && beat % 8 == 0) {
        for (uint16_t slot : actors_)
            if (const Entity& h = ents_[slot]; isHuman(h.type) && distance(h.pos, e.pos) < 2.2_fx) {
                e.task = Task::Flee;
                e.work = Work::None;
                walkTo(e, e.pos + normalize(e.pos - h.pos) * rng_.between(3, 5));
                break;
            }
    }
    const bool beast = e.type == Type::Wolf || e.type == Type::Lion || e.type == Type::Bear;
    const bool asleep = e.type == Type::Bear && winter() && e.task == Task::Idle;
    if (asleep) { e.work = Work::None; return; }
    if (beast && e.task == Task::Idle && e.cooldown == 0 && beat % 12 == 0) {
        Fixed best = e.type == Type::Bear || !night() ? 4 : 8;
        for (uint16_t slot : actors_)
            if (const Entity& h = ents_[slot]; isHuman(h.type) && !h.downed() && distance(h.pos, e.pos) < best && !firelit(h.pos)) {
                best = distance(h.pos, e.pos);
                e.task = Task::Attack;
                e.target = h.id;
                e.work = Work::None;
            }
    }
    switch (e.task) {
        case Task::Attack: {
            Entity* t = get(e.target);
            const bool leave = !t || t->type == Type::Carcass || t->downed() || distance(e.pos, e.home) > 17 || e.stuck > 60 ||
                               (beast && beat % 10 == 0 && firelit(e.pos));
            if (leave) {
                // Having brought somebody down, a predator is content to slink away for a while.
                if (beast && t && t->downed()) e.cooldown = 50 * kTicksPerSecond;
                idle(e);
                e.task = Task::Flee;
                walkTo(e, e.home);
                break;
            }
            if (e.work == Work::Throw) {  // a lunge or a toss of the tusks
                if (++e.workTick == 8 && gap(e.pos, *t) < def(e.type).range + 0.6_fx) {
                    hurt(*t, e.id, def(e.type).damage);
                }
                if (e.workTick >= 16) { e.work = Work::None; e.workTick = 0; }
                break;
            }
            const Fixed body = isAnimal(e.type) ? def(e.type).radius * 0.5_fx : 0_fx;
            if (approach(e, *t, def(e.type).range + body) && e.cooldown == 0) {
                e.work = Work::Throw;
                e.workTick = 0;
                e.cooldown = def(e.type).reload;
            }
            break;
        }
        case Task::Move:
        case Task::Flee:
            if (follow(e) || e.stuck > 20) idle(e);
            break;
        default:
            e.work = Work::Eat;
            if (rng_.range(0, 150) == 0) {
                const Vec2 to = e.home + Vec2{rng_.between(-4, 4), rng_.between(-4, 4)};
                if (walkable(tileOf(to)) && !map_.water(tileOf(to)) && connected(e.pos, center(tileOf(to)), 0, 0)) {
                    e.work = Work::None;
                    e.task = Task::Move;
                    walkTo(e, to);
                }
            }
            break;
    }
}

// --- Buildings and resources ----------------------------------------------------------------

void World::tickBuilding(Entity& b) {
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
    const Id who = spawn(done.unit, owner, door);  // `b` may dangle from here on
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
    if (e.felled() && now_ == e.fellAt + kFallTicks)
        emit({.kind = Event::TreeLands, .at = e.workPos(), .target = e.id});
    if (e.amount <= 0 && e.type != Type::BerryBush) { remove(e); return; }
    const uint32_t beat = now_ + (e.id.v & 0xFFFF);
    if (e.type == Type::BerryBush && beat % 200 == 0 && !winter()) e.amount = std::min(e.amount + 1, def(e.type).amount);
    if (e.type == Type::Shoal && beat % 100 == 0) e.amount = std::min(e.amount + 1, def(e.type).amount);
    if (e.type == Type::Carcass && beat % 120 == 0 && !winter()) --e.amount;  // meat does not keep, except in the frost
}

}  // namespace sim
