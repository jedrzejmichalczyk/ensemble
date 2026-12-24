// Getting about: what connects, path-finding, following a path, and keeping out of each other's way.
#include <algorithm>
#include "sim/helpers.h"

namespace sim {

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
            const uint32_t c = cost_[cur] + (d < 4 ? 10u : 14u) + toll(cur, ni);
            if (mark_[ni] == stamp_ && cost_[ni] <= c) continue;
            mark_[ni] = stamp_;
            cost_[ni] = c;
            from_[ni] = cur;
            open.push_back({c + remaining(n), ni});
            std::push_heap(open.begin(), open.end(), later);
        }
    }
    std::vector<Vec2> tiles;
    std::vector<uint32_t> spent;
    for (uint32_t i = best; i != s; i = from_[i])
        tiles.push_back(center({static_cast<int>(i) % Map::N, static_cast<int>(i) / Map::N})), spent.push_back(cost_[i]);
    std::reverse(tiles.begin(), tiles.end());
    std::reverse(spent.begin(), spent.end());
    // Pull the string tight: people do not walk along grid lines. But a detour that saves a climb stays one.
    uint32_t used = 0;
    Vec2 at = from;
    for (size_t i = 0; i < tiles.size();) {
        size_t j = i;
        while (j + 1 < tiles.size() && j - i < 24 && clearLine(at, tiles[j + 1]) && tollOf(at, tiles[j + 1]) <= spent[j + 1] - used + 3) ++j;
        out.push_back(at = tiles[j]);
        used = spent[j];
        i = j + 1;
    }
    return bestLeft == 0 && !cutOff;
}

void World::walkTo(Entity& e, Vec2 goal) {
    e.goal = goal;
    e.step = 0;
    e.stuck = 0;
    e.best = 1000;
    if (clearLine(e.pos, goal) && tollOf(e.pos, goal) <= static_cast<uint32_t>((distance(e.pos, goal) * 12).floor()) + 4) { e.path.assign(1, goal); return; }
    if (findPath(e.pos, goal, 0.75_fx, 0, e.path) && walkable(tileOf(goal))) e.path.push_back(goal);
}

bool World::follow(Entity& e) {
    if (e.step >= e.path.size()) return true;
    Fixed pace = def(e.type).speed / kTicksPerSecond;
    if (map_.water(tileOf(e.pos))) pace = pace * 0.6_fx;
    if (e.owner) {
        const Player& pl = player(e.owner);
        if (pl.marching) {                                          // together, at the pace of the slowest; children are carried
            pace = def(Type::Gatherer).speed / kTicksPerSecond / (Fixed(1) + laden(e.owner) * 0.45_fx) * 0.87_fx * (Fixed(1) - storm(e.pos) * 0.5_fx);
            if (e.tired > 700) pace = pace * (e.tired >= kSpent * 95 / 100 ? 0.55_fx : 0.8_fx);
        }
        if (player(e.owner).has(Tech::Boots)) pace = pace * 1.1_fx;
        if (player(e.owner).owed) pace = pace * 0.8_fx;
        if (e.sick || e.hp * 3 < def(e.type).hp) pace = pace * 0.65_fx;
        else if (e.warmth < 200) pace = pace * 0.8_fx;
        if (e.task == Task::Bury) if (const Entity* g = find(e.target); g && g->rite == Rite::Carried) pace = pace * 0.7_fx;
        if (e.hasLoot()) pace = pace * 0.85_fx;  // a thief can be caught
        if (child(e) && !pl.marching) pace = pace * 0.85_fx;
    }
    if (isAnimal(e.type)) {
        if (e.task == Task::Move) pace = pace * 0.35_fx;
        else if (e.rushing > now_) pace = pace * 1.4_fx;
        else if (e.type != Type::Deer && e.hp * 3 < def(e.type).hp) pace = pace * 0.7_fx;   // it limps
    }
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
        const Vec2 dir = normalize(to - e.pos), next = e.pos + dir * (pace * going(e, dir));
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
        halt(e);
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

namespace {
Tile cellOf(Vec2 p) { return {std::clamp(p.x.floor() / 2, 0, Map::N / 2 - 1), std::clamp(p.y.floor() / 2, 0, Map::N / 2 - 1)}; }
}  // namespace

void World::fillGrid() {
    head_.assign(static_cast<size_t>(kCells) * kCells, 0);
    next_.assign(ents_.size(), 0);
    for (uint16_t i : actors_) {
        if (!isMobile(ents_[i].type) || ents_[i].within) continue;
        const Tile c = cellOf(ents_[i].pos);
        uint16_t& h = head_[static_cast<size_t>(c.y * kCells + c.x)];
        next_[i] = h;
        h = i;
    }
}

void World::separate() {
    fillGrid();
    constexpr int cells = kCells;
    auto nudge = [&](Entity& e, Vec2 by) {
        const Vec2 p = e.pos + by;
        const Tile a = tileOf(e.pos), b = tileOf(p);
        // Nobody is squeezed through the gap where two trees touch: there may be no way back.
        if (walkable(b) && (a.x == b.x || a.y == b.y || (walkable({a.x, b.y}) && walkable({b.x, a.y})))) e.pos = p;
    };
    for (uint16_t i : actors_) {
        Entity& a = ents_[i];
        if (!isMobile(a.type) || a.within) continue;
        if (const Entity* wall = occupantOf(tileOf(a.pos)); wall && isBuilding(wall->type))
            a.pos += normalize(a.pos - wall->pos) * 0.12_fx;  // step out from under a new building
        const Tile c = cellOf(a.pos);
        for (int y = std::max(0, c.y - 1); y <= std::min(cells - 1, c.y + 1); ++y)
            for (int x = std::max(0, c.x - 1); x <= std::min(cells - 1, c.x + 1); ++x)
                for (uint16_t j = head_[static_cast<size_t>(y * cells + x)]; j; j = next_[j]) {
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
                    if (a.stuck > 6 && b.stuck > 6 && a.step < a.path.size() && b.step < b.path.size() && dot(a.facing, b.facing) < -0.5_fx) {
                        const Vec2 aside = Vec2{-dir.y, dir.x} * 0.05_fx;       // head on: each passes on the same hand
                        nudge(a, aside);
                        nudge(b, aside * -1);
                    }
                    if (wa <= wb) nudge(a, dir * -push);
                    if (wb <= wa) nudge(b, dir * push);
                }
    }
}

}  // namespace sim
