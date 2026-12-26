// Laying out a fresh valley.
#include <algorithm>
#include "sim/setup.h"

namespace sim {

void World::settleValley() {
    const Setup s{*this};
    const int far = north(), trees = country().trees;
    const bool open = far >= kOpen, coast = far == kFarthest;
    players_[2].alive = !open;                                      // nobody else has gone as far as that
    for (uint8_t p = 1; p < kPlayers; ++p) {
        if (!players_[p].alive) continue;
        const Vec2 c = center(map_.start[p]);
        players_[p].parts = {.hide = 10, .bone = 6};
        const Id fire = spawn(Type::Hearth, p, c);
        get(fire)->progress = def(Type::Hearth).makeTicks;
        get(fire)->fuel = fuelRoom(Type::Hearth);
        const Vec2 six[] = {c + Vec2{-2, 2}, c + Vec2{-1, 3}, c + Vec2{0, 3}, c + Vec2{1, 3}, c + Vec2{2, 2}, c + Vec2{3, 0}};
        family(p, six, 1);
        s.cluster(Type::BerryBush, s.around(c, 7), 6 - far);
        s.cluster(Type::Flint, s.around(c, 10), 4);
        s.cluster(Type::Tree, s.around(c, 8), 9 * trees / 100);
        s.cluster(Type::Tree, s.around(c, 10), 12 * trees / 100);
        if (!far) s.cluster(Type::Hazel, s.around(c, 12), 4);
        s.herd(Type::Deer, s.around(c, 13), 5);
        s.banks(c, 24, 10);
        if (far && p == 2) natives(*get(fire));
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
    for (uint8_t p = 1; p < kPlayers && !open; ++p) {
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
    s.herd(Type::Mammoth, taken[0], coast ? 1 : 3);
    s.herd(Type::Wolf, taken[1], 3);
    for (int i = 0, tries = 0; i < 18 && tries < 400; ++tries) {
        const Vec2 at{Fixed(rng_.range(14, Map::N - 15)), Fixed(rng_.range(14, Map::N - 15))};
        const bool nearCamp = distance(at, center(map_.start[1])) < 22 || distance(at, center(map_.start[2])) < 22;
        const bool crowded = std::any_of(taken.begin(), taken.end(), [&](Vec2 t) { return distance(t, at) < 13; });
        if (nearCamp || crowded || !s.free(tileOf(at))) continue;
        taken.push_back(at);
        switch (i % 8) {
            case 0: if (open) s.herd(Type::Deer, at, 7); else s.cluster(Type::BerryBush, at, 5 - far); break;
            case 1: s.cluster(Type::Flint, at, 4); break;
            case 2: s.herd(Type::Deer, at, 6); break;
            case 3: s.herd(Type::Wolf, at, 3); break;
            case 4: s.cluster(Type::Flint, at, 5); break;
            case 5: s.herd(Type::Deer, at, 5); break;
            case 6: if (!far) s.cluster(Type::Hazel, at, 5); else if (coast) s.cluster(Type::BerryBush, at, 2); else s.herd(Type::Deer, at, 5 + far); break;
            default: if (!coast) s.herd(Type::Mammoth, at, 2 + far / 2); break;
        }
        ++i;
    }
    std::vector<Tile> ends{{map_.start[2].x, map_.start[2].y + 3}};
    for (const Entity& e : ents_) if (e.type == Type::Cave) ends.push_back({e.pos.x.floor() + 2, e.pos.y.floor() + 2});
    blazeTrails(ends);
    freeBeasts();
    layBoulders(14);
    raiseLandmark();
    if (coast) {
        for (int i = 0; i < 14; ++i) driftwood();
        rollCall();
        fillGrid();                                                 // seals look whether anybody is about
        for (int i = 0; i < kSeals; ++i) comeAshore(0);
    }
}

}  // namespace sim
