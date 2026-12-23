// Laying out a fresh valley.
#include <algorithm>
#include <cstdlib>
#include "sim/helpers.h"

namespace sim {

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
    // Boulders on the brink: high ground one can walk up to, with a drop before it.
    updateRegions();
    std::vector<Vec2> cliffs, brinks;    // those that drop towards the eye come first: there one sees what happens
    for (int y = 5; y < Map::N - 5; ++y)
        for (int x = 5; x < Map::N - 5; ++x) {
            const Vec2 p = center({x, y});
            if (!walkable({x, y}) || map_.height(p) < 2.2_fx || !connected(camp, p, 0, 0)) continue;
            Fixed front = 0, back = 0;
            for (const Vec2 d : kCompass) (d.x + d.y > 0.5_fx ? front : back) = max(d.x + d.y > 0.5_fx ? front : back, dropFrom(p, d));
            if (front > 1.8_fx && front > back) cliffs.push_back(p);
            else if (max(front, back) > 1.5_fx) brinks.push_back(p);
        }
    std::vector<Vec2> laid;
    for (int tries = 0; tries < 400 && laid.size() < 14; ++tries) {
        const std::vector<Vec2>& from = tries < 200 ? cliffs : brinks;
        if (from.empty()) continue;
        const Vec2 p = from[static_cast<size_t>(rng_.range(0, static_cast<int>(from.size()) - 1))];
        if (std::any_of(laid.begin(), laid.end(), [&](Vec2 o) { return distance(o, p) < 5; })) continue;
        laid.push_back(p);
        spawnBoulder(p, rng_.next());
    }
}

}  // namespace sim
