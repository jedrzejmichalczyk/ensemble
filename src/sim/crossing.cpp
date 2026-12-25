// Filling the two lands and the mountains between them.
#include <algorithm>
#include "sim/setup.h"

namespace sim {

void World::settleCrossing() {
    const Setup s{*this};
    now_ = kDayTicks;                                               // the second day: winter is two days off
    // Above the snow line it is always winter.
    for (int i = 0; i < Map::N * Map::N; ++i) {
        const Fixed over = map_.height(Tile{i % Map::N, i / Map::N}) - kSnowLine;
        if (over > 0) ground_.snow[static_cast<size_t>(i)] = static_cast<uint16_t>((clamp(Fixed(350) + over * 190, 0, 900)).floor());
    }

    const Vec2 home = center(map_.start[1]), good = center(map_.start[2]);
    Player& pl = players_[1];
    pl.food = 60;
    pl.berries = pl.roots = 20;
    pl.nuts = 10;
    pl.dried = 40;
    pl.wood = 110;
    pl.stone = 40;
    pl.parts = {.hide = 16, .bone = 6};
    players_[2].alive = false;                                      // nobody lives beyond the mountains yet
    const Id fire = spawn(Type::Hearth, 1, home);
    get(fire)->progress = def(Type::Hearth).makeTicks;
    get(fire)->fuel = fuelRoom(Type::Hearth);
    const Vec2 six[] = {home + Vec2{-2, 2}, home + Vec2{-1, 3}, home + Vec2{0, 3}, home + Vec2{1, 3}, home + Vec2{3, 0}, home + Vec2{3, 1}};
    family(1, six, 2);
    Entity& kid = *get(person(Type::Gatherer, 1, home + Vec2{-2, 3}));
    kid.grownAt = now_ + kChildTicks;
    if (const int mother = motherToBe(1); mother >= 0) bear(kid, mother);
    for (Life& l : pl.lives) l.story.clear();                       // that was long ago

    // The old land is nearly empty: a few berries, a few thin deer, wood enough.
    s.cluster(Type::BerryBush, s.around(home, 8), 2);
    for (Entity& e : ents_) if (e.type == Type::BerryBush) e.amount = 70;
    s.cluster(Type::Flint, s.around(home, 11), 3);
    s.cluster(Type::Tree, s.around(home, 9), 8);
    s.cluster(Type::Tree, s.around(home, 12), 8);
    s.herd(Type::Deer, s.around(home, 15), 2);
    s.banks(home, 26, 4);
    // The good land has everything.
    for (int i = 0; i < 3; ++i) s.cluster(Type::BerryBush, s.around(good, 7 + i * 3), 6);
    s.cluster(Type::Flint, s.around(good, 11), 5);
    s.cluster(Type::Tree, s.around(good, 10), 12);
    for (int i = 0; i < 3; ++i) s.herd(Type::Deer, s.around(good, 11 + i * 4), 6);
    s.herd(Type::Mammoth, s.around(good, 20), 3);
    s.cluster(Type::Hazel, s.around(good, 12), 5);
    s.banks(good, 26, 14);

    for (int y = 6; y < Map::N - 6; ++y)
        for (int x = 6; x < Map::N - 6; ++x) {
            const Tile t{x, y};
            if (map_.height(t) >= kWadeDepth || rng_.range(0, 13)) continue;
            if (map_.passableGround({x + 1, y}) || map_.passableGround({x - 1, y}) || map_.passableGround({x, y + 1}) || map_.passableGround({x, y - 1}))
                if (x > y || !rng_.range(0, 2)) spawn(Type::Shoal, 0, center(t));       // the old pond is nearly fished out
        }
    // No wood grows shut over either way: whoever has chosen one can count on it.
    std::vector<bool> lane(static_cast<size_t>(Map::N * Map::N));
    for (const auto& way : map_.ways) {
        std::vector<Vec2> bends{home};
        for (const Tile t : way) bends.push_back(center(t));
        bends.push_back(good);
        for (size_t i = 0; i + 1 < bends.size(); ++i)
            for (int k = 0; k < 24; ++k) {
                const Tile c = tileOf(bends[i] + (bends[i + 1] - bends[i]) * Fixed::ratio(k, 24));
                for (int y = -2; y <= 2; ++y)
                    for (int x = -2; x <= 2; ++x)
                        if (const Tile t{c.x + x, c.y + y}; std::abs(x * y) < 4 && Map::inside(t)) lane[static_cast<size_t>(Map::idx(t))] = true;
            }
    }
    for (int y = 5; y < Map::N - 5; ++y)
        for (int x = 5; x < Map::N - 5; ++x)
            if (const Tile t{x, y}; s.free(t) && std::none_of(map_.caves.begin(), map_.caves.end(), [&](Tile c) { return distance(center(c), center(t)) < 4; }) && rng_.range(0, 330) < map_.forest[static_cast<size_t>(Map::idx(t))] && !lane[static_cast<size_t>(Map::idx(t))])
                spawn(Type::Tree, 0, center(t));

    // The first two caves lie below the pass, one on each side, and stand empty: a night there may save everybody.
    // The gorge is warm and has its dwellers.
    for (size_t i = 0; i < map_.caves.size(); ++i) {
        const Tile t = map_.caves[i];
        const bool high = map_.height(t) > 2.5_fx;
        s.den(center(t), i % 2 ? Type::Lion : Type::Bear, high ? 0 : i % 2 ? 2 : 1);
    }
    s.herd(Type::Wolf, center(map_.ways[0][3]), 2);
    s.herd(Type::Wolf, center(map_.ways[1][4]), 4);
    s.herd(Type::Wolf, center(map_.ways[1][9]), 5);

    std::vector<Tile> ends{{map_.start[2].x, map_.start[2].y + 3}};
    for (const auto& way : map_.ways) ends.insert(ends.end(), way.begin(), way.end());
    for (const Entity& e : ents_) if (e.type == Type::Cave) ends.push_back({e.pos.x.floor() + 2, e.pos.y.floor() + 2});
    blazeTrails(ends);
    freeBeasts();
    layBoulders(12);
}

}  // namespace sim
