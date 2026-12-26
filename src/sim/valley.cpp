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
        if (!far && !gentle_) {                                    // they have come with what they could carry: for an evening and a bit
            players_[p].food = 30, players_[p].berries = 10, players_[p].roots = 10, players_[p].nuts = 20, players_[p].dried = 30;
            players_[p].wood = 115, players_[p].stone = 40;
        }
        const Id fire = spawn(Type::Hearth, p, c);
        get(fire)->progress = def(Type::Hearth).makeTicks;
        get(fire)->fuel = fuelRoom(Type::Hearth);
        const Vec2 six[] = {c + Vec2{-2, 2}, c + Vec2{-1, 3}, c + Vec2{0, 3}, c + Vec2{1, 3}, c + Vec2{2, 2}, c + Vec2{3, 0}};
        family(p, six, 1);
        s.cluster(Type::BerryBush, s.around(c, 9), std::min(3, 6 - far));
        s.cluster(Type::Flint, s.around(c, 10), 2);
        s.cluster(Type::Tree, s.around(c, 9), (gentle_ ? 12 : 5) * trees / 100);
        s.cluster(Type::Tree, s.around(c, 15), 6 * trees / 100);
        s.grove(s.around(c, 16), 40 * trees / 100);   // a grove for the winter: five people with an axe and baskets must be able to feed the fire from it
        if (!far) s.cluster(Type::Hazel, s.around(c, 14), 2);
        s.herd(Type::Deer, s.around(c, 18), 3);
        s.banks(c, 24, 6);
        if (far && p == 2) natives(*get(fire));
    }
    // Fish gather where the shallows drop off, within a wading spear-fisher's reach.
    const auto deepens = [&](Tile t) {
        return map_.passableGround({t.x + 1, t.y}) || map_.passableGround({t.x - 1, t.y}) || map_.passableGround({t.x, t.y + 1}) || map_.passableGround({t.x, t.y - 1});
    };
    for (int y = 6; y < Map::N - 6; ++y)
        for (int x = 6; x < Map::N - 6; ++x) {
            const Tile t{x, y};
            if (map_.height(t) >= kWadeDepth || rng_.range(0, 13)) continue;
            if (deepens(t)) spawn(Type::Shoal, 0, center(t));
        }
    // Two of them no further from either camp than one hears a call, on its own side of the lake.
    for (uint8_t p = 1; p < kPlayers && !far; ++p) {
        const Vec2 home = center(map_.start[p]);
        std::vector<Vec2> shoals, spots;
        for (const Entity& e : ents_) if (e.type == Type::Shoal && distance(e.pos, home) < 20) shoals.push_back(e.pos);
        for (int y = -20; y <= 20; ++y)
            for (int x = -20; x <= 20; ++x)
                if (const Tile t{map_.start[p].x + x, map_.start[p].y + y}; Map::inside(t) && map_.height(t) < kWadeDepth && deepens(t)) spots.push_back(center(t));
        std::stable_sort(spots.begin(), spots.end(), [&](Vec2 a, Vec2 b) { return distance(a, home) < distance(b, home); });
        for (const Vec2 at : spots) {
            if (shoals.size() >= 2) break;
            if (std::any_of(shoals.begin(), shoals.end(), [&](Vec2 o) { return distance(o, at) < 5; })) continue;
            spawn(Type::Shoal, 0, at), shoals.push_back(at);
        }
    }
    for (int y = 5; y < Map::N - 5; ++y)
        for (int x = 5; x < Map::N - 5; ++x)
            if (const Tile t{x, y}; s.free(t) && std::none_of(map_.caves.begin(), map_.caves.end(), [&](Tile c) { return distance(center(c), center(t)) < 4; }) && rng_.range(0, 480) < map_.forest[static_cast<size_t>(Map::idx(t))])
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
        s.cluster(Type::Flint, at + Vec2{4, -4}, 1);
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
            case 0: if (open) s.herd(Type::Deer, at, 7); else s.cluster(Type::BerryBush, at, std::min(3, 5 - far)); break;
            case 1: s.cluster(Type::Flint, at, 2); break;
            case 2: s.herd(Type::Deer, at, far ? 6 : 4); break;
            case 3: s.herd(Type::Wolf, at, 3); break;
            case 4: s.cluster(Type::Flint, at, 2); break;
            case 5: s.herd(Type::Deer, at, far ? 5 : 4); break;
            case 6: if (!far) s.cluster(Type::Hazel, at, 3); else if (coast) s.cluster(Type::BerryBush, at, 2); else s.herd(Type::Deer, at, 5 + far); break;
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
