// The finishing touches that every land needs.
#include <algorithm>
#include "sim/setup.h"

namespace sim {

void World::populate() { map_.kind == Land::Crossing ? settleCrossing() : settleValley(); }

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

// Trees may have grown shut around a beast. Let it out, or nobody will ever meet it.
void World::freeBeasts() {
    const Setup s{*this};
    updateRegions();
    const Vec2 camp = center(map_.start[1]) + Vec2{0, 3};
    for (Entity& e : ents_) if (e.type == Type::Cave && !reachable(camp, e, Gait::First)) remove(e);  // a cave nobody can walk to is only a taunt
    updateRegions();
    for (Entity& e : ents_) {
        if (!isAnimal(e.type) || reachable(camp, e, Gait::First)) continue;
        for (int r = 1; r < 30 && !reachable(camp, e, Gait::First); ++r)
            for (int y = -r; y <= r && !reachable(camp, e, Gait::First); ++y)
                for (int x = -r; x <= r; ++x) {
                    const Tile t{e.home.x.floor() + x, e.home.y.floor() + y};
                    if (std::max(std::abs(x), std::abs(y)) != r || !Map::inside(t) || !s.free(t)) continue;
                    const Vec2 was = e.pos;
                    e.pos = center(t);
                    if (reachable(camp, e, Gait::First)) break;
                    e.pos = was;
                }
        e.prev = e.home = e.pos;
    }
}

// Boulders on the brink: high ground one can walk up to, with a drop before it.
void World::layBoulders(int count) {
    const Vec2 camp = center(map_.start[1]) + Vec2{0, 3};
    updateRegions();
    std::vector<Vec2> cliffs, brinks;    // those that drop towards the eye come first: there one sees what happens
    for (int y = 5; y < Map::N - 5; ++y)
        for (int x = 5; x < Map::N - 5; ++x) {
            const Vec2 p = center({x, y});
            if (!walkable({x, y}) || map_.height(p) < 2.2_fx || !connected(camp, p, 0, 0, Gait::First)) continue;
            Fixed front = 0, back = 0;
            for (const Vec2 d : kCompass) (d.x + d.y > 0.5_fx ? front : back) = max(d.x + d.y > 0.5_fx ? front : back, dropFrom(p, d));
            if (front > 1.8_fx && front > back) cliffs.push_back(p);
            else if (max(front, back) > 1.5_fx) brinks.push_back(p);
        }
    std::vector<Vec2> laid;
    for (int tries = 0; tries < 400 && static_cast<int>(laid.size()) < count; ++tries) {
        const std::vector<Vec2>& from = tries < 200 ? cliffs : brinks;
        if (from.empty()) continue;
        const Vec2 p = from[static_cast<size_t>(rng_.range(0, static_cast<int>(from.size()) - 1))];
        if (std::any_of(laid.begin(), laid.end(), [&](Vec2 o) { return distance(o, p) < 5; })) continue;
        laid.push_back(p);
        spawnBoulder(p, rng_.next());
    }
}

}  // namespace sim
